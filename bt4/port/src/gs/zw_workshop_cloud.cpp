#include "../../include/zw_workshop_cloud.h"
#include "zw_workshop_http.h"
#include <string_view>
#include "../../third_party/voice/json.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
using LoginSocket = SOCKET;
constexpr LoginSocket invalidSocket = INVALID_SOCKET;
static void closeSocket(LoginSocket sock) { closesocket(sock); }
#else
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using LoginSocket = int;
constexpr LoginSocket invalidSocket = -1;
static void closeSocket(LoginSocket sock) { close(sock); }
#endif

extern "C" {
#include "net_sign.h"
}

using nlohmann::json;

namespace {
constexpr char bundlePrefix[] = "ZWB1:";
constexpr char base64Digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string encodeBundle(const unsigned char *bytes, std::size_t size) {
    std::string out;
    out.reserve(4 * ((size + 2) / 3));
    for (std::size_t i = 0; i < size; i += 3) {
        const unsigned n = (unsigned(bytes[i]) << 16) |
                           (i + 1 < size ? unsigned(bytes[i + 1]) << 8 : 0) |
                           (i + 2 < size ? unsigned(bytes[i + 2]) : 0);
        out.push_back(base64Digits[n >> 18]);
        out.push_back(base64Digits[(n >> 12) & 63]);
        out.push_back(i + 1 < size ? base64Digits[(n >> 6) & 63] : '=');
        out.push_back(i + 2 < size ? base64Digits[n & 63] : '=');
    }
    return out;
}

std::string decodeBundle(std::string_view text) {
    if (text.size() < 16 || text.size() % 4 || text.size() > 4 * ((ZW_CLOUD_BUNDLE_MAX + 2) / 3)) return {};
    const std::size_t padding = text.back() != '=' ? 0 : (text[text.size() - 2] == '=' ? 2 : 1);
    const std::size_t size = text.size() / 4 * 3 - padding;
    if (size < 12 || size > ZW_CLOUD_BUNDLE_MAX) return {};
    std::string out;
    out.reserve(size);
    const auto alphabet = std::string_view(base64Digits);
    unsigned bits = 0;
    int available = 0;
    for (const char ch : text.substr(0, text.size() - padding)) {
        const auto digit = alphabet.find(ch);
        if (digit == alphabet.npos) return {};
        bits = (bits << 6) | static_cast<unsigned>(digit);
        available += 6;
        if (available >= 8) {
            available -= 8;
            out.push_back(static_cast<char>((bits >> available) & 255));
        }
    }
    if (out.size() != size || (bits & ((1u << available) - 1)) != 0) return {};
    return out;
}

constexpr int pageSize = 24;
constexpr char workshopOrigin[] = "https://z-warriors-workshop.mellamannau22.workers.dev";

struct Config {
    std::string origin, key;
};

bool hexDigit(unsigned char c) {
    return (c >= 'a' && c <= 'f') || (c >= '0' && c <= '9');
}

bool validId(const std::string &id) {
    return id.size() == 15 && id.front() == 'w' && std::all_of(id.begin() + 1, id.end(), hexDigit);
}

Config readConfig() {
    const char *base = SDL_GetBasePath();
    if (!base) return {};
    std::string path = std::string(base) + "bt4-workshop-supabase.ini";
    size_t size = 0;
    auto *raw = static_cast<char *>(SDL_LoadFile(path.c_str(), &size));
    if (!raw) return {};
    std::string contents;
    if (size <= 4096) contents.assign(raw, size);
    SDL_free(raw);
    Config config;
    for (std::size_t start = 0; start < contents.size();) {
        auto end = contents.find('\n', start);
        auto line = contents.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("url=", 0) == 0) config.origin = line.substr(4);
        if (line.rfind("publishable_key=", 0) == 0) config.key = line.substr(16);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    const auto host = config.origin.substr(config.origin.find("://") == std::string::npos
                                          ? config.origin.size() : config.origin.find("://") + 3);
    const bool production = config.origin.rfind("https://", 0) == 0 && host.size() == 32 &&
        host.compare(20, 12, ".supabase.co") == 0 &&
        std::all_of(host.begin(), host.begin() + 20, [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        });
    const bool fixture = SDL_getenv("BT3_BACKGROUND_TEST") &&
        config.origin.rfind("http://127.0.0.1:", 0) == 0 && config.origin.size() > 17 &&
        std::all_of(config.origin.begin() + 17, config.origin.end(), [](char c) { return c >= '0' && c <= '9'; });
    if ((!production && !fixture) || config.key.rfind("sb_publishable_", 0) != 0 ||
        config.key.size() < 20 || config.key.size() > 128 ||
        config.key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos)
        return {};
    return config;
}

const Config &config() {
    static const Config settings = readConfig();
    return settings;
}

bool workshopFixture() {
    return SDL_getenv("BT3_BACKGROUND_TEST") && config().origin.rfind("http://127.0.0.1:", 0) == 0;
}

std::string workshopEndpoint() {
    return workshopFixture() ? config().origin : workshopOrigin;
}

std::string workshopApiKey() {
    return workshopFixture() ? config().key : "";
}

std::string token, renewal, userId;
Uint64 tokenExpires;

struct Session {
    std::string token, renewal, user;
    Uint64 expires = 0;
};

Session parseSession(const std::string &body) {
    const auto parsed = json::parse(body);
    Session session;
    session.token = parsed.at("access_token").get<std::string>();
    session.renewal = parsed.at("refresh_token").get<std::string>();
    session.user = parsed.at("user").at("id").get<std::string>();
    const int expiresIn = parsed.at("expires_in").get<int>();
    if (session.user.size() != 36 || session.user.find_first_not_of("0123456789abcdef-") != std::string::npos ||
        session.token.empty() || session.token.size() >= 4096 || session.renewal.empty() ||
        session.renewal.size() > 2048 || expiresIn <= 0 || expiresIn > 604800) return {};
    session.expires = SDL_GetTicks() + static_cast<Uint64>(expiresIn) * 1000;
    return session;
}

void acceptSession(Session session) {
    token = std::move(session.token);
    renewal = std::move(session.renewal);
    userId = std::move(session.user);
    tokenExpires = session.expires;
}

std::string base64url(const unsigned char *data, std::size_t size) {
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    unsigned bits = 0, used = 0;
    for (std::size_t i = 0; i < size; ++i) {
        bits = (bits << 8) | data[i];
        used += 8;
        while (used >= 6) {
            used -= 6;
            out.push_back(alphabet[(bits >> used) & 63]);
        }
    }
    if (used) out.push_back(alphabet[(bits << (6 - used)) & 63]);
    return out;
}

bool randomBytes(unsigned char *out, unsigned count) {
#ifdef _WIN32
    using Random = BOOLEAN (WINAPI *)(PVOID, ULONG);
    auto library = GetModuleHandleW(L"advapi32.dll");
    auto random = library ? reinterpret_cast<Random>(GetProcAddress(library, "SystemFunction036")) : nullptr;
    return random && random(out, count);
#else
    FILE *file = std::fopen("/dev/urandom", "rb");
    if (!file) return false;
    bool ok = std::fread(out, 1, count, file) == count;
    std::fclose(file);
    return ok;
#endif
}

struct Login {
    std::string verifier, callback;
    Session session;
    LoginSocket listener = invalidSocket;
};

Login login;
SDL_Thread *loginThread;
enum LoginPhase { LoginWaiting, LoginExchanging, LoginCancelled };
SDL_AtomicInt loginFinished, loginPhase;
bool loginRestart;

bool readable(LoginSocket sock, int milliseconds) {
#ifdef _WIN32
    fd_set readableSockets;
    FD_ZERO(&readableSockets);
    FD_SET(sock, &readableSockets);
    timeval timeout{milliseconds / 1000, (milliseconds % 1000) * 1000};
    return select(0, &readableSockets, nullptr, nullptr, &timeout) > 0;
#else
    pollfd descriptor{sock, POLLIN, 0};
    return poll(&descriptor, 1, milliseconds) > 0 && (descriptor.revents & POLLIN);
#endif
}

int loginWorker(void *) {
    const Uint64 deadline = SDL_GetTicks() + 300000;
    std::string code;
    bool rejected = false;
    while (SDL_GetAtomicInt(&loginPhase) == LoginWaiting && SDL_GetTicks() < deadline && code.empty() && !rejected) {
        if (!readable(login.listener, 100)) continue;
        LoginSocket conn = accept(login.listener, nullptr, nullptr);
        if (conn == invalidSocket) continue;
        std::string request;
        const Uint64 receiveBy = SDL_GetTicks() + 1500;
        while (SDL_GetAtomicInt(&loginPhase) == LoginWaiting &&
               request.size() < 4096 && SDL_GetTicks() < receiveBy && readable(conn, 150)) {
            char data[1024];
            int length = recv(conn, data, sizeof(data), 0);
            if (length <= 0) break;
            request.append(data, static_cast<size_t>(length));
            if (request.find("\r\n") != std::string::npos) break;
        }
        const auto prefix = "GET " + login.callback + "?";
        if (request.rfind(prefix, 0) == 0) {
            const auto endLine = request.find(' ', prefix.size());
            if (endLine != std::string::npos) {
                const std::string query = request.substr(prefix.size(), endLine - prefix.size());
                for (std::size_t start = 0; start < query.size();) {
                    const auto next = query.find('&', start);
                    const auto length = (next == std::string::npos ? query.size() : next) - start;
                    if (length > 5 && query.compare(start, 5, "code=") == 0) {
                        code = query.substr(start + 5, length - 5);
                    } else if (length > 6 && query.compare(start, 6, "error=") == 0) {
                        rejected = true;
                    }
                    if (next == std::string::npos) break;
                    start = next + 1;
                }
                if (rejected || code.size() < 10 || code.size() > 160 ||
                    code.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") !=
                    std::string::npos) code.clear();
            }
        }
        const char *message = !code.empty() ? "Return to Z Warriors to finish signing in." :
                              rejected ? "Sign-in did not complete. Return to Z Warriors to try again." : "";
        const std::string response = std::string(!code.empty() || rejected ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n") +
            "Connection: close\r\nContent-Type: text/plain; charset=utf-8\r\n"
            "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nContent-Length: " +
            std::to_string(std::strlen(message)) + "\r\n\r\n" + message;
#ifdef _WIN32
        send(conn, response.data(), static_cast<int>(response.size()), 0);
#elif defined(MSG_NOSIGNAL)
        send(conn, response.data(), response.size(), MSG_NOSIGNAL);
#else
        int suppress = 1;
        setsockopt(conn, SOL_SOCKET, SO_NOSIGPIPE, &suppress, sizeof(suppress));
        send(conn, response.data(), response.size(), 0);
#endif
        closeSocket(conn);
    }
    closeSocket(login.listener);
    if (!code.empty() && SDL_CompareAndSwapAtomicInt(&loginPhase, LoginWaiting, LoginExchanging)) {
        const auto &cfg = config();
        const auto payload = json{{"auth_code", code}, {"code_verifier", login.verifier}}.dump();
        const auto response = ZwWorkshop_Http(workshopEndpoint(), "/auth/v1/token?grant_type=pkce", workshopApiKey(), "",
                                              &payload, 16384);
        if (response.status == 200) {
            try {
                login.session = parseSession(response.body);
            } catch (const std::exception &) {
            }
        }
    }
    SDL_SetAtomicInt(&loginFinished, 1);
    return 0;
}

static int publicationFailure(int status,const std::string &body) {
    if(status==401)return ZW_PUB_AUTH;
    if(status==403)return ZW_PUB_DENIED;
    if(status==409)return ZW_PUB_CONFLICT;
    if(status==413)return ZW_PUB_SIZE;
    if(status==400)return body.find("Workshop storage limit reached")!=std::string::npos?ZW_PUB_LIMIT:ZW_PUB_INVALID;
    if(status==429||status>=500)return ZW_PUB_BUSY;
    return status==0?ZW_PUB_NETWORK:-1;
}

struct Job {
    int publicationError=-1;
    int action = 0;
    bool success = false;
    bool cachePublicPage = false;
    bool more = false;
    bool favoriteValue = false;
    int sort = -1;
    std::string path, bearer, body, user;
    std::string entryId;
    std::string renewal;
    Session renewed;
    bool sessionEnded = false;
    std::vector<ZwCloudEntry> entries;
    std::string asset, catalogue;
};

Job job;
SDL_Thread *thread;
SDL_AtomicInt finished;
std::vector<ZwCloudEntry> entries;
std::string asset, cacheFile;

template <std::size_t N>
void copyText(char (&out)[N], const std::string &text) {
    std::size_t count = std::min(text.size(), N - 1);
    // Avoid cutting the middle of a UTF-8 character in the game's buffers.
    while (count < text.size() && count && (static_cast<unsigned char>(text[count]) & 0xc0) == 0x80) --count;
    std::memcpy(out, text.data(), count);
    out[count] = '\0';
}

std::vector<ZwCloudEntry> parseCatalogue(const json &rows, const std::string &user) {
    if (!rows.is_array() || rows.size() > pageSize + 1) throw std::invalid_argument("invalid workshop page");
    std::vector<ZwCloudEntry> page;
    for (const auto &row : rows) {
        ZwCloudEntry entry{};
        const std::string id = row.at("id");
        const int revision = row.at("revision");
        if (!validId(id) || revision <= 0) throw std::invalid_argument("invalid workshop entry");
        copyText(entry.id, id);
        copyText(entry.name, row.at("name").get<std::string>());
        copyText(entry.title, row.at("title").get<std::string>());
        copyText(entry.creator, row.at("creator").get<std::string>());
        copyText(entry.bio, row.at("bio").get<std::string>());
        copyText(entry.tags, row.at("tags").get<std::string>());
        copyText(entry.date, row.at("created_at").get<std::string>().substr(0, 10));
        entry.body = row.at("body_id");
        entry.revision = revision;
        entry.mine = !user.empty() && row.at("author_id").get<std::string>() == user;
        entry.cover = row.at("cover_available").get<bool>();
        entry.likes = std::max(0, row.value("like_count", 0));
        entry.downloads = std::max(0, row.value("download_count", 0));
        const auto favorite = row.find("favorites");
        entry.liked = !user.empty() && favorite != row.end() && favorite->is_array() && !favorite->empty() &&
                      favorite->front().value("user_id", "") == user;
        page.push_back(entry);
    }
    return page;
}

int run(void *unused) {
    (void)unused;
    try {
        const auto &cfg = config();
        if (!job.renewal.empty()) {
            const auto data = json{{"refresh_token", job.renewal}}.dump();
            const auto refreshed = ZwWorkshop_Http(workshopEndpoint(), "/auth/v1/token?grant_type=refresh_token", workshopApiKey(), "",
                                                   &data, 16384);
            if (refreshed.status == 200) {
                job.renewed = parseSession(refreshed.body);
                if (job.renewed.user != job.user) job.renewed = {};
                if (!job.renewed.token.empty()) job.bearer = job.renewed.token;
            } else if (refreshed.status == 400 || refreshed.status == 401) {
                job.sessionEnded = true;
                job.bearer.clear();
            }
        }
        const auto limit = job.action == ZW_CLOUD_RECIPE ? ZW_CLOUD_HTTP_MAX : 131072;
        auto response = ZwWorkshop_Http(workshopEndpoint(), job.path, workshopApiKey(), job.bearer,
                                        job.body.empty() ? nullptr : &job.body, limit);
        if (job.action == ZW_CLOUD_COVER && response.status == 200 && response.body == "null") {
            auto fallback = json::parse(job.body);
            if (fallback.at("p_kind") == "cover_v2") {
                fallback["p_kind"] = "cover";
                const auto data = fallback.dump();
                response = ZwWorkshop_Http(workshopEndpoint(), job.path, workshopApiKey(), job.bearer, &data, limit);
            }
        }
        if (job.action == ZW_CLOUD_PUBLISH && response.status == 400) {
            const auto error = json::parse(response.body, nullptr, false);
            if (error.contains("code") && error.at("code") == "23514" &&
                response.body.find("bt4_zw_workshop_payloads_cover_hex_check") != std::string::npos) {
                auto fallback = json::parse(job.body);
                auto hex = fallback.value("p_cover_hex", std::string{});
                if (hex.size() == ZW_CLOUD_COVER_V2_SIZE * 2) {
                    fallback["p_cover_hex"] = hex.substr(0, ZW_CLOUD_COVER_SIZE * 2);
                    const auto data = fallback.dump();
                    response = ZwWorkshop_Http(workshopEndpoint(), job.path, workshopApiKey(), job.bearer, &data, limit);
                }
            }
        }
        if(job.action==ZW_CLOUD_PUBLISH)
            job.publicationError=publicationFailure(response.status,response.body);
        if (SDL_getenv("BT4_ZW_TEST_WORKSHOP") && cfg.origin.rfind("http://127.0.0.1:", 0) == 0)
            fprintf(stderr, "BT4 Workshop fixture: action %d status %d response bytes %zu\n",
                    job.action, response.status, response.body.size());
        if (job.action == ZW_CLOUD_REPORT) {
            // A repeat submission for the same publication leaves the original report intact.
            const auto error = response.status == 409 ? json::parse(response.body, nullptr, false) : json();
            job.success = response.status == 201 || (error.contains("code") && error.at("code") == "23505");
            SDL_SetAtomicInt(&finished, 1);
            return 0;
        }
        if (response.status >= 200 && response.status < 300) {
            const auto result = json::parse(response.body, nullptr, false);
            if (job.action == ZW_CLOUD_LIST) {
                job.entries = parseCatalogue(result, job.user);
                job.more = job.entries.size() > pageSize;
                if (job.more) job.entries.resize(pageSize);
                if (job.cachePublicPage) job.catalogue = result.dump();
                job.success = true;
            } else if (job.action == ZW_CLOUD_RECIPE && result.is_string()) {
                const auto &payload = result.get_ref<const std::string &>();
                if (payload.rfind(bundlePrefix, 0) == 0) {
                    job.asset = decodeBundle(std::string_view(payload).substr(sizeof(bundlePrefix) - 1));
                    job.success = !job.asset.empty();
                } else if (!payload.empty() && payload.size() <= ZW_CLOUD_RECIPE_MAX &&
                           payload.find('\0') == std::string::npos) {
                    job.asset = payload;
                    job.success = true;
                }
            } else if (job.action == ZW_CLOUD_COVER && result.is_string()) {
                const auto hex = result.get<std::string>();
                if ((hex.size() == ZW_CLOUD_COVER_SIZE * 2 || hex.size() == ZW_CLOUD_COVER_V2_SIZE * 2) &&
                    std::all_of(hex.begin(), hex.end(), hexDigit)) {
                    job.asset.reserve(hex.size() / 2);
                    auto value = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
                    for (std::size_t i = 0; i < hex.size(); i += 2)
                        job.asset.push_back(static_cast<char>((value(hex[i]) << 4) | value(hex[i + 1])));
                    job.success = true;
                }
            } else if (job.action == ZW_CLOUD_PUBLISH && result.is_number_integer()) {
                job.success = result.get<int>() > 0;
            } else if ((job.action == ZW_CLOUD_REMOVE || job.action == ZW_CLOUD_INSTALL) && result.is_boolean()) {
                job.success = result.get<bool>();
            } else if (job.action == ZW_CLOUD_FAVORITE && result.is_boolean()) {
                job.success = true;
                job.favoriteValue = result.get<bool>();
            }
        }
    } catch (const std::exception &error) {
        if (SDL_getenv("BT4_ZW_TEST_WORKSHOP") && config().origin.rfind("http://127.0.0.1:", 0) == 0)
            fprintf(stderr, "BT4 Workshop fixture: parser rejected fixture: %s\n", error.what());
        job.success = false;
    }
    SDL_SetAtomicInt(&finished, 1);
    return 0;
}

int start(int action, std::string path, const json &body = nullptr, bool saveCatalogue = false, int sort = -1) {
    if (thread || config().origin.empty()) return 0;
    job = {};
    job.action = action;
    job.path = std::move(path);
    job.bearer = token;
    job.user = userId;
    if (!token.empty() && SDL_GetTicks() + 60000 >= tokenExpires) job.renewal = renewal;
    job.cachePublicPage = saveCatalogue;
    job.sort = sort;
    if (action == ZW_CLOUD_FAVORITE || action == ZW_CLOUD_INSTALL) job.entryId = body.at("p_id");
    if (!body.is_null()) job.body = body.dump(-1, ' ', false, json::error_handler_t::replace);
    SDL_SetAtomicInt(&finished, 0);
    thread = SDL_CreateThread(run, "ZW Workshop", nullptr);
    return thread != nullptr;
}
}

extern "C" int ZwCloud_Enabled(void) { return !config().origin.empty(); }
extern "C" int ZwCloud_SignedIn(void) { return !token.empty(); }

static bool startLogin() {
    if (config().origin.rfind("https://", 0) != 0) return false;
    unsigned char entropy[48], digest[32];
    if (!randomBytes(entropy, sizeof(entropy))) return 0;
#ifdef _WIN32
    static const bool winsock = [] { WSADATA data; return WSAStartup(MAKEWORD(2, 2), &data) == 0; }();
    if (!winsock) return 0;
#endif
    const auto listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == invalidSocket) return 0;
#ifndef _WIN32
    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(43819);
    if (bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) || listen(listener, 4)) {
        closeSocket(listener);
        return 0;
    }
    login = {};
    login.listener = listener;
    login.verifier = base64url(entropy, 32);
    login.callback = "/zw-auth/" + base64url(entropy + 32, 16);
    Sign_Sha256(reinterpret_cast<const unsigned char *>(login.verifier.data()), login.verifier.size(), digest);
    const auto url = workshopEndpoint() + "/auth/v1/authorize?provider=discord&code_challenge_method=s256&code_challenge=" +
                     base64url(digest, sizeof(digest)) + "&redirect_to=http%3A%2F%2F127.0.0.1%3A43819" + login.callback;
    SDL_SetAtomicInt(&loginFinished, 0);
    SDL_SetAtomicInt(&loginPhase, LoginWaiting);
    loginThread = SDL_CreateThread(loginWorker, "ZW Login", nullptr);
    if (!loginThread) { closeSocket(listener); return 0; }
    if (!SDL_OpenURL(url.c_str())) { SDL_SetAtomicInt(&loginPhase, LoginCancelled); return 0; }
    return 1;
}

