/* The compact base data arrives in verified transport files. Read them
 * as one ZIP and stream writes so the 2.6 GB asset bank never enters RAM. */
static constexpr LanguagePackage kCompactPieces[] = {
    {"BT4decomp-GameData.zip.001", 1438506541ull, "cff8b9ba58619acb0c141acfe77394194dab09aabd7091a553886f9777a0c36e"},
    {"BT4decomp-GameData.zip.002", 100663296ull, "b967a44b6a5ae287ec6dcaf4700d0e6dd11b1a8b793b3fc04f5cb34ffaee41a0"},
    {"BT4decomp-GameData.zip.003", 100663296ull, "6612b45a97f9592b54562dcf936284bc5b141e22d61cf6a82e892ec23028f421"},
    {"BT4decomp-GameData.zip.004", 100663296ull, "aefdb85bfbdbb8a69d99819510e3032024e9e7534324580bfe612e0b16d390ba"},
    {"BT4decomp-GameData.zip.005", 100663296ull, "7bbe2c8b462801488c71eed8ea9a810a56d1ca7dce30fd1a797dc1640d0761d3"},
    {"BT4decomp-GameData.zip.006", 100663296ull, "1c8f009d5a9ab82210b6dc7d5826cae799d2d05898f445be07baf4546f9e0431"},
    {"BT4decomp-GameData.zip.007", 100663296ull, "918b9c0745414963448755fa67484b72501190b4d3b03da81366df30e48578bf"},
    {"BT4decomp-GameData.zip.008", 100663296ull, "24527781689301a66e7f0808213d02cecc8092e9663169e90f81cbeea8b7ccd3"},
    {"BT4decomp-GameData.zip.009", 100663296ull, "d83915e3dc6c26183a2c19d6b218101ae35e7a66760f40538d5b7220ae5973bd"},
    {"BT4decomp-GameData.zip.010", 100663296ull, "e5c3e06c57013b4a3ea2d261e50ff1ccabe4f14e1d335628b95889b1a090ee67"},
    {"BT4decomp-GameData.zip.011", 100663296ull, "c4ca76eaeba5582d915c3800a96fad03f5b6029f1b7302a982989e80466c093b"},
    {"BT4decomp-GameData.zip.012", 100663296ull, "486169b5be7e435242f10e9d8b9bdeceb5531d06279454c391f5a567a7dc9d64"},
    {"BT4decomp-GameData.zip.013", 100663296ull, "ed5ea0622df0bb7236860887b792b00c7bf875f14dae8753699ade1728a382fa"},
    {"BT4decomp-GameData.zip.014", 100663296ull, "366f386bbebbbf9525a07ab8a9a8c9c70b24d06f7330ca380ca02766084cfeb5"},
    {"BT4decomp-GameData.zip.015", 100663296ull, "637496f777b3952960997d4f001b76ead551bd38dfe062f775933448cdb098d3"},
    {"BT4decomp-GameData.zip.016", 29220396ull, "df2a437fadb0b1a85692bf7094f587c91b3c9bc1fb7dd4a799fa7a72b379a2da"},
};
static constexpr int kCompactPieceCount = sizeof(kCompactPieces) / sizeof(*kCompactPieces);

struct CompactZip {
    SDL_IOStream *pieces[kCompactPieceCount]{};
    mz_zip_archive zip{};
    bool opened = false;

    static size_t read(void *user, mz_uint64 offset, void *buffer, size_t size) {
        auto *data = static_cast<CompactZip *>(user);
        size_t done = 0;
        for (int i = 0; i < kCompactPieceCount && done < size; ++i) {
            const Uint64 length = kCompactPieces[i].bytes;
            if (offset >= length) {
                offset -= length;
                continue;
            }
            const size_t count = (size_t)std::min<Uint64>(length - offset, size - done);
            if (sCancel || SDL_SeekIO(data->pieces[i], (Sint64)offset, SDL_IO_SEEK_SET) < 0)
                break;
            const size_t got = SDL_ReadIO(data->pieces[i], static_cast<Uint8 *>(buffer) + done, count);
            done += got;
            if (got != count)
                break;
            offset = 0;
        }
        return done;
    }

    ~CompactZip() {
        if (opened)
            mz_zip_reader_end(&zip);
        for (auto *piece : pieces)
            if (piece)
                SDL_CloseIO(piece);
    }
};

static size_t compact_write(void *file, mz_uint64, const void *buffer, size_t count) {
    return sCancel ? 0 : SDL_WriteIO(static_cast<SDL_IOStream *>(file), buffer, count);
}

