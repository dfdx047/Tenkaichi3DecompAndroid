// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.net.Uri
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.File
import java.io.FileOutputStream
import java.nio.ByteBuffer
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/** Dynamic Addon Character (Z Warriors / Estúdio DragonRage): never overwrites original roster fighters. */
data class AddonCharacter(
    val id: String,
    val name: String,
    val baseFighter: String,
    val hasCustomPortrait: Boolean,
    val extraCostumes: Int,
    val enabled: Boolean,
    val dir: File,
    val studioJson: File?,
)

/** Extra Costume Addon (slots 5, 6, 7...): appends costumes to an existing fighter without overwriting 1..4. */
data class ExtraCostumeAddon(
    val id: String,
    val name: String,
    val baseFighter: String,
    val slotNumber: Int,
    val hasDamagedVariant: Boolean,
    val dir: File,
)

/**
 * Unified Addon Character, Extra Costume (5, 6, 7...), and Custom PNG/JPG Portrait (alpha-preserving) manager.
 * Operates in the native gamedata/mods/<id>/ Z Warriors + Addon pipeline across BT3, BT4, and BTBR.
 */
class AddonManager(private val context: Context, val paths: GamePaths) {

    private val resolver get() = context.contentResolver
    val addonsRoot: File get() = File(paths.root, "addons").also { it.mkdirs() }
    val costumesRoot: File get() = File(addonsRoot, "costumes").also { it.mkdirs() }
    val studioRoot: File get() = File(addonsRoot, "studio").also { it.mkdirs() }

    /** Lists all dynamic Addon Characters / Z Warriors installed in gamedata/mods/ (no originals overwritten). */
    fun listAddonCharacters(): List<AddonCharacter> {
        val dir = paths.mods
        if (!dir.isDirectory) return emptyList()
        return dir.listFiles { f -> f.isDirectory && (File(f, "warrior.txt").isFile || File(f, "addon.json").isFile) }
            .orEmpty()
            .map { folder ->
                val wProps = readKeyValues(File(folder, "warrior.txt"))
                val mProps = readKeyValues(File(folder, "mod.txt"))
                val name = wProps["name"]?.takeIf { it.isNotBlank() }
                    ?: mProps["name"]?.takeIf { it.isNotBlank() }
                    ?: folder.name.replace('_', ' ')
                val base = wProps["moves"] ?: wProps["body"] ?: "Goku (Mid)"
                val hasPortrait = File(folder, "portrait_src.png").isFile ||
                    File(folder, "portrait_src.jpg").isFile ||
                    File(folder, "portrait_custom.bin").isFile ||
                    File(folder, "hd_0.png").isFile
                val extraCos = listOf("look2", "look3", "look4").count { !wProps[it].isNullOrBlank() } +
                    listExtraCostumes().count { it.baseFighter.equals(folder.name, true) || it.baseFighter.equals(name, true) }
                val enabled = mProps["on"]?.trim() != "0"
                val studio = File(folder, "studio.json").takeIf { it.isFile }
                AddonCharacter(folder.name, name, base, hasPortrait, extraCos, enabled, folder, studio)
            }
            .sortedBy { it.name.lowercase() }
    }

    /** Lists all Extra Costume Addons (slots 5, 6, 7...). */
    fun listExtraCostumes(): List<ExtraCostumeAddon> {
        if (!costumesRoot.isDirectory) return emptyList()
        return costumesRoot.listFiles { f -> f.isDirectory && File(f, "costume.txt").isFile }
            .orEmpty()
            .map { folder ->
                val props = readKeyValues(File(folder, "costume.txt"))
                val name = props["name"] ?: folder.name.replace('_', ' ')
                val base = props["base"] ?: "Goku (Mid)"
                val slot = props["slot"]?.toIntOrNull() ?: 5
                val hasDmg = File(folder, "damaged.pak").isFile || File(folder, "damaged.unk").isFile
                ExtraCostumeAddon(folder.name, name, base, slot, hasDmg, folder)
            }
            .sortedWith(compareBy({ it.baseFighter.lowercase() }, { it.slotNumber }))
    }