extern "C" int ZwCloud_StartLogin(void) {
    if (!loginThread) return startLogin();

    /* Closing the browser tab leaves the listener waiting. A retry retires it
       before opening a new page with a different callback and PKCE verifier. */
    if (SDL_CompareAndSwapAtomicInt(&loginPhase, LoginWaiting, LoginCancelled) ||
        SDL_GetAtomicInt(&loginPhase) == LoginCancelled || SDL_GetAtomicInt(&loginFinished)) {
        loginRestart = true;
    }
    return 1;
}

extern "C" void ZwCloud_CancelLogin(void) {
    loginRestart = false;
    if (loginThread) SDL_CompareAndSwapAtomicInt(&loginPhase, LoginWaiting, LoginCancelled);
}

extern "C" void ZwCloud_Logout(void) {
    acceptSession({});
    loginRestart = false;
    if (loginThread) SDL_SetAtomicInt(&loginPhase, LoginCancelled);
}

extern "C" int ZwCloud_PollLogin(void) {
    if (!loginThread || !SDL_GetAtomicInt(&loginFinished)) return 0;
    SDL_WaitThread(loginThread, nullptr);
    loginThread = nullptr;
    const bool retry = loginRestart;
    loginRestart = false;
    const bool cancelled = SDL_GetAtomicInt(&loginPhase) == LoginCancelled;
    const bool success = !cancelled && !login.session.token.empty();
    if (success) acceptSession(std::move(login.session));
    login = {};
    if (success) return 1;
    if (retry) return startLogin() ? 0 : -1;
    return cancelled ? 0 : -1;
}

