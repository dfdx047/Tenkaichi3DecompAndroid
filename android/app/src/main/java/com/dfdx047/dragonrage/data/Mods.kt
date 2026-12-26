package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import com.dfdx047.dragonrage.R
import android.net.Uri
import java.io.File
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** A mod that replaces game files: its files mirror gamedata/ (for example pzs3us1/00123.bin). */
data class FileMod(val id: String, val name: String, val enabled: Boolean, val files: Int, val bytes: Long, val dir: File)

/** A character mod: replaces fighter models/slots/textures/scripts cleanly under charmods/<id>/. */
data class CharacterMod(val id: String, val name: String, val slotHint: String, val enabled: Boolean, val files: Int, val bytes: Long, val dir: File)

/** An extra stage (.unk) or song (.adx/.mp3/.wav/.flac), with the name shown in the game's menu. */
data class ExtraItem(val file: File, val displayName: String, val bytes: Long)

/** A script mod (Lua, the PC port's docs/port/mods.md): mods/<folder>/mod.lua beside the game;
 *  enabled state is synced directly with <root>/bt3_mods.txt read by port/src/gs/mods.c. */
data class ScriptMod(val folder: String, val name: String, val enabled: Boolean, val dir: File)

enum class ExtraKind(val exts: Set<String>, val manifest: String) {
    STAGE(setOf("unk"), "maps.txt"),
    SONG(setOf("adx", "mp3", "wav", "flac"), "songs.txt"),
}

/** Why a .unk is not a stage the game can load (Mods.stageProblem): a Wii one (big-endian), or anything else. */
enum class StageProblem { WII, BAD }

sealed interface ImportResult {
    data class Mod(val mod: FileMod) : ImportResult
    data class Character(val mod: CharacterMod) : ImportResult
    data class Extras(val kind: ExtraKind, val count: Int) : ImportResult
    data class Textures(val count: Int) : ImportResult
    data class Scripts(val count: Int) : ImportResult
}

/**
 * Mods in DragonRage:
 *  - character mods (charmods/<name>/): dedicated fighter mods (file overrides + optional textures/ + mod.lua);
 *  - file overrides (modlib/<name>/): rebuilt together with enabled character mods into gamedata/mods/;
 *  - stages/ (.unk) and songs/ (.adx, .mp3, .wav, .flac), named by maps.txt / songs.txt;
 *  - script mods (mods/<folder>/mod.lua), toggled via bt3_mods.txt.
 */
class Mods(private val context: Context, private val paths: GamePaths, private val resolver: ContentResolver) {

    private val stateFile get() = File(paths.modLibrary, "mods.txt")
    private val charStateFile get() = File(paths.charMods, "charmods.txt")
    private val luaStateFile get() = File(paths.root, "bt3_mods.txt")

    // ---- file overrides

    fun listMods(): List<FileMod> {
        val dirs = paths.modLibrary.listFiles { f -> f.isDirectory }.orEmpty().associateBy { it.name }
        val state = readState(stateFile)
        val ordered = state.map { it.first }.filter { it in dirs } + dirs.keys.filter { k -> state.none { it.first == k } }.sorted()
        return ordered.map { id ->
            val d = dirs.getValue(id)
            FileMod(id, id, state.firstOrNull { it.first == id }?.second ?: true, d.countFiles(), d.sizeDeep(), d)
        }
    }

    // ---- character mods

    fun listCharacterMods(): List<CharacterMod> {
        val dirs = paths.charMods.listFiles { f -> f.isDirectory }.orEmpty().associateBy { it.name }
        val state = readState(charStateFile)
        val ordered = state.map { it.first }.filter { it in dirs } + dirs.keys.filter { k -> state.none { it.first == k } }.sorted()
        return ordered.map { id ->
            val d = dirs.getValue(id)
            val meta = readCharMeta(d)
            val display = meta["name"]?.takeIf { it.isNotBlank() } ?: id.replace('_', ' ')
            val slot = meta["character"] ?: meta["slot"] ?: inferCharSlot(d)
            CharacterMod(id, display, slot, state.firstOrNull { it.first == id }?.second ?: true, d.countFiles(), d.sizeDeep(), d)
        }
    }