    /**
     * Imports a custom PNG (preserving full 8-bit transparency!) or JPG/JPEG portrait for a Z Warrior / Addon Character.
     * Automatically generates:
     *  - portrait_src.png (source RGBA lossless PNG for native Z Warriors encoder)
     *  - hd_0.png (512x1024 HD CharSel render preserving PNG alpha)
     *  - hud_photo.raw (64x32 RGBA Battle HUD face preserving PNG alpha)
     *  - hud_photo_hd.raw (256x128 HD Battle HUD face preserving PNG alpha)
     *  - mod.txt artsrc/art metadata so the native engine compiles portrait_custom.bin & HUD face automatically.
     */
    suspend fun importPortraitImage(warriorDir: File, uri: Uri): Boolean = withContext(Dispatchers.IO) {
        val opts = BitmapFactory.Options().apply {
            inPreferredConfig = Bitmap.Config.ARGB_8888
            inPremultiplied = false
        }
        val decoded = resolver.openInputStream(uri)?.use { BitmapFactory.decodeStream(it, null, opts) }
            ?: throw IllegalArgumentException("Não foi possível ler a imagem PNG/JPG selecionada.")
        try {
            writePortraitFromBitmap(warriorDir, decoded)
            true
        } finally {
            decoded.recycle()
        }
    }