static int catalogueSort = 0;

extern "C" int ZwCloud_List(int offset, int sort) {
    if (offset < 0 || offset > 240000 || sort < 0 || sort > 5 ||
        ((sort == 3 || sort == 4) && userId.empty())) return 0;
    const std::string scope = sort == 5 ? "zw_workshop_" : "bt4_zw_workshop_";
    std::string path = "/rest/v1/" + scope + "entries?select=id,name,title,creator,bio,tags,created_at,body_id,"
                       "revision,cover_available,author_id,like_count,download_count,favorites:" + scope + "favorites";
    if (sort == 4) path += "!inner";
    path += "(user_id)&hidden=eq.false&order=";
    if (sort == 1) path += "download_count.desc,";
    if (sort == 2) path += "like_count.desc,";
    path += "created_at.desc,id.desc&limit=" + std::to_string(pageSize + 1) + "&offset=" + std::to_string(offset);
    if (sort == 3) path += "&author_id=eq." + userId;
    return start(ZW_CLOUD_LIST, std::move(path), nullptr, offset == 0 && sort == 0 && token.empty(), sort);
}

extern "C" int ZwCloud_Asset(const char *id, int revision, int cover) {
    if (!id || !validId(id) || revision <= 0) return 0;
    return start(cover ? ZW_CLOUD_COVER : ZW_CLOUD_RECIPE,
                 catalogueSort == 5 ? "/rest/v1/rpc/zw_workshop_asset" : "/rest/v1/rpc/bt4_zw_workshop_asset",
                 {{"p_id", id}, {"p_expected_revision", revision}, {"p_kind", cover ? (catalogueSort == 5 ? "cover" : "cover_v2") : "package"}});
}

