#include "zw_workshop_http.h"
#include "../../include/zw_workshop_cloud.h"

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <climits>
#endif

static bool safeHeader(const std::string &s) {
    return s.size() <= 4096 && s.find_first_of("\r\n") == std::string::npos;
}

#ifdef _WIN32
static std::wstring wide(const std::string &text) {
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                         static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(size, L'\0');
    if (size)
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

struct HttpHandle {
    HINTERNET value;
    ~HttpHandle() { if (value) WinHttpCloseHandle(value); }
};

static ZwHttpResponse fetch(const std::string &origin, const std::string &path,
                            const std::string &headers, const std::string *post, std::size_t limit) {
    ZwHttpResponse out;
    auto url = wide(origin);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts)) return {};
    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    HttpHandle session{WinHttpOpen(L"Z Warriors Workshop", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.value) return {};
    const bool large = limit > 262144 || (post && post->size() > 262144);
    WinHttpSetTimeouts(session.value, 4000, 4000, large ? 30000 : 6000, large ? 30000 : 8000);
    HttpHandle connection{WinHttpConnect(session.value, host.c_str(), parts.nPort, 0)};
    if (!connection.value) return {};
    HttpHandle request{WinHttpOpenRequest(connection.value, post ? L"POST" : L"GET", wide(path).c_str(),
                                          nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)};
    if (!request.value) return {};
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect))) return {};
    auto wheaders = wide(headers);
    DWORD length = post ? static_cast<DWORD>(post->size()) : 0;
    if (!WinHttpSendRequest(request.value, wheaders.c_str(), static_cast<DWORD>(wheaders.size()),
                            post ? const_cast<char *>(post->data()) : nullptr, length, length, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) return {};
    DWORD status = 0, statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) return {};
    char chunk[4096];
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(request.value, chunk, sizeof(chunk), &got)) return {};
        if (!got) break;
        if (got > limit - out.body.size()) return {};
        out.body.append(chunk, got);
    }
    out.status = static_cast<int>(status);
    return out;
}
#else
struct CurlOutput {
    std::string body;
    std::size_t limit;
};

static std::size_t writeBody(char *data, std::size_t size, std::size_t count, void *dataOut) {
    auto &out = *static_cast<CurlOutput *>(dataOut);
    if (size && count > (out.limit - out.body.size()) / size) return 0;
    const auto length = size * count;
    out.body.append(data, length);
    return length;
}

static ZwHttpResponse fetch(const std::string &origin, const std::string &path,
                            const std::string &headers, const std::string *post, std::size_t limit) {
    static const char *const libraries[] = {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.4.dylib"};
    SDL_SharedObject *lib = nullptr;
    for (const char *name : libraries) {
        lib = SDL_LoadObject(name);
        if (lib) break;
    }
    if (!lib) return {};
    struct Library { SDL_SharedObject *value; ~Library() { SDL_UnloadObject(value); } } cleanup{lib};
    auto init = reinterpret_cast<void *(*)()>(SDL_LoadFunction(lib, "curl_easy_init"));
    auto set = reinterpret_cast<int (*)(void *, int, ...)>(SDL_LoadFunction(lib, "curl_easy_setopt"));
    auto info = reinterpret_cast<int (*)(void *, int, ...)>(SDL_LoadFunction(lib, "curl_easy_getinfo"));
    auto perform = reinterpret_cast<int (*)(void *)>(SDL_LoadFunction(lib, "curl_easy_perform"));
    auto close = reinterpret_cast<void (*)(void *)>(SDL_LoadFunction(lib, "curl_easy_cleanup"));
    auto add = reinterpret_cast<void *(*)(void *, const char *)>(SDL_LoadFunction(lib, "curl_slist_append"));
    auto release = reinterpret_cast<void (*)(void *)>(SDL_LoadFunction(lib, "curl_slist_free_all"));
    if (!init || !set || !info || !perform || !close || !add || !release) return {};
    auto *handle = init();
    if (!handle) return {};
    CurlOutput out{{}, limit};
    std::string url = origin + path;
    void *lines = nullptr;
    bool ok = true;
    for (std::size_t start = 0, end; (end = headers.find("\r\n", start)) != std::string::npos; start = end + 2) {
        auto *next = add(lines, headers.substr(start, end - start).c_str());
        if (!next) { ok = false; break; }
        lines = next;
    }
    // libcurl's stable C ABI keeps this optional on stock Linux installations.
    const bool large = limit > 262144 || (post && post->size() > 262144);
    ok = ok && !set(handle, 10002, url.c_str()) && !set(handle, 10023, lines) &&
         !set(handle, 20011, writeBody) && !set(handle, 10001, &out) &&
         !set(handle, 78, 4L) && !set(handle, 13, large ? 45L : 12L) && !set(handle, 99, 1L);
    if (post) ok = ok && !set(handle, 10015, post->data()) && !set(handle, 60, static_cast<long>(post->size()));
    long status = 0;
    ok = ok && !perform(handle) && !info(handle, 0x200002, &status);
    close(handle);
    release(lines);
    return ok ? ZwHttpResponse{static_cast<int>(status), std::move(out.body)} : ZwHttpResponse{};
}
#endif

ZwHttpResponse ZwWorkshop_Http(const std::string &origin, const std::string &path,
                              const std::string &key, const std::string &token,
                              const std::string *post, std::size_t limit) {
    if (path.empty() || path[0] != '/' || !safeHeader(path) || !safeHeader(key) || !safeHeader(token) ||
        (post && post->size() > ZW_CLOUD_HTTP_MAX) || !limit || limit > ZW_CLOUD_HTTP_MAX) return {};
    std::string headers = "Accept: application/json\r\nContent-Type: application/json\r\n";
    if (!key.empty()) headers += "apikey: " + key + "\r\n";
    if (!token.empty()) headers += "Authorization: Bearer " + token + "\r\n";
    return fetch(origin, path, headers, post, limit);
}
