package com.dfdx047.dragonrage.data

import org.json.JSONArray

/** A driver package published on GitHub: one asset (.zip or .adpkg) of a release. */
data class DriverAsset(val name: String, val url: String, val size: Long)

data class DriverRelease(val title: String, val tag: String, val date: String, val assets: List<DriverAsset>)

/**
 * Where drivers come from: the GitHub repositories of the people who build them. [gpus] says which GPUs a source builds
 * for (GL_RENDERER, e.g. "Adreno (TM) 740", "Mali-G57 MC2"); the drivers page lists the sources for the device's GPU.
 * The two ARMSX2 sources (the PlayStation 2 emulator's own drivers, github.com/ARMSX2/ARMSX2): MaliSX2, a Vulkan
 * driver for Mali on Arm's kbase kernel driver (MIT; Mali-G52, G57, G68, G77, G78, G615, G715), and their Turnip
 * (Mesa with their patches, Adreno 6xx and 7xx). Both are AdrenoTools packs (meta.json and the .so in a zip), loaded
 * like every other one.
 */
enum class DriverSource(
    val label: String, val repo: String, val family: DriverFamily, val gpus: (String) -> Boolean = { true },
    val experimental: Boolean = false,
    /** Which of a release's .zip files are Android (adrenotools) packages: some also publish Linux/Wayland builds. */
    val androidZip: (String) -> Boolean = { true },
) {
    MALISX2("ARMSX2 · MaliSX2", "bmdhacks/malisx2", DriverFamily.PANVK, ::isMaliSx2Gpu, experimental = true),
    ARMSX2_TURNIP("ARMSX2 · Turnip", "bmdhacks/armsx2-turnip", DriverFamily.TURNIP, { isAdreno(it) }),
    MR_PURPLE("Mr. Purple", "MrPurple666/purple-turnip", DriverFamily.TURNIP, { isAdreno(it) }),
    STEVEN("StevenMXZ", "StevenMXZ/Adreno-Tools-Drivers", DriverFamily.TURNIP, { isAdreno(it) }),
    KIMCHI("K11MCH1", "K11MCH1/AdrenoToolsDrivers", DriverFamily.TURNIP, { isAdreno(it) }),
    CRUETER("crueter (8 Elite)", "eden-emulator/GameHub-8Elite-Drivers", DriverFamily.TURNIP, { isAdreno(it) }),
    BANNER("Banner's Turnip", "The412Banner/Banners-Turnip", DriverFamily.TURNIP, { isAdreno(it) },
        androidZip = { !it.contains("-Linux", true) && !it.contains("-Wayland", true) }),
    // PanVK (Mesa for Arm Mali on the stock kbase kernel driver: Bifrost and Valhall, Mali-G52 and newer)
    JIM_PANVK("JimVulkan · PanVK", "JimVulkan/mali-panvk", DriverFamily.PANVK, ::isPanvkGpu, experimental = true),
    ZENITH_PANVK("PanVK kbase", "zenithblue-oss/panvk-kbase-android", DriverFamily.PANVK, ::isPanvkGpu, experimental = true,
        androidZip = { it.contains("adrenotools", true) }),
    FRISTONE_PANVK("FristOneRR · PanVK", "FristOneRR/FristOneRR-Panvk-Driver", DriverFamily.PANVK, ::isPanvkGpu, experimental = true),
    // RADV (Mesa for Samsung Xclipse, AMD RDNA)
    JIM_RADV("JimVulkan · RADV Xclipse", "JimVulkan/radv-xclipse", DriverFamily.RADV, { it.contains("Xclipse", true) }, experimental = true,
        androidZip = { !it.contains("glibc", true) && !it.contains("wayland", true) }),
    ;

    val page: String get() = "https://github.com/$repo/releases"

    companion object {
        /** The sources for this GPU, the GPU maker's own first ("" when unknown: all of them). */
        fun forGpu(gpu: String): List<DriverSource> = if (gpu.isBlank()) entries.toList() else entries.filter { it.gpus(gpu) }

        fun of(family: DriverFamily): List<DriverSource> = entries.filter { it.family == family }
    }
}

/**
 * The open Mesa Vulkan drivers, one per GPU maker (the Drivers page's tabs): Turnip for Qualcomm Adreno, PanVK for
 * Arm Mali (MaliSX2 is ARMSX2's build of it), RADV for Samsung Xclipse (AMD RDNA). A driver of one family runs only on
 * that maker's GPUs.
 */