extern "C" int ZwCloud_Publish(const ZwCloudEntry *entry, const char *recipe, const unsigned char *cover,
                               unsigned coverSize, const unsigned char *bundle, unsigned bundleSize) {
    if (token.empty() || !entry || !validId(entry->id) || entry->revision < 0 ||
        (!recipe && entry->revision == 0) || (bundleSize && (!bundle || bundleSize > ZW_CLOUD_BUNDLE_MAX))) return 0;
    if (recipe && (!*recipe || std::strlen(recipe) > ZW_CLOUD_RECIPE_MAX)) return 0;
    json body = {{"p_id", entry->id}, {"p_expected_revision", entry->revision}, {"p_name", entry->name},
                 {"p_title", entry->title}, {"p_bio", entry->bio}, {"p_tags", entry->tags},
                 {"p_body_id", entry->body}, {"p_recipe", recipe ? json(recipe) : json(nullptr)}};
    if (bundleSize) body["p_bundle"] = encodeBundle(bundle, bundleSize);
    if (cover) {
        if (coverSize != ZW_CLOUD_COVER_SIZE && coverSize != ZW_CLOUD_COVER_V2_SIZE) return 0;
        static constexpr char digits[] = "0123456789abcdef";
        std::string hex(coverSize * 2, '0');
        for (std::size_t i = 0; i < coverSize; ++i) {
            hex[2 * i] = digits[cover[i] >> 4];
            hex[2 * i + 1] = digits[cover[i] & 15];
        }
        body["p_cover_hex"] = std::move(hex);
    }
    return start(ZW_CLOUD_PUBLISH, "/rest/v1/rpc/bt4_zw_workshop_publish_package", body);
}