    private fun readCharMeta(dir: File): Map<String, String> {
        val f = File(dir, "character.txt").takeIf { it.isFile } ?: File(dir, "mod_info.txt").takeIf { it.isFile } ?: return emptyMap()
        return runCatching {
            f.readLines().mapNotNull { line ->
                val eq = line.indexOf('=')
                if (eq < 1) null else line.substring(0, eq).trim().lowercase() to line.substring(eq + 1).trim()
            }.toMap()
        }.getOrDefault(emptyMap())
    }

    private fun inferCharSlot(dir: File): String {
        val sample = dir.walkTopDown().firstOrNull { it.isFile && (it.extension.equals("unk", true) || it.extension.equals("bin", true) || it.name.equals("mod.lua", true)) }
        return when {
            sample == null -> "Custom"
            sample.name.equals("mod.lua", true) -> "Script + Visual"
            else -> sample.nameWithoutExtension
        }
    }

    private fun readState(file: File): List<Pair<String, Boolean>> =
        if (!file.exists()) emptyList()
        else file.readLines().mapNotNull { l ->
            val bar = l.indexOf('|')
            if (bar < 1) null else l.substring(bar + 1) to (l.substring(0, bar) == "1")
        }

    private fun writeState(file: File, entries: List<Pair<String, Boolean>>) {
        file.parentFile?.mkdirs()
        file.writeText(entries.joinToString("\n", postfix = "\n") { "${if (it.second) 1 else 0}|${it.first}" })
    }

    suspend fun setEnabled(mod: FileMod, enabled: Boolean, onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        writeState(stateFile, listMods().map { it.id to (if (it.id == mod.id) enabled else it.enabled) })
        apply(onProgress)
    }

    suspend fun setCharacterEnabled(mod: CharacterMod, enabled: Boolean, onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        writeState(charStateFile, listCharacterMods().map { it.id to (if (it.id == mod.id) enabled else it.enabled) })
        apply(onProgress)
    }

    suspend fun move(mod: FileMod, delta: Int, onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        val list = listMods().toMutableList()
        val i = list.indexOfFirst { it.id == mod.id }
        val j = (i + delta).coerceIn(0, list.lastIndex)
        if (i < 0 || i == j) return@withContext
        list.add(j, list.removeAt(i))
        writeState(stateFile, list.map { it.id to it.enabled })
        apply(onProgress)
    }

    suspend fun delete(mod: FileMod, onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        mod.dir.deleteRecursively()
        writeState(stateFile, listMods().map { it.id to it.enabled })
        apply(onProgress)
    }

    suspend fun deleteCharacter(mod: CharacterMod, onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        // Clean up any linked script/texture copy deployed by this character mod
        File(paths.scriptMods, "charmod_${mod.id}").deleteRecursively()
        File(paths.textures, "charmod_${mod.id}").deleteRecursively()
        setLuaModFlag("charmod_${mod.id}", null)
        mod.dir.deleteRecursively()
        writeState(charStateFile, listCharacterMods().map { it.id to it.enabled })
        apply(onProgress)
    }

    /** Rebuilds gamedata/mods/ from enabled file mods + enabled character mods, and syncs character mod textures/scripts. */
    suspend fun apply(onProgress: (String) -> Unit) = withContext(Dispatchers.IO) {
        paths.mods.deleteRecursively()
        paths.mods.mkdirs()
        val onFiles = listMods().filter { it.enabled }
        val onChars = listCharacterMods().filter { it.enabled }
        val total = onFiles.size + onChars.size
        var idx = 0
        onFiles.forEach { m ->
            idx++
            onProgress(context.getString(R.string.progress_applying, idx, total.coerceAtLeast(1), m.name))
            m.dir.copyRecursively(paths.mods, overwrite = true)
        }
        // Sync every character mod (disable removes linked script/textures; enable deploys overrides + textures + script)
        listCharacterMods().forEach { cm ->
            val luaFolder = "charmod_${cm.id}"
            val linkedLua = File(paths.scriptMods, luaFolder)
            val linkedTex = File(paths.textures, luaFolder)
            if (!cm.enabled) {
                linkedLua.deleteRecursively()
                linkedTex.deleteRecursively()
                setLuaModFlag(luaFolder, null)
            } else {
                idx++
                onProgress(context.getString(R.string.progress_applying, idx, total.coerceAtLeast(1), cm.name))
                cm.dir.listFiles().orEmpty().forEach { child ->
                    when {
                        child.isDirectory && looksLikeGameData(child.name) ->
                            child.copyRecursively(File(paths.mods, child.name), overwrite = true)
                        child.isDirectory && child.name.equals("textures", true) -> {
                            linkedTex.mkdirs()
                            child.copyRecursively(linkedTex, overwrite = true)
                        }
                        child.isFile && child.name.equals("mod.lua", true) -> {
                            linkedLua.mkdirs()
                            child.copyTo(File(linkedLua, "mod.lua"), overwrite = true)
                            setLuaModFlag(luaFolder, true)
                        }
                    }
                }
            }
        }
    }