enum class DriverFamily(val label: String, val gpuMaker: String) {
    TURNIP("Turnip", "Adreno"),
    PANVK("PanVK", "Mali"),
    RADV("RADV", "Xclipse"),
    ;

    companion object {
        /** The family made for this GPU (null: none of them, or unknown). */
        fun forGpu(gpu: String): DriverFamily? = when {
            isAdreno(gpu) -> TURNIP
            gpu.contains("Mali", true) || gpu.contains("Immortalis", true) -> PANVK
            gpu.contains("Xclipse", true) -> RADV
            else -> null
        }
    }
}

fun isAdreno(gpu: String) = gpu.contains("Adreno", ignoreCase = true)

/** Mali GPUs PanVK runs on (Bifrost and Valhall and newer: the G series, Immortalis), not the older T series. */
fun isPanvkGpu(gpu: String) = (gpu.contains("Mali-G", true) || gpu.contains("Mali G", true) || gpu.contains("Immortalis", true))

/** What the Drivers page needs of a game's view model (BT3 and BT4's AppViewModel, BT2's Bt2ViewModel). */
interface DriverHost {
    val gpuDrivers: kotlinx.coroutines.flow.StateFlow<List<GpuDriver>>
    val gpuDriver: kotlinx.coroutines.flow.StateFlow<String?>
    val gpuName: kotlinx.coroutines.flow.StateFlow<String>
    val driverLists: kotlinx.coroutines.flow.StateFlow<Map<DriverSource, com.dfdx047.dragonrage.AppViewModel.DriverList>>
    val driverRunStatus: kotlinx.coroutines.flow.StateFlow<DriverRunStatus?>
    fun importDriver(uri: android.net.Uri): Any
    fun selectDriver(id: String?): Any
    fun deleteDriver(d: GpuDriver): Any
    fun loadDrivers(source: DriverSource, again: Boolean = false)
    fun downloadDriver(asset: DriverAsset): Any
}

/** Mali-G52 (Bifrost, MaliSX2 0.2.0 on), G57, G68, G77, G78 (Valhall v9), G310, G510, G610, G615, G710, G715, G720, G725.
 *  No word boundary after the number so "G78AE" matches; a longer model number ("G5710") does not. */
private val MALISX2_GPUS = Regex("""\bG(?:52|57|68|77|78|310|510|610|615|710|715|720|725)(?!\d)""", RegexOption.IGNORE_CASE)
fun isMaliSx2Gpu(gpu: String) =
    (gpu.contains("Mali", ignoreCase = true) || gpu.contains("Immortalis", ignoreCase = true)) && MALISX2_GPUS.containsMatchIn(gpu)

object DriverSources {
    private const val CACHE_TTL_MS = 15 * 60 * 1000L
    private data class Cached(val at: Long, val list: List<DriverRelease>)
    private val cache = java.util.concurrent.ConcurrentHashMap<DriverSource, Cached>()

    /** The newest releases of a source that have a driver package to download (GitHub's API, no login). */
    suspend fun releases(source: DriverSource, count: Int = 15, forceRefresh: Boolean = false): List<DriverRelease> {
        val now = System.currentTimeMillis()
        if (!forceRefresh) {
            cache[source]?.let { if (now - it.at < CACHE_TTL_MS) return it.list }
        }
        val a = JSONArray(Net.getText("https://api.github.com/repos/${source.repo}/releases?per_page=$count"))
        val out = mutableListOf<DriverRelease>()
        for (i in 0 until a.length()) {
            val r = a.optJSONObject(i) ?: continue
            if (r.optBoolean("draft")) continue
            val assets = mutableListOf<DriverAsset>()
            r.optJSONArray("assets")?.let { list ->
                for (j in 0 until list.length()) {
                    val x = list.optJSONObject(j) ?: continue
                    val name = x.optString("name")
                    if (!name.endsWith(".zip", true) && !name.endsWith(".adpkg", true)) continue
                    if (!source.androidZip(name)) continue
                    assets += DriverAsset(name, x.optString("browser_download_url"), x.optLong("size"))
                }
            }
            if (assets.isEmpty()) continue
            out += DriverRelease(
                title = r.optString("name").ifBlank { r.optString("tag_name") },
                tag = r.optString("tag_name"),
                date = r.optString("published_at").take(10),
                assets = assets,
            )
        }
        cache[source] = Cached(now, out)
        return out
    }
}