extern "C" int ZwCloud_Remove(const char *id, int revision) {
    if (token.empty() || !id || !validId(id) || revision <= 0) return 0;
    return start(ZW_CLOUD_REMOVE, "/rest/v1/rpc/bt4_zw_workshop_remove",
                 {{"p_id", id}, {"p_expected_revision", revision}});
}

extern "C" int ZwCloud_Report(const char *id) {
    if (token.empty() || !id || !validId(id)) return 0;
    return start(ZW_CLOUD_REPORT, "/rest/v1/bt4_zw_workshop_reports",
                 {{"entry_id", id}, {"reason", "Reported from the BT4 Workshop"}});
}

extern "C" int ZwCloud_Favorite(const char *id, int liked) {
    if (token.empty() || !id || !validId(id)) return 0;
    return start(ZW_CLOUD_FAVORITE, "/rest/v1/rpc/bt4_zw_workshop_set_favorite", {{"p_id", id}, {"p_liked", liked != 0}});
}

extern "C" int ZwCloud_RecordInstall(const char *id, int revision) {
    if (token.empty() || !id || !validId(id) || revision <= 0) return 0;
    return start(ZW_CLOUD_INSTALL, "/rest/v1/rpc/bt4_zw_workshop_record_install",
                 {{"p_id", id}, {"p_revision", revision}});
}