    // ---- import

    /**
     * Imports stages (.unk), songs (.adx/.mp3/.wav/.flac), scripts (.lua), character mods (zip or character .unk),
     * or file-override zips. Ignores junk entries (__MACOSX, README, preview images) inside archives.
     */
    suspend fun import(
        uri: Uri,
        preferCharacter: Boolean = false,
        convertAudioToAdx: Boolean = false,
        onProgress: (String) -> Unit,
    ): ImportResult = withContext(Dispatchers.IO) {
        val fileName = resolver.displayName(uri)
        val ext = fileName.substringAfterLast('.', "").lowercase()

        // 1. Audio files: auto-convert non-native formats (.opus, .m4a, .aac, .ogg, .flac, .mp4, .webm...)
        //    or any audio when the user explicitly used "Converter para ADX" into lightweight looping CRI ADX!
        val needsConvert = ext in AudioConverter.CONVERTIBLE_EXTS || (convertAudioToAdx && ext in setOf("mp3", "wav"))
        if (needsConvert) {
            val baseName = fileName.substringBeforeLast('.').ifBlank { "musica" }
            val dest = uniqueFile(dirOf(ExtraKind.SONG), "$baseName.adx")
            onProgress("Convertendo $fileName para ADX…")
            AudioConverter.convertUriToAdx(context, uri, dest) { pct ->
                onProgress("Convertendo $fileName para ADX ($pct%)…")
            }
            return@withContext ImportResult.Extras(ExtraKind.SONG, 1)
        }

        // 1b. Direct native song files (.adx, .mp3, .wav)
        if (ext in ExtraKind.SONG.exts) {
            val dest = uniqueFile(dirOf(ExtraKind.SONG), safeName(fileName))
            resolver.openInputStream(uri)?.use { input -> dest.outputStream().use { input.copyTo(it) } }
                ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            return@withContext ImportResult.Extras(ExtraKind.SONG, 1)
        }

        // 2. Direct .unk file: either a PS2 stage or a character slot override (when preferCharacter or non-stage .unk)
        if (ext == "unk") {
            val tmp = uniqueFile(paths.temp, safeName(fileName))
            try {
                resolver.openInputStream(uri)?.use { input -> tmp.outputStream().use { input.copyTo(it) } }
                    ?: throw IllegalStateException(context.getString(R.string.err_open_file))
                val problem = stageProblem(tmp)
                if (!preferCharacter && problem == null) {
                    val dest = uniqueFile(dirOf(ExtraKind.STAGE), safeName(fileName))
                    if (!tmp.renameTo(dest)) tmp.copyTo(dest, overwrite = true)
                    return@withContext ImportResult.Extras(ExtraKind.STAGE, 1)
                }
                if (preferCharacter || looksLikeCharacterFile(fileName)) {
                    val modName = safeName(fileName.substringBeforeLast('.'))
                    val dest = uniqueChild(paths.charMods, modName)
                    val target = File(dest, "pzs3us1/${safeName(fileName)}")
                    target.parentFile?.mkdirs()
                    if (!tmp.renameTo(target)) tmp.copyTo(target, overwrite = true)
                    File(dest, "character.txt").writeText("name=${modName.replace('_', ' ')}\nslot=${fileName}\n")
                    writeState(charStateFile, listCharacterMods().map { it.id to it.enabled })
                    apply(onProgress)
                    return@withContext ImportResult.Character(listCharacterMods().first { it.dir == dest })
                }
                throw IllegalArgumentException(stageError(problem ?: StageProblem.BAD, fileName))
            } finally {
                tmp.delete()
            }
        }

        // 2b. Direct .pak file (character model/animation/effect/costume pak): install as dynamic Addon Character (no original overwritten!)
        if (ext == "pak") {
            val tmp = uniqueFile(paths.temp, safeName(fileName))
            try {
                resolver.openInputStream(uri)?.use { input -> tmp.outputStream().use { input.copyTo(it) } }
                    ?: throw IllegalStateException(context.getString(R.string.err_open_file))
                if (tmp.length() < 64L) {
                    throw IllegalArgumentException("Arquivo .pak vazio ou corrompido: $fileName.")
                }
                val baseName = safeName(fileName.substringBeforeLast('.'))
                if (preferCharacter) {
                    val addons = AddonManager(context, paths)
                    addons.createAddonCharacter(
                        name = baseName.replace('_', ' '),
                        baseFighter = "Goku (Mid)",
                        pakFiles = listOf(tmp),
                    )
                }
                val dest = uniqueChild(paths.charMods, baseName)
                val target = File(dest, "pzs3us1/${safeName(fileName)}")
                target.parentFile?.mkdirs()
                tmp.copyTo(target, overwrite = true)
                File(dest, "character.txt").writeText("name=${baseName.replace('_', ' ')}\nslot=${fileName}\naddon=1\n")
                writeState(charStateFile, listCharacterMods().map { it.id to it.enabled })
                apply(onProgress)
                return@withContext ImportResult.Character(listCharacterMods().first { it.dir == dest })
            } finally {
                tmp.delete()
            }
        }

        // 2c. Direct texture / portrait image (.dds, .png, .jpg, .jpeg) -> textures/Imported_Textures/
        if (ext in setOf("dds", "png", "jpg", "jpeg")) {
            val texDir = File(paths.textures, "Imported_Textures").apply { mkdirs() }
            val dest = uniqueFile(texDir, safeName(fileName))
            resolver.openInputStream(uri)?.use { input -> dest.outputStream().use { input.copyTo(it) } }
                ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            return@withContext ImportResult.Textures(1)
        }

        // 3. Direct Lua script (.lua)
        if (ext == "lua") {
            val folder = safeName(fileName.substringBeforeLast('.'))
            val dest = uniqueChild(paths.scriptMods, folder)
            dest.mkdirs()
            resolver.openInputStream(uri)?.use { input -> File(dest, "mod.lua").outputStream().use { input.copyTo(it) } }
                ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            setLuaModFlag(dest.name, true)
            return@withContext ImportResult.Scripts(1)
        }

        if (ext !in setOf("zip", "7z", "rar", "drmod")) {
            throw IllegalArgumentException(
                "Formato não suportado (.$ext). Formatos aceitos: .zip, .7z, .rar, .drmod, .pak, .unk, .dds, .png, .jpg, .lua e áudios (.adx/.mp3/.wav/.ogg)."
            )
        }

        val name = safeName(fileName.substringBeforeLast('.'))
        val staging = uniqueChild(paths.temp, name)
        try {
            val files: Int = when (ext) {
                "7z" -> {
                    val tmp7z = uniqueFile(paths.temp, safeName(fileName))
                    try {
                        onProgress("Copiando arquivo .7z…")
                        resolver.openInputStream(uri)?.use { input -> tmp7z.outputStream().use { input.copyTo(it) } }
                            ?: throw IllegalStateException(context.getString(R.string.err_open_file))
                        onProgress("Extraindo .7z (nativo ARM64)…")
                        val rc = ChdNative.extract7z(tmp7z.absolutePath, staging.absolutePath)
                        if (rc < 0) {
                            throw IllegalArgumentException("Falha ao extrair .7z (código $rc). Verifique se o arquivo não está corrompido ou protegido por senha.")
                        }
                        rc
                    } finally {
                        tmp7z.delete()
                    }
                }
                "rar" -> {
                    onProgress("Extraindo .rar (nativo ARM64)…")
                    val pfd = resolver.openFileDescriptor(uri, "r")
                        ?: throw IllegalStateException(context.getString(R.string.err_open_file))
                    val res = pfd.use { NativeTexExtractor.extractRarFd(it.fd, staging.absolutePath, null) }
                    if (res.status != 0) {
                        throw IllegalArgumentException("Falha ao extrair .rar (código ${res.status}). Verifique se não está corrompido ou com senha.")
                    }
                    res.totalFiles.toInt()
                }
                else -> {
                    resolver.openInputStream(uri)?.use { input ->
                        unzip(input, staging, onBytes = { onProgress(context.getString(R.string.progress_extracting, formatBytes(it))) })
                    } ?: throw IllegalStateException(context.getString(R.string.err_open_file))
                }
            }
            if (files == 0) throw IllegalArgumentException(context.getString(R.string.err_zip_empty))

            // Strip __MACOSX / hidden metadata before classifying
            staging.walkTopDown().filter { it.name == "__MACOSX" || it.name.startsWith("._") }.toList().forEach { it.deleteRecursively() }
            val all = staging.walkTopDown().filter { it.isFile }.toList()
            val payload = all.filterNot { isDocOrPreview(it) }

            // Strip single wrapper directory when present
            var root = staging
            while (true) {
                val kids = root.listFiles().orEmpty()
                if (kids.size == 1 && kids[0].isDirectory && !looksLikeGameData(kids[0].name) && !kids[0].name.equals("textures", true)) {
                    root = kids[0]
                } else break
            }

            // A0) Z Warriors / Estúdio DragonRage Addon Character package (warrior.txt / addon.json / studio.json)
            val hasWarriorTxt = all.any { it.name.equals("warrior.txt", true) || it.name.equals("addon.json", true) || it.name.equals("studio.json", true) }
            if (hasWarriorTxt) {
                paths.mods.mkdirs()
                val dest = uniqueChild(paths.mods, name)
                if (!root.renameTo(dest)) root.copyRecursively(dest, overwrite = true)
                val modTxt = File(dest, "mod.txt")
                if (!modTxt.exists()) {
                    modTxt.writeText("name=${name.replace('_', ' ')}\non=1\naddon=1\n")
                }
                // Also register visible entry in charMods list for unified UI management
                val cm = uniqueChild(paths.charMods, name)
                cm.mkdirs()
                File(cm, "character.txt").writeText("name=${name.replace('_', ' ')}\naddon_dir=${dest.name}\n")
                writeState(charStateFile, listCharacterMods().map { it.id to it.enabled })
                return@withContext ImportResult.Character(listCharacterMods().first { it.dir == cm })
            }

            // A) Dedicated Character Mod archive (has character.txt / character_mod marker, or imported from Characters tab)
            val hasCharMeta = all.any { it.name.equals("character.txt", true) }
            val hasGameData = root.listFiles().orEmpty().any { looksLikeGameData(it.name) }
            val hasTextures = root.listFiles().orEmpty().any { it.isDirectory && it.name.equals("textures", true) }
            val hasLua = all.any { it.name.equals("mod.lua", true) }
            val hasPak = payload.any { it.extension.equals("pak", true) }
            if (hasCharMeta || hasPak || (preferCharacter && (hasGameData || hasTextures || hasLua || payload.any { looksLikeCharacterFile(it.name) }))) {
                val dest = uniqueChild(paths.charMods, name)
                if (!root.renameTo(dest)) root.copyRecursively(dest, overwrite = true)
                // Loose character .unk/.pak files at root -> place under pzs3us1/ so plat_file.c overrides them
                dest.listFiles().orEmpty().filter {
                    it.isFile && (it.extension.equals("pak", true) || (it.extension.equals("unk", true) && looksLikeCharacterFile(it.name)))
                }.forEach { f ->
                    val into = File(dest, "pzs3us1/${f.name}")
                    into.parentFile?.mkdirs()
                    if (!f.renameTo(into)) { f.copyTo(into, overwrite = true); f.delete() }
                }
                if (!File(dest, "character.txt").exists()) {
                    File(dest, "character.txt").writeText("name=${name.replace('_', ' ')}\n")
                }
                writeState(charStateFile, listCharacterMods().map { it.id to it.enabled })
                apply(onProgress)
                return@withContext ImportResult.Character(listCharacterMods().first { it.dir == dest })
            }

            // A2) Direct Texture Pack (.dds / .png inside archive without gamedata/lua/stages)
            val texFiles = all.filter { it.extension.lowercase() in setOf("dds", "png") }
            if (texFiles.isNotEmpty() && !hasGameData && !hasLua && payload.none { it.extension.equals("unk", true) }) {
                val dest = uniqueChild(paths.textures, name)
                if (!root.renameTo(dest)) root.copyRecursively(dest, overwrite = true)
                return@withContext ImportResult.Textures(texFiles.size)
            }

            // B) Stage or Song archive (ignore README/preview files, auto-convert non-native audio -> ADX, merge manifests!)
            val stageFiles = payload.filter { it.extension.lowercase() in ExtraKind.STAGE.exts }
            val songFiles = payload.filter { it.extension.lowercase() in AudioConverter.ALL_AUDIO_EXTS }
            if (songFiles.isNotEmpty() && !hasGameData && !hasLua && stageFiles.isEmpty()) {
                val importedNames = readManifestFromTree(all, ExtraKind.SONG.manifest)
                val destManifest = File(dirOf(ExtraKind.SONG), ExtraKind.SONG.manifest)
                val merged = LinkedHashMap(readManifest(destManifest))
                songFiles.forEach { f ->
                    val extLow = f.extension.lowercase()
                    val conv = extLow in AudioConverter.CONVERTIBLE_EXTS || (convertAudioToAdx && extLow in setOf("mp3", "wav"))
                    val out = if (conv) {
                        val base = f.nameWithoutExtension.ifBlank { "musica" }
                        uniqueFile(dirOf(ExtraKind.SONG), "$base.adx").also { dest ->
                            onProgress("Convertendo ${f.name} para ADX…")
                            AudioConverter.convertFileToAdx(f, dest) { pct ->
                                onProgress("Convertendo ${f.name} para ADX ($pct%)…")
                            }
                        }
                    } else {
                        uniqueFile(dirOf(ExtraKind.SONG), f.name).also { f.copyTo(it) }
                    }
                    importedNames[f.name]?.let { merged[out.name] = it }
                }
                if (merged.isNotEmpty()) writeManifest(destManifest, merged)
                return@withContext ImportResult.Extras(ExtraKind.SONG, songFiles.size)
            }
            if (stageFiles.isNotEmpty() && !hasGameData && !hasLua && songFiles.isEmpty()) {
                stageFiles.forEach { f -> stageProblem(f)?.let { throw IllegalArgumentException(stageError(it, f.name)) } }
                val importedNames = readManifestFromTree(all, ExtraKind.STAGE.manifest)
                val destManifest = File(dirOf(ExtraKind.STAGE), ExtraKind.STAGE.manifest)
                val merged = LinkedHashMap(readManifest(destManifest))
                stageFiles.forEach { f ->
                    val out = uniqueFile(dirOf(ExtraKind.STAGE), f.name)
                    f.copyTo(out)
                    importedNames[f.name]?.let { merged[out.name] = it }
                }
                if (merged.isNotEmpty()) writeManifest(destManifest, merged)
                return@withContext ImportResult.Extras(ExtraKind.STAGE, stageFiles.size)
            }

            // C) Script mods: every folder with a mod.lua goes to mods/ and is enabled automatically
            val scripts = all.filter { it.name.equals("mod.lua", true) }.mapNotNull { it.parentFile }.distinct()
            if (scripts.isNotEmpty()) {
                scripts.forEach { dir ->
                    val dest = uniqueChild(paths.scriptMods, safeName(if (dir == staging || dir == root) name else dir.name))
                    dir.copyRecursively(dest, overwrite = true)
                    setLuaModFlag(dest.name, true)
                }
                return@withContext ImportResult.Scripts(scripts.size)
            }

            // D) General file-override mod (pzs3us* / pzs4* / disc/)
            if (!hasGameData) {
                throw IllegalArgumentException(context.getString(R.string.err_not_mod))
            }
            val dest = uniqueChild(paths.modLibrary, name)
            if (!root.renameTo(dest)) root.copyRecursively(dest, overwrite = true)
            writeState(stateFile, listMods().map { it.id to it.enabled })
            apply(onProgress)
            ImportResult.Mod(listMods().first { it.dir == dest })
        } finally {
            staging.deleteRecursively()
        }
    }

