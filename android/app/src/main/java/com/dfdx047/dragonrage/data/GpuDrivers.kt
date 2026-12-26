package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import java.io.File
import java.util.zip.ZipInputStream
import org.json.JSONObject

/** A Vulkan driver imported from a zip (the AdrenoTools package: meta.json and the driver's .so). */
data class GpuDriver(val id: String, val name: String, val version: String, val library: String, val dir: File)

/**
 * Custom GPU drivers for Adreno GPUs (Turnip, newer Qualcomm drivers), loaded by the engine's loader through
 * libadrenotools. They have to live in the app's private storage (a driver cannot be loaded from shared storage), in
 * files/drivers/<id>/; files/drivers/selected holds the chosen id (none: the system's driver).
 */
class GpuDrivers(context: Context, private val resolver: ContentResolver) {
    private val root = File(context.filesDir, "drivers")
    private val selectedFile = File(root, "selected")

    fun list(): List<GpuDriver> = root.listFiles()?.filter { it.isDirectory }?.mapNotNull { read(it) }?.sortedBy { it.name.lowercase() } ?: emptyList()

    fun selected(): GpuDriver? {
        val id = runCatching { selectedFile.readText().trim() }.getOrNull() ?: return null
        return list().firstOrNull { it.id == id }
    }

    fun select(id: String?) {
        root.mkdirs()
        if (id == null) selectedFile.delete() else selectedFile.writeText(id)
    }

    fun delete(d: GpuDriver) {
        if (selected()?.id == d.id) select(null)
        d.dir.deleteRecursively()
    }

    /** Unpacks a driver zip; returns the driver, or null if the zip has no .so in it. */
    fun import(uri: Uri): GpuDriver? = importFrom(uri.lastPathSegment) { resolver.openInputStream(uri) }

    /** The same for a zip (or .adpkg, a zip by another name) already in a file: a downloaded one. */
    fun importFile(file: File): GpuDriver? = importFrom(file.nameWithoutExtension) { file.inputStream() }

    private fun importFrom(sourceHint: String? = null, open: () -> java.io.InputStream?): GpuDriver? {
        root.mkdirs()
        val tmp = File(root, ".import").also { it.deleteRecursively(); it.mkdirs() }
        open()?.use { input ->
            ZipInputStream(input.buffered()).use { zip ->
                while (true) {
                    val e = zip.nextEntry ?: break
                    if (e.isDirectory) continue
                    val name = e.name.substringAfterLast('/')
                    if (name.isEmpty() || name.startsWith(".")) continue
                    if (!name.endsWith(".so") && name != "meta.json") continue
                    File(tmp, name).outputStream().use { zip.copyTo(it) }
                }
            }
        } ?: return null
        val probe = read(tmp)
        if (probe == null) {
            tmp.deleteRecursively()
            return null
        }
        val desc = File(tmp, "meta.json").takeIf { it.exists() }
            ?.let { runCatching { JSONObject(it.readText()).optString("description") }.getOrNull() }.orEmpty()
        val variantTag = Regex("""\b(gmem|sysmem|autotuner|a6xx|a7xx|a8xx|legacy|patched|nozink)\b""", RegexOption.IGNORE_CASE)
            .find("$desc ${sourceHint.orEmpty()}")?.groupValues?.get(1)?.lowercase()
        val baseId = safeName(probe.name + "-" + probe.version).lowercase().replace(' ', '_')
        val id = if (variantTag != null && !baseId.contains(variantTag)) "${baseId}_$variantTag" else baseId
        val dest = File(root, id)
        dest.deleteRecursively()
        if (!tmp.renameTo(dest)) {
            tmp.copyRecursively(dest, overwrite = true)
            tmp.deleteRecursively()
        }
        return read(dest)
    }