static bool catalogueMore;

extern "C" int ZwCloud_Poll(int *action) {
    if (!thread || !SDL_GetAtomicInt(&finished)) return 0;
    SDL_WaitThread(thread, nullptr);
    thread = nullptr;
    if (action) *action = job.action;
    if (job.user == userId && !job.renewed.token.empty()) acceptSession(std::move(job.renewed));
    else if (job.user == userId && job.sessionEnded) acceptSession({});
    if (job.success) {
        if (job.action == ZW_CLOUD_LIST) {
            entries = std::move(job.entries);
            catalogueMore = job.more;
            catalogueSort = job.sort;
            if (!cacheFile.empty() && !job.catalogue.empty()) {
                auto temporary = cacheFile + ".tmp";
                if (SDL_SaveFile(temporary.c_str(), job.catalogue.data(), job.catalogue.size()) &&
                    !SDL_RenamePath(temporary.c_str(), cacheFile.c_str())) SDL_RemovePath(temporary.c_str());
            }
        }
        if (job.action == ZW_CLOUD_FAVORITE && job.user == userId) {
            for (auto &entry : entries) {
                if (job.entryId == entry.id && entry.liked != job.favoriteValue) {
                    entry.liked = job.favoriteValue;
                    entry.likes = std::max(0, entry.likes + (entry.liked ? 1 : -1));
                    break;
                }
            }
        }
        if (job.action == ZW_CLOUD_RECIPE || job.action == ZW_CLOUD_COVER) asset = std::move(job.asset);
    }
    const int done = job.success ? 1 : (job.action==ZW_CLOUD_PUBLISH ? job.publicationError : -1);
    job = {};
    return done;
}