static void compact_install(const std::string &root) {
    const std::string target = root + "gamedata";
    SDL_PathInfo existing;
    if (SDL_GetPathInfo(target.c_str(), &existing))
        throw Stop{"The existing game data could not be verified. Use your BT4 ISO to repair that installation."};

    step("Game data");
    const std::string cache = root + "tbo/setup/cache/";
    const std::string stage = cache + "compact-" + std::to_string(SDL_GetTicksNS());
    ensure_directories(cache);
    if (SDL_GetPathInfo(stage.c_str(), NULL) || !SDL_CreateDirectory(stage.c_str()))
        throw Stop{"Could not prepare the game data folder."};

    std::vector<std::string> stagedFiles;
    std::string downloaded[kCompactPieceCount];
    try {
        {
            CompactZip source;
            Uint64 totalBytes = 0;
            for (int i = 0; i < kCompactPieceCount; ++i) {
                const LanguagePackage &part = kCompactPieces[i];
                totalBytes += part.bytes;
                downloaded[i] = cache + part.name;
                SDL_PathInfo info;
                const bool cached = SDL_GetPathInfo(downloaded[i].c_str(), &info) &&
                    info.type == SDL_PATHTYPE_FILE && info.size == part.bytes &&
                    sha256_file(downloaded[i]) == part.sha256;
                if (!cached) {
                    say("@activity download");
                    const int start = i * 50 / kCompactPieceCount;
                    const int end = (i + 1) * 50 / kCompactPieceCount;
                    download_public_asset(root, "v" BT4_CANONICAL_VERSION, part.name, downloaded[i], part.bytes, start, end - start);
                    if (sha256_file(downloaded[i]) != part.sha256) {
                        SDL_RemovePath(downloaded[i].c_str());
                        throw Stop{"LANGUAGE_VERIFY_FAILED"};
                    }
                }
                source.pieces[i] = SDL_IOFromFile(downloaded[i].c_str(), "rb");
                if (!source.pieces[i])
                    throw Stop{"LANGUAGE_DOWNLOAD_INCOMPLETE"};
            }
            source.zip.m_pRead = CompactZip::read;
            source.zip.m_pIO_opaque = &source;
            source.opened = mz_zip_reader_init(&source.zip, totalBytes, 0) != 0;
            if (!source.opened || mz_zip_reader_get_num_files(&source.zip) != 14)
                throw Stop{"The base game package could not be read."};

            say("@activity unpack");
            const std::string prefix = "BT4decomp/gamedata/";
            for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&source.zip); ++i) {
                check_cancel();
                mz_zip_archive_file_stat stat{};
                if (!mz_zip_reader_file_stat(&source.zip, i, &stat) || stat.m_is_directory ||
                    !stat.m_is_supported || stat.m_is_encrypted)
                    throw Stop{"Invalid entry in the base game package."};
                std::string name = stat.m_filename;
                if (name.rfind(prefix, 0) != 0)
                    throw Stop{"Invalid path in the base game package."};
                name.erase(0, prefix.size());
                if (!valid_zip_relative_path(name, false))
                    throw Stop{"Invalid path in the base game package."};
                const std::string file = stage + "/" + name;
                if (SDL_GetPathInfo(file.c_str(), NULL))
                    throw Stop{"Duplicate path in the base game package."};
                ensure_directories(file.substr(0, file.rfind('/')));
                stagedFiles.push_back(file);
                SDL_IOStream *out = SDL_IOFromFile(file.c_str(), "wb");
                if (!out)
                    throw Stop{"Could not write the base game data. Check free disk space."};
                const bool extracted = mz_zip_reader_extract_to_callback(&source.zip, i, compact_write, out, 0);
                const bool closed = SDL_CloseIO(out);
                check_cancel();
                if (!extracted || !closed)
                    throw Stop{"Could not finish writing the base game data. Check free space."};
                say("@files " + std::to_string(i + 1) + " 14");
            }
        }
        sDataRoot = stage + "/";
        sEnglish = false;
        step_test(root, cache + ".compact-selftest");
        if (SDL_GetPathInfo(target.c_str(), NULL) || !SDL_RenamePath(stage.c_str(), target.c_str()))
            throw Stop{"Could not finalize the base game data folder."};
        sDataRoot = target + "/";
        for (const auto &piece : downloaded)
            SDL_RemovePath(piece.c_str());
    } catch (...) {
        for (const auto &file : stagedFiles)
            SDL_RemovePath(file.c_str());
        for (const auto &file : stagedFiles) {
            std::string parent = file.substr(0, file.rfind('/'));
            while (parent.size() > stage.size()) {
                SDL_RemovePath(parent.c_str());
                parent.resize(parent.rfind('/'));
            }
        }
        SDL_RemovePath(stage.c_str());
        throw;
    }
}

