package com.dfdx047.dragonrage.data

import android.content.Context
import java.io.File

/**
 * Where everything lives. The layout is the one the PC port expects next to its program, so the engine can be
 * started with this folder as its working directory and needs no Android-specific paths:
 *
 *   <root>/gamedata/            the disc unpacked (disc/, pzs3us0/ ..., .installed marker)
 *   <root>/gamedata/mods/       file overrides (same path as in gamedata/) — rebuilt from modlib/
 *   <root>/textures/            texture packs in PCSX2 naming, any depth (one folder per pack)
 *   <root>/textures_off/        packs switched off in the app (the engine never looks here)
 *   <root>/stages/  songs/      extra stages (.unk) and songs (.adx), with maps.txt / songs.txt for names
 *   <root>/saves/               memory card
 *   <root>/bt3_settings.txt     the engine's settings (name=number)
 *   <root>/modlib/<mod>/        the app's library of file-override mods, each one switchable
 *
 * Budokai Tenkaichi 2 (BT2-Recomp, libbt2.so) has a folder of its own under the root, in the layout its PC program
 * expects next to itself (runtime/host/game_folders.h). BT3's files stay where they always were:
 *
 *   <root>/bt2/iso_uri.txt      the disc image's address: it is read where it lies. (data/BT2.iso: the copy of an install from before 1.0)
 *   <root>/bt2/data/BT2.iso     (old) the disc image, whole (the BT2 runtime reads the image itself)
 *   <root>/bt2/data/textures/   its texture packs
 *   <root>/bt2/saves/           its memory cards
 *   <root>/bt2/.installed       written once the image is in place
 *
 * The root is the app's folder on shared storage (Android/data/<package>/files), so a file manager or adb can
 * reach it too.
 *
 * Except BT4's gamedata/: it lives in the app's private storage (filesDir/bt4/gamedata) and the engine is told so
 * (BT3_DATA, Bt4Activity). Its 116,686 small files went through Android's FUSE layer on shared storage, where each
 * new file costs 2 ms in an empty folder and 9 ms once 20,000 are there (Poco X6 Pro): about 18 minutes of install,
 * against 0.04 ms a file here. An install of 1.0.2 in <root>/gamedata is used while it is the only one.
 */
class GamePaths(context: Context, val game: Game = Game.BT3) {
    /** The app's folder; Budokai Tenkaichi 3 lives in it, Budokai Tenkaichi 4 in its bt4/ (see Game). */
    val base: File = (context.getExternalFilesDir(null) ?: context.filesDir).also { it.mkdirs() }
    val root: File = (if (game.folder.isEmpty()) base else File(base, game.folder)).also { it.mkdirs() }
    /** BT4 only: where its installer unpacks the disc (private storage, see above). */
    val bt4GameData = File(context.filesDir, "bt4/gamedata")
    /** BT4 only: where 1.0.2 unpacked it (shared storage). */
    val bt4OldGameData = File(root, "gamedata")
    val gameData: File
        get() = when {
            game != Game.BT4 -> File(root, "gamedata")
            !File(bt4GameData, ".installed").exists() && File(bt4OldGameData, ".installed").exists() -> bt4OldGameData
            else -> bt4GameData
        }
    val installedMarker: File get() = File(gameData, ".installed")
    val mods: File get() = File(gameData, "mods")
    val textures = File(root, "textures")
    val texturesOff = File(root, "textures_off")
    val stages = File(root, "stages")
    val songs = File(root, "songs")
    val saves = File(root, "saves")
    val settings = File(root, "bt3_settings.txt")
    val modLibrary = File(root, "modlib")
    /** Character mods (each in charmods/<name>/, applied into gamedata/mods/ + optional textures/ & mods/). */
    val charMods = File(root, "charmods")
    /** The script mods (Lua): mods/<folder>/mod.lua beside the game, where the engine looks (gs/mods.c). */
    val scriptMods = File(root, "mods")
    val temp = File(context.cacheDir, "import")
    /** BT4 only: the disc's boot files copied out of the image (the rest is read from the image itself), and the
     *  image the player picked (its content:// address, kept with a persisted read permission). */
    val runtimeData = File(root, "runtime/data")
    val isoUri = File(root, "iso_uri.txt")

    val bt2Root = File(root, "bt2")
    val bt2Data = File(bt2Root, "data")
    val bt2Iso = File(bt2Data, "BT2.iso")
    val bt2IsoUri = File(bt2Root, "iso_uri.txt")
    val bt2Saves = File(bt2Root, "saves")
    val bt2InstalledMarker = File(bt2Root, ".installed")

    fun ensure() {
        listOf(gameData, textures, texturesOff, stages, songs, saves, modLibrary, charMods, scriptMods, temp, bt2Data, bt2Saves).forEach { it.mkdirs() }
    }
}
