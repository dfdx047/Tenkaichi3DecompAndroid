// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import com.dfdx047.dragonrage.R
import java.io.FileInputStream
import java.io.IOException
import java.security.MessageDigest
import java.util.Locale
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** Result of the non-blocking ISO verifier (BT2, BT3, BT4). */
sealed interface IsoCheckResult {
    data class Ok(val summary: String) : IsoCheckResult
    data class Warning(
        val uri: Uri,
        val title: String,
        val detail: String,
        val canContinue: Boolean = true,
    ) : IsoCheckResult
}

/**
 * Non-blocking ISO pre-check for BT2, BT3, and BT4.
 * Detects wrong game, wrong region, modified/translated ISO, truncated download, or non-ISO format,
 * and shows a clear warning while still letting the user proceed when possible ("Continuar mesmo assim").
 */
object IsoVerifier {

    private const val BT2_ELF = "SLUS_214.41"
    private const val BT3_ELF = "SLUS_216.78"
    private const val BT4_ELF = "SLUS_219.78"
    private const val BTBR_ELF = "SLBR_220.78"
    private const val BTBR_ELF_SHA1 = "b44d73290708bd1d6b5f8899449f383cc974a64a"
    private const val BT4_DBZ4_EN = Bt4Installer.INDEX_SHA1_EN
    private const val BT4_DBZ4_ES = Bt4Installer.INDEX_SHA1_ES

    suspend fun verify(context: Context, resolver: ContentResolver, uri: Uri, expected: Game): IsoCheckResult = withContext(Dispatchers.IO) {
        val name = resolver.displayName(uri)
        val pfd = resolver.openFileDescriptor(uri, "r")
            ?: return@withContext IsoCheckResult.Warning(uri, "Não foi possível abrir o arquivo", "O Android não liberou acesso de leitura para \"$name\".", canContinue = false)

        pfd.use {
            val channel = FileInputStream(pfd.fileDescriptor).channel
            val fileSize = runCatching { channel.size() }.getOrDefault(0L)
            val iso = try {
                IsoImage.open(pfd)
            } catch (_: IOException) {
                val hint = GameDataInstaller.notIsoMessage(context, channel)
                return@withContext IsoCheckResult.Warning(
                    uri = uri,
                    title = "Arquivo não reconhecido como ISO/CHD PS2",
                    detail = "$hint\n\nArquivo: $name (${formatBytes(fileSize)})",
                    canContinue = false,
                )
            }
            iso.use {
                val foundSerial = iso.files.map { it.path }.firstOrNull {
                    Regex("^S[LC][A-Z]{2}_\\d{3}\\.\\d{2}$", RegexOption.IGNORE_CASE).matches(it)
                } ?: "?"
                val logicalSize = if (iso.isChd) iso.size else fileSize

                when (expected) {
                    Game.BT2 -> verifyBt2(uri, name, logicalSize, fileSize, iso, foundSerial)
                    Game.BT3 -> verifyBt3(uri, name, logicalSize, fileSize, iso, foundSerial)
                    Game.BT4 -> verifyBt4(uri, name, logicalSize, fileSize, iso, foundSerial)
                    Game.BTBR -> verifyBtbr(context, uri, name, logicalSize, fileSize, iso, foundSerial)
                }
            }
        }
    }

    private fun sizeBadge(iso: IsoImage, physSize: Long): String =
        if (iso.isChd) "CHD ${formatBytes(physSize)} (${formatBytes(iso.size)} lógico)" else formatBytes(physSize)

