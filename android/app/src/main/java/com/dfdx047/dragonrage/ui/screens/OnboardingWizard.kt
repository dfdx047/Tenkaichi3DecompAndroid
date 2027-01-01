// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Memory
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/**
 * Interactive tap-to-advance Onboarding Wizard guided by a cute animated Mini Dragon Ball Mascot.
 * Step 1 ALWAYS asks Snapdragon (Adreno) vs Mali (MediaTek/Exynos) first (with auto-detection)
 * and applies optimal recommended graphics settings immediately.
 */
@Composable
fun OnboardingWizardDialog(
    detectedGpu: String,
    onSelectHardware: (isSnapdragon: Boolean) -> Unit,
    onFinish: () -> Unit,
) {
    val autoMali = detectedGpu.contains("mali", ignoreCase = true) || detectedGpu.contains("immortalis", ignoreCase = true)
    val autoSnapdragon = detectedGpu.contains("adreno", ignoreCase = true)
    var step by remember { mutableIntStateOf(0) }
    var chosenSnapdragon by remember { mutableStateOf<Boolean?>(if (autoSnapdragon) true else if (autoMali) false else null) }
    val totalSteps = 4

    Dialog(
        onDismissRequest = onFinish,
        properties = DialogProperties(usePlatformDefaultWidth = false, dismissOnBackPress = true, dismissOnClickOutside = false),
    ) {
        Surface(
            modifier = Modifier.fillMaxWidth(0.92f).clip(RoundedCornerShape(24.dp)),
            color = Color(0xFF121526),
            tonalElevation = 8.dp,
        ) {
            Column(
                Modifier
                    .verticalScroll(rememberScrollState())
                    .border(1.5.dp, Dbz.SaiyanGold.copy(alpha = 0.55f), RoundedCornerShape(24.dp))
                    .padding(20.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(14.dp),
            ) {
                // Header + Skip
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "GUIA DRAGON RAGE · ${step + 1}/$totalSteps",
                        style = MaterialTheme.typography.labelMedium,
                        fontWeight = FontWeight.Black,
                        color = Dbz.SaiyanGold,
                        modifier = Modifier.weight(1f),
                    )
                    TextButton(onClick = onFinish) { Text("Pular") }
                }

                // Animated Mini Dragon Ball Mascot!
                MiniDragonBallMascot(size = 112.dp, excited = step == totalSteps - 1)

                // Speech bubble
                Box(
                    Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(16.dp))
                        .background(Color(0xFF1B2038))
                        .border(1.dp, Dbz.KiBlue.copy(alpha = 0.35f), RoundedCornerShape(16.dp))
                        .padding(14.dp),
                ) {
                    when (step) {
                        0 -> Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                            Text(
                                "Oi! Eu sou a Esfera Guia! Qual é o processador do seu celular?",
                                style = MaterialTheme.typography.titleMedium,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                            if (detectedGpu.isNotBlank()) {
                                Text(
                                    "GPU detectada automaticamente: $detectedGpu",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = Dbz.KiBlue,
                                )
                            }
                            Text(
                                "Escolha abaixo para eu configurar automaticamente o melhor renderizador, resolução e ZeroFG 2.0 para o seu aparelho:",
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFBDC3D8),
                            )
                            Row(horizontalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxWidth()) {
                                HardwareChoiceCard(
                                    title = "Snapdragon",
                                    subtitle = "GPU Adreno · Vulkan + Drivers Turnip",
                                    selected = chosenSnapdragon == true,
                                    accent = Dbz.KiBlue,
                                    modifier = Modifier.weight(1f),
                                ) {
                                    chosenSnapdragon = true
                                    onSelectHardware(true)
                                }
                                HardwareChoiceCard(
                                    title = "Mali / Exynos",
                                    subtitle = "MediaTek / Samsung · Estável + ZeroFG",
                                    selected = chosenSnapdragon == false,
                                    accent = Dbz.SaiyanGold,
                                    modifier = Modifier.weight(1f),
                                ) {
                                    chosenSnapdragon = false
                                    onSelectHardware(false)
                                }
                            }
                        }
                        1 -> Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                            Text(
                                "Gráficos & ZeroFG 2.0 (60 FPS suaves!)",
                                style = MaterialTheme.typography.titleMedium,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                            Text(
                                "• Resolução Interna: 1x dá mais FPS e menos calor; 2x deixa o jogo super nítido em aparelhos fortes.\n" +
                                "• ZeroFG 2.0: dobra a fluidez para 60 FPS com perfis Desempenho, Equilibrado ou Qualidade — sem quebrar o timing de luta nem o online!\n" +
                                "• Efeitos Lite: desliga brilhos pesados em celulares de entrada para manter 100% de velocidade.",
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFD2D7E8),
                            )
                        }
                        2 -> Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                            Text(
                                "Visual Personalizado & Câmera Sparking! ZERO",
                                style = MaterialTheme.typography.titleMedium,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                            Text(
                                "• Barra de Vida na Tela Inicial: escolha entre Original, Sparking! ZERO ou BT3 Rebuild.\n" +
                                "• Seleção de Personagens: experimente a grade clássica ou o novo estilo BT3 Rebuild com lutadores 3D dos dois lados!\n" +
                                "• Câmera Sparking! ZERO: ângulo cinematográfico mais aberto e dinâmico na aba Gráficos.",
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFD2D7E8),
                            )
                        }
                        else -> Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                            Text(
                                "Controles, Mods, Texturas & Conquistas!",
                                style = MaterialTheme.typography.titleMedium,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                            Text(
                                "• Toque direto nos menus do jogo + suporte completo a controles USB/Bluetooth.\n" +
                                "• Mods em Mais > Mods: Personagens, Estágios (.unk), Músicas (.adx/.mp3/.wav/.flac) e Scripts Lua!\n" +
                                "• Conquistas (RetroAchievements) em Mais > Conquistas com aviso dourado no canto da tela!\n" +
                                "Você pode rever este guia quando quiser em Mais > Ajustes.",
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFD2D7E8),
                            )
                        }
                    }
                }

                // Step indicator dots
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    repeat(totalSteps) { idx ->
                        Box(
                            Modifier
                                .size(if (idx == step) 10.dp else 7.dp)
                                .clip(CircleShape)
                                .background(if (idx == step) Dbz.SaiyanGold else Color.White.copy(alpha = 0.25f)),
                        )
                    }
                }

                // Navigation buttons
                Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    if (step > 0) {
                        OutlinedButton(onClick = { step-- }, modifier = Modifier.weight(1f)) {
                            Text("Voltar")
                        }
                    }
                    Button(
                        onClick = {
                            if (step == 0 && chosenSnapdragon != null) {
                                onSelectHardware(chosenSnapdragon!!)
                            }
                            if (step < totalSteps - 1) step++ else onFinish()
                        },
                        modifier = Modifier.weight(1f),
                    ) {
                        Icon(if (step == totalSteps - 1) Icons.Rounded.AutoAwesome else Icons.Rounded.CheckCircle, null, Modifier.size(18.dp))
                        Spacer(Modifier.size(6.dp))
                        Text(if (step == totalSteps - 1) "Começar a Jogar!" else "Próximo")
                    }
                }
            }
        }
    }
}