    private fun read(dir: File): GpuDriver? {
        val meta = File(dir, "meta.json").takeIf { it.exists() }?.let { runCatching { JSONObject(it.readText()) }.getOrNull() }
        val lib = meta?.optString("libraryName")?.takeIf { it.isNotEmpty() && File(dir, it).exists() }
            ?: dir.listFiles()?.firstOrNull { it.name.endsWith(".so") }?.name
            ?: return null
        return GpuDriver(
            id = dir.name,
            name = meta?.optString("name")?.takeIf { it.isNotEmpty() } ?: lib.removeSuffix(".so"),
            version = meta?.optString("driverVersion") ?: "",
            library = lib,
            dir = dir,
        )
    }
}

/** Result of inspecting the game's last run log to verify whether the selected custom Vulkan driver actually loaded or fell back to the system driver. */
data class DriverRunStatus(
    val ok: Boolean,
    val fallback: Boolean,
    val activeVulkanDriver: String,
    val detail: String,
)

object DriverLogCheck {
    private val CUSTOM_HINT = Regex("""turnip|mesa|freedreno|purple|panvk|radv|malisx2|kimchi|steven|banner|armsx2""", RegexOption.IGNORE_CASE)

    fun inspect(logFile: File, selected: GpuDriver?): DriverRunStatus? {
        if (selected == null || !logFile.isFile) return null
        val lines = runCatching { logFile.useLines { it.take(140).toList() } }.getOrNull().orEmpty()
        if (lines.isEmpty()) return null

        val loadFailed = lines.firstOrNull {
            it.contains("could not be loaded: the system's driver is used", ignoreCase = true) ||
                it.contains("has no vkGetInstanceProcAddr: the system's driver is used", ignoreCase = true)
        }
        val customLoadedLine = lines.firstOrNull { it.startsWith("custom GPU driver:") }
        val expectedPath = "${selected.id}/${selected.library}"
        // Match the selected driver's unique directory ID (not just generic library name like "vulkan.adreno.so")
        val matchesSelected = (customLoadedLine != null && (customLoadedLine.contains(expectedPath, ignoreCase = true) || customLoadedLine.contains("/${selected.id}/", ignoreCase = true))) ||
            (loadFailed != null && (loadFailed.contains(expectedPath, ignoreCase = true) || loadFailed.contains("/${selected.id}/", ignoreCase = true)))
        if (!matchesSelected) return null

        val gpuLine = lines.firstOrNull { it.startsWith("bt3: GPU:") }
        val actualDriver = gpuLine?.substringAfter("driver ", "")?.trim()?.substringBefore("\n").orEmpty()

        if (loadFailed != null) {
            return DriverRunStatus(
                ok = false,
                fallback = true,
                activeVulkanDriver = actualDriver.ifEmpty { "Driver padrão do sistema" },
                detail = "O driver selecionado (${selected.name}) não pôde ser carregado na última execução e o jogo usou o driver padrão do sistema.",
            )
        }

        val expectedOpenSource = CUSTOM_HINT.containsMatchIn(selected.name) || CUSTOM_HINT.containsMatchIn(selected.id) || CUSTOM_HINT.containsMatchIn(selected.library)
        val fellBackToStock = expectedOpenSource && actualDriver.isNotEmpty() && (
            (actualDriver.contains("Qualcomm Technologies", ignoreCase = true) && !actualDriver.contains("turnip", ignoreCase = true) && !actualDriver.contains("mesa", ignoreCase = true)) ||
                (actualDriver.contains("ARM", ignoreCase = true) && actualDriver.contains("Mali", ignoreCase = true) && !actualDriver.contains("PanVK", ignoreCase = true) && !actualDriver.contains("Mesa", ignoreCase = true))
            )

        if (fellBackToStock) {
            return DriverRunStatus(
                ok = false,
                fallback = true,
                activeVulkanDriver = actualDriver,
                detail = "Fallback detectado na última execução! O driver \"${selected.name}\" não conseguiu assumir a GPU e o jogo caiu para o driver padrão do sistema ($actualDriver). Experimente outra versão ou volte para o Padrão do sistema.",
            )
        }

        if (actualDriver.isNotEmpty()) {
            return DriverRunStatus(
                ok = true,
                fallback = false,
                activeVulkanDriver = actualDriver,
                detail = "Confirmado na última execução: $actualDriver",
            )
        }
        return null
    }
}