    private fun verifyBt2(uri: Uri, name: String, size: Long, physSize: Long, iso: IsoImage, serial: String): IsoCheckResult {
        val hasBt2 = iso.find(BT2_ELF) != null
        if (!hasBt2) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem diferente da esperada (BT2)",
                detail = "Esperado: Budokai Tenkaichi 2 USA ($BT2_ELF).\nEncontrado: $serial em \"$name\" (${sizeBadge(iso, physSize)}).\n\nSe for uma imagem modificada/traduzida, você pode tentar continuar mesmo assim, mas o jogo pode não iniciar se a região for incompatível.",
                canContinue = true,
            )
        }
        if (size < 1_500_000_000L) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem possivelmente incompleta",
                detail = "O disco \"$name\" tem apenas ${sizeBadge(iso, physSize)} (o normal para BT2 USA é ~2,0–3,0 GB).\nSe o download foi interrompido, podem ocorrer travamentos durante lutas.\n\nDeseja continuar mesmo assim?",
                canContinue = true,
            )
        }
        return IsoCheckResult.Ok("BT2 USA ($BT2_ELF) verificado · ${sizeBadge(iso, physSize)}")
    }

    private fun verifyBt3(uri: Uri, name: String, size: Long, physSize: Long, iso: IsoImage, serial: String): IsoCheckResult {
        val hasBt3 = iso.find(BT3_ELF) != null
        val hasDbzp = iso.find("BIN/DBZP.BIN") != null
        if (!hasBt3 || !hasDbzp) {
            val other = when {
                iso.find(BT4_ELF) != null -> "Budokai Tenkaichi 4 ($BT4_ELF) — use a aba do BT4!"
                iso.find(BT2_ELF) != null -> "Budokai Tenkaichi 2 ($BT2_ELF) — use a aba do BT2!"
                else -> "Serial detectado: $serial"
            }
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem não corresponde ao BT3 USA oficial",
                detail = "Esperado: Budokai Tenkaichi 3 USA ($BT3_ELF + BIN/DBZP.BIN).\n$other\nArquivo: \"$name\" (${sizeBadge(iso, physSize)}).\n\nVocê pode continuar mesmo assim se quiser testar uma imagem customizada.",
                canContinue = true,
            )
        }
        val take = iso.files.filter { val u = it.path.uppercase(); u == BT3_ELF || u.startsWith("BIN/") || u.startsWith("DATA/") }
        val end = take.maxOfOrNull { it.offset + it.size } ?: 0L
        if (end > iso.size) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem truncada / download incompleto",
                detail = "Os arquivos internos chegam a ${formatBytes(end)}, mas a imagem termina em ${formatBytes(iso.size)}.\nRecomendamos baixar novamente a ISO/CHD.\n\nDeseja tentar continuar mesmo assim?",
                canContinue = true,
            )
        }
        // Check if modified/translated vs clean USA Redump size (~2.9–4.5 GB)
        val dbzp = iso.find("BIN/DBZP.BIN")!!
        val dbzpBytes = iso.read(dbzp.offset, dbzp.size.toInt())
        val sha1 = MessageDigest.getInstance("SHA-1").digest(dbzpBytes).joinToString("") { "%02x".format(Locale.ROOT, it) }
        if (sha1 != "97f2685b2c4e36947bb7aa10a5e95a3c42a37a4e") {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem modificada ou traduzida detectada",
                detail = "O arquivo \"$name\" ($BT3_ELF) parece ser uma tradução ou modificação da ISO USA original.\n\nO DragonRage consegue rodar a maioria das traduções e mods de dados, mas alterações de código da ISO não são aplicadas pela engine.\n\nDeseja continuar mesmo assim?",
                canContinue = true,
            )
        }
        return IsoCheckResult.Ok("BT3 USA ($BT3_ELF) íntegro · ${sizeBadge(iso, physSize)}")
    }

    private fun verifyBt4(uri: Uri, name: String, size: Long, physSize: Long, iso: IsoImage, serial: String): IsoCheckResult {
        val hasBt4 = iso.find(BT4_ELF) != null
        val index = iso.find("BIN/DBZ4.BIN")
        if (!hasBt4 || index == null) {
            val other = when {
                iso.find(BT3_ELF) != null -> "Budokai Tenkaichi 3 ($BT3_ELF) — use a aba do BT3!"
                iso.find(BT2_ELF) != null -> "Budokai Tenkaichi 2 ($BT2_ELF) — use a aba do BT2!"
                else -> "Serial detectado: $serial"
            }
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem não corresponde ao BT4 Beta 14 Rev2",
                detail = "Esperado: Budokai Tenkaichi 4 Beta 14 Rev2 ($BT4_ELF + BIN/DBZ4.BIN).\n$other\nArquivo: \"$name\" (${sizeBadge(iso, physSize)}).\n\nDeseja tentar continuar mesmo assim?",
                canContinue = true,
            )
        }
        if (size < 5_000_000_000L) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Imagem do BT4 menor que o esperado",
                detail = "O arquivo \"$name\" tem ${sizeBadge(iso, physSize)} (o normal para BT4 B14 Rev2 é ~5,5 GB).\nPode estar incompleto ou ser uma revisão diferente.\n\nDeseja continuar mesmo assim?",
                canContinue = true,
            )
        }
        val db = iso.read(index.offset, minOf(index.size, 16L shl 20).toInt())
        val sha1 = MessageDigest.getInstance("SHA-1").digest(db).joinToString("") { "%02x".format(Locale.ROOT, it) }
        if (sha1 != BT4_DBZ4_EN && sha1 != BT4_DBZ4_ES) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = "Versão modificada do BT4 detectada",
                detail = "BIN/DBZ4.BIN tem assinatura ${sha1.take(8)} (diferente da Beta 14 Rev2 EN/ES padrão).\nSe for um mod customizado sobre BT4, a verificação estrita pode recusar arquivos alterados.\n\nDeseja continuar mesmo assim?",
                canContinue = true,
            )
        }
        return IsoCheckResult.Ok("BT4 Beta 14 Rev2 (${if (sha1 == BT4_DBZ4_EN) "EN" else "ES"}) íntegro · ${sizeBadge(iso, physSize)}")
    }

    /**
     * Non-blocking pre-check for DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios).
     * Inspects SYSTEM.CNF, main PS2 ELF, AFS and DBZ packages, and warns when the user picks a
     * stock BT2, BT3 USA or BT4 Beta 14 Rev2 ISO/CHD in the wrong slot — always keeping canContinue=true
     * so future Beta 5 revisions and custom builds remain installable.
     */
    private fun verifyBtbr(context: Context, uri: Uri, name: String, size: Long, physSize: Long, iso: IsoImage, serial: String): IsoCheckResult {
        val bootElf = parseSystemCnfBoot(iso) ?: serial
        val afsFiles = iso.files.filter { it.path.uppercase(Locale.ROOT).endsWith(".AFS") }
        val dbzp = iso.find("BIN/DBZP.BIN")
        val dbz4 = iso.find("BIN/DBZ4.BIN")
        val btbrElf = iso.find(BTBR_ELF)
        val beta5Bin = iso.find("BOOT/BETA5.BIN")
        val dbspBin = iso.find("BOOT/DBSP.BIN")
        val pak3brCount = (0..4).count { iso.find("DATA/PAK3BR$it.AFS") != null }

        // 1. Detect stock BT2 ISO in the BTBR slot
        if (iso.find(BT2_ELF) != null && dbzp == null && dbz4 == null && dbspBin == null) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = context.getString(R.string.btbr_iso_wrong_bt2_title),
                detail = context.getString(R.string.btbr_iso_wrong_bt2_detail, BT2_ELF, name, formatBytes(size)),
                canContinue = true,
            )
        }

        // 2. Detect unmodified stock BT3 USA ISO in the BTBR slot
        if (iso.find(BT3_ELF) != null && dbzp != null && dbz4 == null && beta5Bin == null) {
            val dbzpBytes = iso.read(dbzp.offset, minOf(dbzp.size, 16L shl 20).toInt())
            val sha1 = MessageDigest.getInstance("SHA-1").digest(dbzpBytes).joinToString("") { "%02x".format(Locale.ROOT, it) }
            if (sha1 == "97f2685b2c4e36947bb7aa10a5e95a3c42a37a4e") {
                return IsoCheckResult.Warning(
                    uri = uri,
                    title = context.getString(R.string.btbr_iso_wrong_bt3_title),
                    detail = context.getString(R.string.btbr_iso_wrong_bt3_detail, BT3_ELF),
                    canContinue = true,
                )
            }
        }

        // 3. Detect unmodified stock BT4 Beta 14 Rev2 ISO in the BTBR slot
        if (iso.find(BT4_ELF) != null && dbz4 != null && beta5Bin == null) {
            val dbBytes = iso.read(dbz4.offset, minOf(dbz4.size, 16L shl 20).toInt())
            val sha1 = MessageDigest.getInstance("SHA-1").digest(dbBytes).joinToString("") { "%02x".format(Locale.ROOT, it) }
            if (sha1 == BT4_DBZ4_EN || sha1 == BT4_DBZ4_ES) {
                return IsoCheckResult.Warning(
                    uri = uri,
                    title = context.getString(R.string.btbr_iso_wrong_bt4_title),
                    detail = context.getString(R.string.btbr_iso_wrong_bt4_detail, BT4_ELF),
                    canContinue = true,
                )
            }
        }

        // 4. Truncation check (non-blocking), including BOOT/BETA5.BIN & BOOT/DBSP.BIN
        val tracked = iso.files.filter {
            val u = it.path.uppercase(Locale.ROOT)
            u == bootElf.uppercase(Locale.ROOT) || u.startsWith("BOOT/") || u.startsWith("BIN/") ||
                u.startsWith("DATA/") || u.endsWith(".AFS")
        }
        val end = tracked.maxOfOrNull { it.offset + it.size } ?: 0L
        if (end > iso.size) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = context.getString(R.string.btbr_iso_truncated_title),
                detail = context.getString(R.string.btbr_iso_truncated_detail, formatBytes(end), name, formatBytes(iso.size)),
                canContinue = true,
            )
        }

        // 5. Verify official DBSBT Beta 5 signature (SLBR_220.78 + BOOT/BETA5.BIN + BOOT/DBSP.BIN + PAK3BR0..4.AFS)
        if (btbrElf != null && beta5Bin != null && dbspBin != null && pak3brCount == 5) {
            val elfBytes = iso.read(btbrElf.offset, minOf(btbrElf.size, 8L shl 20).toInt())
            val elfSha1 = MessageDigest.getInstance("SHA-1").digest(elfBytes).joinToString("") { "%02x".format(Locale.ROOT, it) }
            val tag = if (elfSha1 == BTBR_ELF_SHA1) "$BTBR_ELF · Beta 5 oficial" else "$BTBR_ELF · Beta 5"
            return IsoCheckResult.Ok(
                context.getString(R.string.btbr_iso_ok, tag, pak3brCount, sizeBadge(iso, physSize)),
            )
        }

        // 6. Verify presence of AFS/DBZ containers (non-blocking)
        if (afsFiles.isEmpty() && dbzp == null && dbz4 == null && dbspBin == null) {
            return IsoCheckResult.Warning(
                uri = uri,
                title = context.getString(R.string.btbr_iso_missing_dbz_title),
                detail = context.getString(R.string.btbr_iso_missing_dbz_detail, bootElf, name, sizeBadge(iso, physSize)),
                canContinue = true,
            )
        }

        return IsoCheckResult.Ok(
            context.getString(R.string.btbr_iso_ok, bootElf, afsFiles.size, sizeBadge(iso, physSize)),
        )
    }

    private fun parseSystemCnfBoot(iso: IsoImage): String? {
        val cnf = iso.find("SYSTEM.CNF") ?: return null
        val raw = runCatching { iso.read(cnf.offset, minOf(cnf.size, 4096L).toInt()) }.getOrNull() ?: return null
        val text = String(raw, Charsets.ISO_8859_1)
        val match = Regex("(?i)BOOT2\\s*=\\s*cdrom0:\\\\?([^;\\r\\n]+)").find(text) ?: return null
        return match.groupValues[1].trim().replace('\\', '/').substringAfterLast('/')
    }
}
