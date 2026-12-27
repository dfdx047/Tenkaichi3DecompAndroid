package com.dfdx047.dragonrage.data

import android.content.Context
import java.io.File

/**
 * Budokai Tenkaichi 2's own GPU driver choice & options. The installed drivers are shared across all 4 engines
 * (`GpuDrivers`: `files/drivers`), while BT2's active selection (`<root>/bt2/user/driver`) and advanced options
 * (`<root>/bt2/user/driver_opts.txt`) remain strictly isolated from BT3, BTBR, and BT4.
 */
object Bt2Drivers {
    private const val NONE_MARKER = "NONE"

    private fun file(paths: GamePaths) = File(paths.bt2Root, "user/driver")
    private fun optsFile(paths: GamePaths) = File(paths.bt2Root, "user/driver_opts.txt")

    fun selectedId(paths: GamePaths): String? =
        runCatching { file(paths).readText().trim() }.getOrNull()
            ?.takeIf { it.isNotEmpty() && !it.equals(NONE_MARKER, ignoreCase = true) }

    fun selected(context: Context, paths: GamePaths): GpuDriver? {
        val id = selectedId(paths) ?: return null
        return GpuDrivers(context, context.contentResolver).list().firstOrNull { it.id == id }
    }

    fun select(paths: GamePaths, id: String?) {
        val f = file(paths)
        f.parentFile?.mkdirs()
        if (id.isNullOrBlank()) f.writeText(NONE_MARKER) else f.writeText(id)
    }

    fun options(paths: GamePaths): DriverOptions = DriverOptions.load(optsFile(paths))

    fun saveOptions(paths: GamePaths, opts: DriverOptions) = DriverOptions.save(optsFile(paths), opts)
}
