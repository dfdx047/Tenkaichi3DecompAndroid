package com.dfdx047.dragonrage.data

import android.content.ContentValues
import android.content.Context
import android.net.Uri
import android.os.Environment
import android.provider.MediaStore
import android.util.Base64
import org.json.JSONObject
import java.io.File
import java.security.SecureRandom
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import javax.crypto.Cipher
import javax.crypto.SecretKeyFactory
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.PBEKeySpec
import javax.crypto.spec.SecretKeySpec

/**
 * Keeps online account identities (BT3 Dragon Net, BT4 Online/Ranked, and nicknames) recoverable across
 * app uninstalls, ISO reinstalls, and device migrations:
 *
 *  1. Mirrors identity files between external game folders and internal `filesDir` (which is selectively
 *     included in Android Auto Backup via `data_extraction_rules.xml` / `backup_rules.xml`).
 *  2. Exports/imports a portable `.dracct` backup file (optionally encrypted with PBKDF2-SHA256 + AES-256-GCM)
 *     so players can also save their account key to Downloads / Drive / another device.
 */
object AccountBackup {
    private const val BT4_ACCOUNT = "bt4_profile_account.txt"
    private const val BT3_ACCOUNT = "dragonnet-device.txt"
    private const val BT3_COMMUNITY_ACCOUNT = "bt3-community-private.txt"
    private const val NAMES_FILE = "account_names.json"
    private const val PBKDF2_ITERS = 120_000

    private fun readTrimmed(f: File): String =
        runCatching { if (f.exists() && f.isFile) f.readText().trim() else "" }.getOrDefault("")

    private fun writeAtomic(target: File, text: String) {
        target.parentFile?.mkdirs()
        val tmp = File(target.parentFile, target.name + ".tmp")
        tmp.writeText(text)
        if (!tmp.renameTo(target)) {
            target.writeText(text)
            tmp.delete()
        }
    }

    private fun mirrorPair(internalFile: File, externalFile: File) {
        val internalText = readTrimmed(internalFile)
        val externalText = readTrimmed(externalFile)
        when {
            internalText.isEmpty() && externalText.isNotEmpty() -> writeAtomic(internalFile, externalText + "\n")
            externalText.isEmpty() && internalText.isNotEmpty() -> writeAtomic(externalFile, internalText + "\n")
            internalText.isNotEmpty() && externalText.isNotEmpty() && internalText != externalText -> {
                if (externalFile.lastModified() >= internalFile.lastModified()) {
                    writeAtomic(internalFile, externalText + "\n")
                } else {
                    writeAtomic(externalFile, internalText + "\n")
                }
            }
        }
    }

    /**
     * Synchronizes account credentials and nicknames between `filesDir` (Auto Backup target) and external
     * game directories. Safe to call on every app startup.
     */
    fun syncDurableCopies(context: Context, base: File) {
        runCatching {
            val internalDir = context.filesDir
            mirrorPair(File(internalDir, BT4_ACCOUNT), File(base, "bt4/$BT4_ACCOUNT"))
            mirrorPair(File(internalDir, BT3_ACCOUNT), File(base, "gamedata/$BT3_ACCOUNT"))
            mirrorPair(File(internalDir, BT3_COMMUNITY_ACCOUNT), File(base, "gamedata/$BT3_COMMUNITY_ACCOUNT"))

            val namesFile = File(internalDir, NAMES_FILE)
            val bt3NameFile = File(base, "online_name.txt")
            val bt4NameFile = File(base, "bt4/online_name.txt")
            val bt2NameFile = File(base, "bt2/user/online_name")

            val saved = runCatching {
                if (namesFile.exists()) JSONObject(namesFile.readText()) else JSONObject()
            }.getOrDefault(JSONObject())

            val bt3 = readTrimmed(bt3NameFile).ifEmpty { saved.optString("bt3", "") }
            val bt4 = readTrimmed(bt4NameFile).ifEmpty { saved.optString("bt4", "") }
            val bt2 = readTrimmed(bt2NameFile).ifEmpty { saved.optString("bt2", "") }

            if (bt3.isNotEmpty() && readTrimmed(bt3NameFile).isEmpty()) writeAtomic(bt3NameFile, bt3 + "\n")
            if (bt4.isNotEmpty() && readTrimmed(bt4NameFile).isEmpty()) writeAtomic(bt4NameFile, bt4 + "\n")
            if (bt2.isNotEmpty() && readTrimmed(bt2NameFile).isEmpty()) writeAtomic(bt2NameFile, bt2 + "\n")

            if (bt3.isNotEmpty() || bt4.isNotEmpty() || bt2.isNotEmpty()) {
                val next = JSONObject().apply {
                    if (bt3.isNotEmpty()) put("bt3", bt3)
                    if (bt4.isNotEmpty()) put("bt4", bt4)
                    if (bt2.isNotEmpty()) put("bt2", bt2)
                }
                if (next.toString() != saved.toString()) {
                    writeAtomic(namesFile, next.toString())
                }
            }
        }
    }