    private fun isDocOrPreview(f: File): Boolean {
        val ext = f.extension.lowercase()
        val n = f.name.lowercase()
        return ext in setOf("txt", "md", "png", "jpg", "jpeg", "webp", "nfo") && n != "maps.txt" && n != "songs.txt" && n != "character.txt"
    }

    private fun looksLikeCharacterFile(name: String): Boolean {
        val low = name.lowercase()
        return Regex("""^\d{3}_\d{2}_""").containsMatchIn(low) || low.contains("chara") || low.contains("goku") || low.contains("vegeta")
    }

    private fun readManifestFromTree(files: List<File>, manifestName: String): Map<String, String> {
        val f = files.firstOrNull { it.name.equals(manifestName, true) } ?: return emptyMap()
        return readManifest(f)
    }

    // ---- script mods (synced with bt3_mods.txt)

    private fun readLuaModFlags(): LinkedHashMap<String, String> {
        val map = LinkedHashMap<String, String>()
        if (!luaStateFile.exists()) return map
        runCatching {
            luaStateFile.readLines().forEach { line ->
                val eq = line.indexOf('=')
                if (eq > 0) map[line.substring(0, eq).trim()] = line.substring(eq + 1).trim()
            }
        }
        return map
    }

    private fun setLuaModFlag(folder: String, enabled: Boolean?) {
        val map = readLuaModFlags()
        if (enabled == null) {
            map.remove(folder)
        } else {
            map[folder] = if (enabled) "1" else "0"
        }
        luaStateFile.parentFile?.mkdirs()
        luaStateFile.writeText(map.entries.joinToString("\n", postfix = "\n") { "${it.key}=${it.value}" })
    }