@Composable
private fun HardwareChoiceCard(
    title: String,
    subtitle: String,
    selected: Boolean,
    accent: Color,
    modifier: Modifier = Modifier,
    onClick: () -> Unit,
) {
    Column(
        modifier
            .clip(RoundedCornerShape(14.dp))
            .background(if (selected) accent.copy(alpha = 0.20f) else Color(0xFF13172A))
            .border(if (selected) 2.dp else 1.dp, if (selected) accent else Color.White.copy(alpha = 0.16f), RoundedCornerShape(14.dp))
            .clickable(onClick = onClick)
            .padding(12.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Icon(Icons.Rounded.Memory, null, tint = if (selected) accent else Color.White.copy(alpha = 0.7f), modifier = Modifier.size(24.dp))
        Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Black, color = Color.White, textAlign = TextAlign.Center)
        Text(subtitle, style = MaterialTheme.typography.labelSmall, color = Color(0xFFB5BCD4), textAlign = TextAlign.Center)
    }
}

/** Cute animated 4-star Mini Dragon Ball mascot with glowing Ki aura, glossy reflection, and friendly eyes. */
@Composable
fun MiniDragonBallMascot(size: Dp = 104.dp, excited: Boolean = false) {
    val inf = rememberInfiniteTransition(label = "mascot")
    val bob by inf.animateFloat(
        initialValue = -5f,
        targetValue = 5f,
        animationSpec = infiniteRepeatable(tween(1100, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "bob",
    )
    val aura by inf.animateFloat(
        initialValue = 0.85f,
        targetValue = 1.12f,
        animationSpec = infiniteRepeatable(tween(900, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "aura",
    )

    Box(Modifier.size(size).offset(y = bob.dp), contentAlignment = Alignment.Center) {
        Canvas(Modifier.fillMaxSize()) {
            val c = Offset(this.size.width / 2f, this.size.height / 2f)
            val r = this.size.minDimension * 0.36f

            // Outer golden Ki aura
            drawCircle(
                brush = Brush.radialGradient(
                    colors = listOf(Dbz.SaiyanGold.copy(alpha = 0.45f), Dbz.GiOrange.copy(alpha = 0.12f), Color.Transparent),
                    center = c,
                    radius = r * 1.48f * aura,
                ),
                radius = r * 1.48f * aura,
                center = c,
            )

            // Dragon Ball body gradient
            drawCircle(
                brush = Brush.radialGradient(
                    colors = listOf(Color(0xFFFFE57F), Color(0xFFFFA726), Color(0xFFE65100)),
                    center = Offset(c.x - r * 0.25f, c.y - r * 0.25f),
                    radius = r * 1.35f,
                ),
                radius = r,
                center = c,
            )
            drawCircle(color = Color(0xFFFFD54F), radius = r, center = c, style = Stroke(width = 2.5f))

            // Glossy top-left shine
            drawCircle(
                color = Color.White.copy(alpha = 0.45f),
                radius = r * 0.24f,
                center = Offset(c.x - r * 0.36f, c.y - r * 0.38f),
            )

            // Cute expressive eyes
            val eyeY = c.y - r * 0.05f
            val eyeDx = r * 0.32f
            for (dir in listOf(-1f, 1f)) {
                val ex = c.x + dir * eyeDx
                drawCircle(Color(0xFF1A120A), radius = r * 0.13f, center = Offset(ex, eyeY))
                drawCircle(Color.White, radius = r * 0.048f, center = Offset(ex - r * 0.03f, eyeY - r * 0.04f))
            }

            // Happy smile
            val smile = Path().apply {
                moveTo(c.x - r * 0.18f, c.y + r * 0.18f)
                quadraticTo(c.x, c.y + r * (if (excited) 0.40f else 0.32f), c.x + r * 0.18f, c.y + r * 0.18f)
            }
            drawPath(smile, Color(0xFF3E1800), style = Stroke(width = 3.5f))

            // Four tiny red stars on forehead/cheeks
            val starCenters = listOf(
                Offset(c.x - r * 0.22f, c.y - r * 0.42f),
                Offset(c.x + r * 0.22f, c.y - r * 0.42f),
                Offset(c.x - r * 0.45f, c.y + r * 0.32f),
                Offset(c.x + r * 0.45f, c.y + r * 0.32f),
            )
            for (sc in starCenters) {
                val p = Path()
                val sr = r * 0.10f
                for (i in 0 until 10) {
                    val ang = -PI / 2.0 + i * PI / 5.0
                    val rad = if (i % 2 == 0) sr else sr * 0.45f
                    val px = sc.x + (cos(ang) * rad).toFloat()
                    val py = sc.y + (sin(ang) * rad).toFloat()
                    if (i == 0) p.moveTo(px, py) else p.lineTo(px, py)
                }
                p.close()
                drawPath(p, Dbz.StarRed)
            }
        }
    }
}