extern "C" int ZwCloud_Count(void) { return static_cast<int>(entries.size()); }
extern "C" int ZwCloud_Busy(void) { return thread != nullptr; }

extern "C" void ZwCloud_SetCache(const char *directory) {
    if (!directory || !cacheFile.empty()) return;
    cacheFile = std::string(directory) + "/catalogue.json";
    size_t size = 0;
    auto *data = static_cast<char *>(SDL_LoadFile(cacheFile.c_str(), &size));
    if (!data) return;
    if (size <= 131072) {
        try {
            entries = parseCatalogue(json::parse(data, data + size), "");
            if (entries.size() > pageSize) entries.resize(pageSize);
        }
        catch (const std::exception &) {}
    }
    SDL_free(data);
}

extern "C" int ZwCloud_NewId(char out[16]) {
    unsigned char bytes[7];
    static constexpr char digits[] = "0123456789abcdef";
    if (!out || !randomBytes(bytes, sizeof(bytes))) return 0;
    out[0] = 'w';
    for (std::size_t i = 0; i < sizeof(bytes); ++i) {
        out[1 + i * 2] = digits[bytes[i] >> 4];
        out[2 + i * 2] = digits[bytes[i] & 15];
    }
    out[15] = '\0';
    return 1;
}

extern "C" int ZwCloud_Get(int index, ZwCloudEntry *out) {
    if (!out || index < 0 || static_cast<std::size_t>(index) >= entries.size()) return 0;
    *out = entries[index];
    return 1;
}

extern "C" int ZwCloud_CopyAsset(void *out, unsigned capacity) {
    if (!out || asset.empty() || asset.size() > capacity) return 0;
    std::memcpy(out, asset.data(), asset.size());
    return static_cast<int>(asset.size());
}

extern "C" int ZwCloud_AssetSize(void) {
    return static_cast<int>(asset.size());
}

extern "C" int ZwCloud_HasMore(void) { return catalogueMore; }
extern "C" int ZwCloud_ListMatches(int sort) { return catalogueSort == sort; }