    fun listScripts(): List<ScriptMod> {
        val flags = readLuaModFlags()
        return paths.scriptMods.listFiles { f -> f.isDirectory && File(f, "mod.lua").isFile }.orEmpty()
            .filterNot { it.name.startsWith("charmod_") }
            .map { d ->
                val defOn = d.name == "modern_hud" || d.name == "modern_camera"
                val enabled = flags[d.name]?.let { it != "0" } ?: defOn
                ScriptMod(d.name, scriptName(File(d, "mod.lua")) ?: d.name, enabled, d)
            }
            .sortedBy { it.name.lowercase() }
    }

    fun setScriptEnabled(mod: ScriptMod, enabled: Boolean) {
        setLuaModFlag(mod.folder, enabled)
    }

    /** The `name = "..."` of the table a script returns (its first one, in its first 200 lines). */
    private fun scriptName(f: File): String? = runCatching {
        f.useLines { lines -> lines.take(200).firstNotNullOfOrNull { Regex("""^\s*name\s*=\s*"([^"]{1,60})"""").find(it)?.groupValues?.get(1) } }
    }.getOrNull()

    fun deleteScript(mod: ScriptMod) {
        mod.dir.deleteRecursively()
        setLuaModFlag(mod.folder, null)
    }

    private fun looksLikeGameData(name: String) = name.lowercase().let {
        it.startsWith("pzs3") || it.startsWith("pzs4") || it.startsWith("pak3br") || it == "disc" || it == "data"
    }

    // ---- stages and songs

    private fun dirOf(kind: ExtraKind) = if (kind == ExtraKind.STAGE) paths.stages else paths.songs

    private fun stageError(problem: StageProblem, fileName: String) = context.getString(
        if (problem == StageProblem.WII) R.string.err_stage_wii else R.string.err_stage_bad, fileName)

    fun listExtras(kind: ExtraKind): List<ExtraItem> {
        val dir = dirOf(kind)
        val names = readManifest(File(dir, kind.manifest))
        val files = dir.listFiles { f -> f.isFile && f.extension.lowercase() in kind.exts }.orEmpty()
        val inManifest = names.keys.mapNotNull { k -> files.firstOrNull { it.name == k } }
        val rest = files.filter { f -> f !in inManifest }.sortedBy { it.name.lowercase() }
        return (inManifest + rest).map { f -> ExtraItem(f, names[f.name] ?: defaultName(f), f.length()) }
    }

    fun rename(kind: ExtraKind, item: ExtraItem, newName: String) {
        val manifest = File(dirOf(kind), kind.manifest)
        val names = LinkedHashMap(readManifest(manifest))
        val clean = newName.replace('|', ' ').replace('\n', ' ').trim()
        if (clean.isEmpty() || clean == defaultName(item.file)) names.remove(item.file.name) else names[item.file.name] = clean
        writeManifest(manifest, names)
    }

    fun deleteExtra(kind: ExtraKind, item: ExtraItem) {
        item.file.delete()
        val manifest = File(dirOf(kind), kind.manifest)
        val names = LinkedHashMap(readManifest(manifest))
        if (names.remove(item.file.name) != null) writeManifest(manifest, names)
    }

    private fun readManifest(f: File): Map<String, String> =
        if (!f.exists()) emptyMap()
        else f.readLines().mapNotNull { l ->
            val bar = l.indexOf('|')
            if (bar < 1) null else l.substring(0, bar).trim() to l.substring(bar + 1).trim()
        }.toMap(LinkedHashMap())

    private fun writeManifest(f: File, names: Map<String, String>) {
        if (names.isEmpty()) f.delete() else f.writeText(names.entries.joinToString("\n", postfix = "\n") { "${it.key}|${it.value}" })
    }

    private fun uniqueFile(dir: File, name: String): File {
        dir.mkdirs()
        var f = File(dir, name)
        var n = 2
        while (f.exists()) f = File(dir, "${name.substringBeforeLast('.')}_${n++}.${name.substringAfterLast('.')}")
        return f
    }

    companion object {
        /** `My_Song.adx` is shown as "My Song" (docs/port/adding_songs.md). */
        fun defaultName(f: File) = f.nameWithoutExtension.replace('_', ' ')

        fun stageProblem(f: File): StageProblem? = runCatching {
            RandomAccessFile(f, "r").use { file ->
                when {
                    stageHeaderOk(file, ByteOrder.LITTLE_ENDIAN) -> null
                    stageHeaderOk(file, ByteOrder.BIG_ENDIAN) -> StageProblem.WII
                    else -> StageProblem.BAD
                }
            }
        }.getOrElse { StageProblem.BAD }

        private fun stageHeaderOk(file: RandomAccessFile, order: ByteOrder): Boolean {
            val size = file.length()
            if (size < 8) return false
            val head = ByteArray(4 * (64 + 2))
            val words = ByteBuffer.wrap(head).order(order)
            fun word(at: Int) = words.getInt(at).toLong() and 0xFFFFFFFFL
            file.seek(0)
            file.readFully(head, 0, 4)
            val n = word(0)
            if (n < 24 || n > 64) return false
            var prev = 4 * (n + 2)
            if (prev > size) return false
            file.readFully(head, 4, 4 * (n.toInt() + 1))
            var first = 0L
            var second = 0L
            for (i in 0..n.toInt()) {
                val ofs = word(4 + 4 * i) and 3L.inv()
                if (ofs < prev || ofs > size) return false
                if (i == 0) first = ofs else if (i == 1) second = ofs
                prev = ofs
            }
            if (second - first < 0x60) return false
            val hdr = ByteArray(0x60)
            file.seek(first)
            file.readFully(hdr)
            val h = ByteBuffer.wrap(hdr).order(order)
            val room = (size - first) / 4
            return (h.getInt(0x50).toLong() and 0xFFFFFFFFL) < room && (h.getInt(0x54).toLong() and 0xFFFFFFFFL) < room
        }
    }
}