    fun writePortraitFromBitmap(warriorDir: File, src: Bitmap) {
        warriorDir.mkdirs()
        // 1) Save lossless RGBA PNG source (preserves full PNG alpha; converts JPG cleanly to opaque RGBA)
        val srcPng = File(warriorDir, "portrait_src.png")
        FileOutputStream(srcPng).use { out ->
            src.compress(Bitmap.CompressFormat.PNG, 100, out)
        }

        // Compute tight non-transparent bounding box so head crops center accurately on the character's head
        val sw = src.width.coerceAtLeast(1)
        val sh = src.height.coerceAtLeast(1)
        val px = IntArray(sw * sh)
        src.getPixels(px, 0, sw, 0, 0, sw, sh)
        var minX = sw; var minY = sh; var maxX = -1; var maxY = -1
        for (y in 0 until sh) {
            val row = y * sw
            for (x in 0 until sw) {
                if (((px[row + x] ushr 24) and 0xFF) > 16) {
                    if (x < minX) minX = x
                    if (x > maxX) maxX = x
                    if (y < minY) minY = y
                    if (y > maxY) maxY = y
                }
            }
        }
        if (maxX < minX || maxY < minY) {
            minX = 0; minY = 0; maxX = sw - 1; maxY = sh - 1
        }
        val subjW = (maxX - minX + 1).coerceAtLeast(1)
        val subjH = (maxY - minY + 1).coerceAtLeast(1)

        // 2) Render 512x1024 HD CharSel portrait preserving aspect ratio & real PNG alpha (top-biased like PS2 portraits)
        val renderW = 512
        val renderH = 1024
        val hdBmp = Bitmap.createBitmap(renderW, renderH, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(hdBmp)
        val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
        val padX = (subjW * 0.06f).toInt()
        val padY = (subjH * 0.04f).toInt()
        val srcRect = Rect(
            (minX - padX).coerceAtLeast(0),
            (minY - padY).coerceAtLeast(0),
            (maxX + padX + 1).coerceAtMost(sw),
            (maxY + padY + 1).coerceAtMost(sh),
        )
        val fitScale = minOf(renderW.toFloat() / srcRect.width().coerceAtLeast(1), (renderH * 0.92f) / srcRect.height().coerceAtLeast(1))
        val dw = (srcRect.width() * fitScale).toInt().coerceAtLeast(1)
        val dh = (srcRect.height() * fitScale).toInt().coerceAtLeast(1)
        val dx = (renderW - dw) / 2
        val dy = ((renderH - dh) * 0.22f).toInt().coerceAtLeast(16)
        canvas.drawBitmap(src, srcRect, Rect(dx, dy, dx + dw, dy + dh), paint)
        FileOutputStream(File(warriorDir, "hd_0.png")).use { out ->
            hdBmp.compress(Bitmap.CompressFormat.PNG, 100, out)
        }
        hdBmp.recycle()

        // 3) Crop head/face region directly from the character's upper silhouette (1.6:1 aspect matching 64x40 / 512x320!)
        //    Exact dimensions expected by plat_mods.c warrior_hud_photo():
        //    hud_photo.raw    = 64  x 40  x 4 (10,240 bytes)
        //    hud_photo_hd.raw = 512 x 320 x 4 (655,360 bytes)
        val headH = (subjH * 0.40f).toInt().coerceAtLeast(16)
        val headW = (headH * 1.6f).toInt().coerceAtLeast(24)
        // Compute weighted X center of the top 30% of the silhouette (the actual head, even in asymmetric poses)
        var headSumX = 0L; var headCnt = 0L
        val headScanY1 = (minY + (subjH * 0.30f).toInt()).coerceAtMost(maxY)
        for (y in minY..headScanY1) {
            val row = y * sw
            for (x in minX..maxX) {
                if (((px[row + x] ushr 24) and 0xFF) > 16) {
                    headSumX += x
                    headCnt++
                }
            }
        }
        val headCx = if (headCnt > 0) (headSumX / headCnt).toInt() else (minX + maxX) / 2
        val cropTop = (minY - (headH * 0.08f).toInt()).coerceAtLeast(0)
        val cropLeft = (headCx - headW / 2).coerceIn(0, (sw - headW).coerceAtLeast(0))
        val headCrop = Rect(
            cropLeft,
            cropTop,
            (cropLeft + headW).coerceAtMost(sw),
            (cropTop + headH).coerceAtMost(sh),
        )
        writeRawRgba(src, headCrop, 64, 40, File(warriorDir, "hud_photo.raw"))
        writeRawRgba(src, headCrop, 512, 320, File(warriorDir, "hud_photo_hd.raw"))

        // 4) Update mod.txt so plat_mods.c knows about portrait_src.png and triggers portrait_custom.bin + HUD rebuild
        val modTxt = File(warriorDir, "mod.txt")
        val props = LinkedHashMap(readKeyValues(modTxt))
        props["artsrc"] = "portrait_src.png"
        props["art"] = "0,0,100,100"
        props.putIfAbsent("on", "1")
        writeKeyValues(modTxt, props)
        val wTxt = File(warriorDir, "warrior.txt")
        if (wTxt.exists()) wTxt.setLastModified(System.currentTimeMillis())
        File(warriorDir, ".warrior_built").delete()
    }

    private fun writeRawRgba(src: Bitmap, crop: Rect, outW: Int, outH: Int, dest: File) {
        val bmp = Bitmap.createBitmap(outW, outH, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val p = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
        c.drawBitmap(src, crop, Rect(0, 0, outW, outH), p)
        val buf = ByteBuffer.allocate(outW * outH * 4)
        bmp.copyPixelsToBuffer(buf)
        bmp.recycle()
        dest.writeBytes(buf.array())
    }

    /**
     * Installs a dynamic Addon Character (slot at the end of roster / Z Warriors — NEVER overwrites originals).
     */
    fun createAddonCharacter(
        name: String,
        baseFighter: String,
        bodyFighter: String = baseFighter,
        auraColor: String? = null,
        bodyScale: Int = 100,
        damageMode: Int = 0,
        blast1A: Int = -1,
        blast1B: Int = -1,
        blast2A: Int = -1,
        blast2B: Int = -1,
        ultimate: Int = -1,
        forms: List<String> = emptyList(),
        pakFiles: List<File> = emptyList(),
        studioSpec: JSONObject? = null,
    ): AddonCharacter {
        paths.mods.mkdirs()
        val id = uniqueSlug(paths.mods, name)
        val dir = File(paths.mods, id).apply { mkdirs() }

        val lines = mutableListOf(
            "name=${name.trim().ifEmpty { id }}",
            "moves=${baseFighter.trim()}",
            "body=${bodyFighter.trim()}",
            "bodyscale=${bodyScale.coerceIn(50, 200)}",
        )
        if (!auraColor.isNullOrBlank()) lines += "aura=$auraColor"
        if (damageMode in 1..3) lines += "damage=$damageMode"
        if (blast1A >= 0) lines += "lab_blast1_1=$blast1A"
        if (blast1B >= 0) lines += "lab_blast1_2=$blast1B"
        if (blast2A >= 0) lines += "lab_blast2_1=$blast2A"
        if (blast2B >= 0) lines += "lab_blast2_2=$blast2B"
        if (ultimate >= 0) lines += "lab_ultimate=$ultimate"
        forms.take(4).forEachIndexed { idx, f ->
            if (f.isNotBlank()) lines += "form${idx + 1}=1,0,$f"
        }
        File(dir, "warrior.txt").writeText(lines.joinToString("\n", postfix = "\n"))

        val modProps = linkedMapOf(
            "name" to name.trim().ifEmpty { id },
            "on" to "1",
            "addon" to "1",
        )
        writeKeyValues(File(dir, "mod.txt"), modProps)

        pakFiles.forEach { src ->
            if (src.isFile) src.copyTo(File(dir, src.name), overwrite = true)
        }
        studioSpec?.let { File(dir, "studio.json").writeText(it.toString(2)) }

        return listAddonCharacters().first { it.id == id }
    }

    /**
     * Installs an Extra Costume Addon (slot 5, 6, 7...) for an existing fighter without overwriting Costumes 1..4.
     * Also links into a companion Z Warriors addon entry so the extra costume is immediately selectable in-game!
     */
    fun installExtraCostume(
        baseFighter: String,
        costumeName: String,
        normalPak: File?,
        damagedPak: File? = null,
    ): ExtraCostumeAddon {
        costumesRoot.mkdirs()
        val existing = listExtraCostumes().filter { it.baseFighter.equals(baseFighter, true) }
        val nextSlot = (existing.maxOfOrNull { it.slotNumber } ?: 4) + 1
        val slug = uniqueSlug(costumesRoot, "${baseFighter}_traje_${nextSlot}_${costumeName}")
        val dir = File(costumesRoot, slug).apply { mkdirs() }

        normalPak?.takeIf { it.isFile }?.copyTo(File(dir, "costume.pak"), overwrite = true)
        damagedPak?.takeIf { it.isFile }?.copyTo(File(dir, "damaged.pak"), overwrite = true)
        writeKeyValues(
            File(dir, "costume.txt"),
            linkedMapOf(
                "name" to costumeName.trim().ifEmpty { "Traje Extra $nextSlot" },
                "base" to baseFighter.trim(),
                "slot" to nextSlot.toString(),
            ),
        )

        // Companion dynamic Z Warriors costume-addon folder so the fighter keeps costumes 1..4 untouched
        // and exposes costume 5, 6, 7... as an instant selectable dynamic costume entry!
        paths.mods.mkdirs()
        val wDir = File(paths.mods, "cos_${slug}").apply { mkdirs() }
        normalPak?.takeIf { it.isFile }?.copyTo(File(wDir, normalPak.name), overwrite = true)
        damagedPak?.takeIf { it.isFile }?.copyTo(File(wDir, damagedPak.name), overwrite = true)
        File(wDir, "warrior.txt").writeText(
            "name=${baseFighter.trim()} (${costumeName.trim().ifEmpty { "Traje $nextSlot" }})\n" +
                "moves=${baseFighter.trim()}\n" +
                "body=${baseFighter.trim()}\n" +
                "addon_costume_slot=$nextSlot\n",
        )
        writeKeyValues(File(wDir, "mod.txt"), linkedMapOf("name" to "$baseFighter · $costumeName", "on" to "1", "addon_costume" to nextSlot.toString()))

        return ExtraCostumeAddon(slug, costumeName, baseFighter, nextSlot, damagedPak != null, dir)
    }

    fun setAddonEnabled(addon: AddonCharacter, enabled: Boolean) {
        val modTxt = File(addon.dir, "mod.txt")
        val props = LinkedHashMap(readKeyValues(modTxt))
        props["on"] = if (enabled) "1" else "0"
        writeKeyValues(modTxt, props)
    }

    fun deleteAddonCharacter(addon: AddonCharacter) {
        addon.dir.deleteRecursively()
    }

    fun deleteExtraCostume(costume: ExtraCostumeAddon) {
        costume.dir.deleteRecursively()
        File(paths.mods, "cos_${costume.id}").deleteRecursively()
    }

    /** Exports an Addon Character / Studio DragonRage creation as a shareable .drmod (.zip) package. */
    fun exportDrMod(sourceDir: File, outFile: File) {
        outFile.parentFile?.mkdirs()
        ZipOutputStream(FileOutputStream(outFile)).use { zos ->
            sourceDir.walkTopDown().filter { it.isFile && it.name != ".warrior_built" }.forEach { file ->
                val rel = file.relativeTo(sourceDir).path.replace('\\', '/')
                zos.putNextEntry(ZipEntry(rel))
                file.inputStream().use { it.copyTo(zos) }
                zos.closeEntry()
            }
        }
    }

    private fun uniqueSlug(parent: File, raw: String): String {
        val base = raw.lowercase()
            .replace(Regex("""[^a-z0-9]+"""), "_")
            .trim('_')
            .take(36)
            .ifEmpty { "addon" }
        var candidate = base
        var n = 2
        while (File(parent, candidate).exists()) candidate = "${base}_${n++}"
        return candidate
    }

    companion object {
        fun readKeyValues(f: File): Map<String, String> {
            if (!f.isFile) return emptyMap()
            val out = LinkedHashMap<String, String>()
            runCatching {
                f.readLines().forEach { line ->
                    val t = line.trim()
                    if (t.isEmpty() || t.startsWith("#")) return@forEach
                    val eq = t.indexOf('=')
                    if (eq > 0) out[t.substring(0, eq).trim()] = t.substring(eq + 1).trim()
                }
            }
            return out
        }

        fun writeKeyValues(f: File, map: Map<String, String>) {
            f.parentFile?.mkdirs()
            f.writeText(map.entries.joinToString("\n", postfix = "\n") { "${it.key}=${it.value}" })
        }
    }
}