    private fun deriveKey(password: String, salt: ByteArray): SecretKeySpec {
        val spec = PBEKeySpec(password.toCharArray(), salt, PBKDF2_ITERS, 256)
        val raw = SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256").generateSecret(spec).encoded
        return SecretKeySpec(raw, "AES")
    }

    fun buildPayload(context: Context, base: File, password: String? = null): ByteArray {
        syncDurableCopies(context, base)
        val internalDir = context.filesDir
        val inner = JSONObject().apply {
            put("v", 1)
            put("exported_at", System.currentTimeMillis())
            val bt4 = readTrimmed(File(internalDir, BT4_ACCOUNT))
            val bt3 = readTrimmed(File(internalDir, BT3_ACCOUNT))
            val bt3Community = readTrimmed(File(internalDir, BT3_COMMUNITY_ACCOUNT))
            if (bt4.isNotEmpty()) put("bt4_account", bt4)
            if (bt3.isNotEmpty()) put("bt3_account", bt3)
            if (bt3Community.isNotEmpty()) put("bt3_community_account", bt3Community)
            val bt3Name = readTrimmed(File(base, "online_name.txt"))
            val bt4Name = readTrimmed(File(base, "bt4/online_name.txt"))
            val bt2Name = readTrimmed(File(base, "bt2/user/online_name"))
            if (bt3Name.isNotEmpty()) put("bt3_name", bt3Name)
            if (bt4Name.isNotEmpty()) put("bt4_name", bt4Name)
            if (bt2Name.isNotEmpty()) put("bt2_name", bt2Name)
        }
        if (inner.optString("bt4_account").isEmpty() && inner.optString("bt3_account").isEmpty() && inner.optString("bt3_community_account").isEmpty()) {
            throw IllegalStateException("No online account found to export yet")
        }
        val plain = inner.toString().toByteArray(Charsets.UTF_8)
        if (password.isNullOrEmpty()) {
            return JSONObject().apply {
                put("format", "dragonrage-account-v1")
                put("encrypted", false)
                put("data", inner)
            }.toString(2).toByteArray(Charsets.UTF_8)
        }
        val rng = SecureRandom()
        val salt = ByteArray(16).also { rng.nextBytes(it) }
        val iv = ByteArray(12).also { rng.nextBytes(it) }
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, deriveKey(password, salt), GCMParameterSpec(128, iv))
        val ciphertext = cipher.doFinal(plain)
        return JSONObject().apply {
            put("format", "dragonrage-account-v1")
            put("encrypted", true)
            put("kdf", "PBKDF2WithHmacSHA256")
            put("iters", PBKDF2_ITERS)
            put("salt", Base64.encodeToString(salt, Base64.NO_WRAP))
            put("iv", Base64.encodeToString(iv, Base64.NO_WRAP))
            put("ciphertext", Base64.encodeToString(ciphertext, Base64.NO_WRAP))
        }.toString(2).toByteArray(Charsets.UTF_8)
    }

    fun exportToDownloads(context: Context, base: File, password: String? = null): Pair<Uri, String> {
        val bytes = buildPayload(context, base, password)
        val name = "DragonRage-Account-" + SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(Date()) + ".dracct"
        val resolver = context.contentResolver
        val values = ContentValues().apply {
            put(MediaStore.Downloads.DISPLAY_NAME, name)
            put(MediaStore.Downloads.MIME_TYPE, "application/octet-stream")
            put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS)
            put(MediaStore.MediaColumns.IS_PENDING, 1)
        }
        val uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
            ?: throw IllegalStateException("Downloads is not available")
        try {
            val out = resolver.openOutputStream(uri) ?: throw IllegalStateException("Could not write backup file")
            out.use { it.write(bytes) }
            resolver.update(uri, ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }, null, null)
        } catch (e: Exception) {
            runCatching { resolver.delete(uri, null, null) }
            throw e
        }
        return uri to name
    }

    /** Restores accounts from a `.dracct` backup URI. Returns number of accounts restored (BT3/BT4). */
    fun importFromUri(context: Context, base: File, uri: Uri, password: String? = null): Int {
        val raw = context.contentResolver.openInputStream(uri)?.use { it.readBytes() }
            ?: throw IllegalStateException("Could not open backup file")
        val envelope = JSONObject(String(raw, Charsets.UTF_8))
        if (envelope.optString("format") != "dragonrage-account-v1") {
            throw IllegalArgumentException("Unsupported account backup format")
        }
        val inner: JSONObject = if (envelope.optBoolean("encrypted", false)) {
            if (password.isNullOrEmpty()) throw IllegalArgumentException("Password required for encrypted backup")
            val salt = Base64.decode(envelope.getString("salt"), Base64.DEFAULT)
            val iv = Base64.decode(envelope.getString("iv"), Base64.DEFAULT)
            val ct = Base64.decode(envelope.getString("ciphertext"), Base64.DEFAULT)
            val cipher = Cipher.getInstance("AES/GCM/NoPadding")
            cipher.init(Cipher.DECRYPT_MODE, deriveKey(password, salt), GCMParameterSpec(128, iv))
            JSONObject(String(cipher.doFinal(ct), Charsets.UTF_8))
        } else {
            envelope.getJSONObject("data")
        }
        val internalDir = context.filesDir
        var restored = 0
        val bt4 = inner.optString("bt4_account", "").trim()
        if (bt4.isNotEmpty()) {
            writeAtomic(File(internalDir, BT4_ACCOUNT), bt4 + "\n")
            writeAtomic(File(base, "bt4/$BT4_ACCOUNT"), bt4 + "\n")
            restored++
        }
        val bt3 = inner.optString("bt3_account", "").trim()
        if (bt3.isNotEmpty()) {
            writeAtomic(File(internalDir, BT3_ACCOUNT), bt3 + "\n")
            writeAtomic(File(base, "gamedata/$BT3_ACCOUNT"), bt3 + "\n")
            restored++
        }
        val bt3Community = inner.optString("bt3_community_account", "").trim()
        if (bt3Community.isNotEmpty()) {
            writeAtomic(File(internalDir, BT3_COMMUNITY_ACCOUNT), bt3Community + "\n")
            writeAtomic(File(base, "gamedata/$BT3_COMMUNITY_ACCOUNT"), bt3Community + "\n")
            restored++
        }
        val bt3Name = inner.optString("bt3_name", "").trim()
        val bt4Name = inner.optString("bt4_name", "").trim()
        val bt2Name = inner.optString("bt2_name", "").trim()
        if (bt3Name.isNotEmpty()) writeAtomic(File(base, "online_name.txt"), bt3Name + "\n")
        if (bt4Name.isNotEmpty()) writeAtomic(File(base, "bt4/online_name.txt"), bt4Name + "\n")
        if (bt2Name.isNotEmpty()) writeAtomic(File(base, "bt2/user/online_name"), bt2Name + "\n")
        syncDurableCopies(context, base)
        return restored
    }
}
