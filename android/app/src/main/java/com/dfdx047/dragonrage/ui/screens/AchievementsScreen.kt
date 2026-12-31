// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.EmojiEvents
import androidx.compose.material.icons.rounded.Lock
import androidx.compose.material.icons.rounded.NotificationsActive
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Achievement
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.RetroAchievements
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

@Composable
fun AchievementsScreen(game: Game) {
    val ctx = LocalContext.current
    val ra = remember(ctx) { RetroAchievements.get(ctx) }
    val account by ra.account.collectAsStateWithLifecycle()
    val progress by ra.progress(game).collectAsStateWithLifecycle()
    val scope = rememberCoroutineScope()

    var user by remember { mutableStateOf(account.username) }
    var pass by remember { mutableStateOf("") }
    var statusMsg by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }

    Box(Modifier.fillMaxSize()) {
        LazyColumn(
            contentPadding = PaddingValues(start = 16.dp, end = 16.dp, bottom = 32.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            item {
                ScreenTitle(
                    stringResource(R.string.nav_achievements),
                    stringResource(R.string.achievements_sub, progress.raGameId),
                )
            }

            // Progress summary card
            item {
                SectionCard(stringResource(R.string.achievements_progress_title), Icons.Rounded.EmojiEvents, accent = Dbz.SaiyanGold) {
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
                        Column(Modifier.weight(1f)) {
                            Text(
                                "${progress.unlockedCount} / ${progress.total} (${progress.percent}%)",
                                style = MaterialTheme.typography.headlineSmall,
                                fontWeight = FontWeight.Black,
                                color = Dbz.SaiyanGold,
                            )
                            Text(
                                "${progress.earnedPoints} / ${progress.totalPoints} pontos · ${if (progress.syncedWithRa) "RetroAchievements sincronizado" else "Progresso local + pronto para RA"}",
                                style = MaterialTheme.typography.bodySmall,
                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                            )
                        }
                        FilledTonalButton(onClick = { ra.triggerTestNotification(game) }) {
                            Icon(Icons.Rounded.NotificationsActive, null, Modifier.size(16.dp))
                            Spacer(Modifier.size(6.dp))
                            Text(stringResource(R.string.achievements_test_toast))
                        }
                    }
                    LinearProgressIndicator(
                        progress = { if (progress.total == 0) 0f else progress.unlockedCount.toFloat() / progress.total },
                        modifier = Modifier.fillMaxWidth().height(8.dp).clip(RoundedCornerShape(4.dp)),
                        color = Dbz.SaiyanGold,
                    )
                }
            }

            // RetroAchievements account card
            item {
                SectionCard(stringResource(R.string.ra_account_title), Icons.Rounded.EmojiEvents, accent = Dbz.KiBlue) {
                    if (account.connected) {
                        Text(
                            stringResource(R.string.ra_connected_as, account.username, account.score),
                            style = MaterialTheme.typography.bodyMedium,
                            fontWeight = FontWeight.SemiBold,
                            color = Dbz.ShenronGreen,
                        )
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(
                                enabled = !busy,
                                onClick = {
                                    busy = true
                                    statusMsg = null
                                    scope.launch {
                                        val r = ra.syncGame(game)
                                        busy = false
                                        statusMsg = r.fold(
                                            onSuccess = { "Sincronizado: ${it.unlockedCount}/${it.total} conquistas." },
                                            onFailure = { it.message ?: "Erro ao sincronizar." },
                                        )
                                    }
                                },
                            ) {
                                Icon(Icons.Rounded.Refresh, null, Modifier.size(16.dp))
                                Spacer(Modifier.size(6.dp))
                                Text(stringResource(R.string.ra_sync))
                            }
                            OutlinedButton(onClick = { ra.logout(); statusMsg = null }) {
                                Text(stringResource(R.string.ra_logout))
                            }
                        }
                    } else {
                        Text(
                            stringResource(R.string.ra_login_hint),
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                        OutlinedTextField(
                            value = user,
                            onValueChange = { user = it },
                            label = { Text(stringResource(R.string.ra_username)) },
                            singleLine = true,
                            modifier = Modifier.fillMaxWidth(),
                        )
                        OutlinedTextField(
                            value = pass,
                            onValueChange = { pass = it },
                            label = { Text(stringResource(R.string.ra_password)) },
                            singleLine = true,
                            visualTransformation = PasswordVisualTransformation(),
                            modifier = Modifier.fillMaxWidth(),
                        )
                        Button(
                            enabled = !busy && user.isNotBlank() && pass.isNotBlank(),
                            onClick = {
                                busy = true
                                statusMsg = null
                                scope.launch {
                                    val r = ra.login(user, pass)
                                    busy = false
                                    pass = ""
                                    statusMsg = r.fold(
                                        onSuccess = { "Conectado como ${it.username}!" },
                                        onFailure = { it.message ?: "Falha ao entrar." },
                                    )
                                }
                            },
                            modifier = Modifier.fillMaxWidth(),
                        ) { Text(if (busy) "..." else stringResource(R.string.ra_login_btn)) }
                    }
                    statusMsg?.let { msg ->
                        Text(msg, style = MaterialTheme.typography.bodySmall, color = Dbz.KiBlue)
                    }
                }
            }

            // Achievement list
            items(progress.achievements, key = { it.id }) { a ->
                AchievementCard(a)
            }
        }
    }
}

@Composable
private fun AchievementCard(a: Achievement) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (a.unlocked) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(
            Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Box(
                Modifier
                    .size(42.dp)
                    .clip(CircleShape)
                    .background(if (a.unlocked) Dbz.SaiyanGold.copy(alpha = 0.2f) else MaterialTheme.colorScheme.surfaceVariant),
                contentAlignment = Alignment.Center,
            ) {
                Icon(
                    if (a.unlocked) Icons.Rounded.CheckCircle else Icons.Rounded.Lock,
                    null,
                    tint = if (a.unlocked) Dbz.SaiyanGold else MaterialTheme.colorScheme.onSurfaceVariant,
                    modifier = Modifier.size(22.dp),
                )
            }
            Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                Text(
                    a.title,
                    style = MaterialTheme.typography.titleSmall,
                    fontWeight = FontWeight.Bold,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
                Text(
                    a.description,
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
            }
            Text(
                "${a.points} pts",
                style = MaterialTheme.typography.labelMedium,
                fontWeight = FontWeight.Bold,
                color = if (a.unlocked) Dbz.SaiyanGold else MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
    }
}

/**
 * Animated corner unlock toast banner (shown in Launcher when testing/unlocking AND mirrored in GameActivity).
 */
@Composable
fun AchievementCornerOverlay(modifier: Modifier = Modifier) {
    val ctx = LocalContext.current
    val ra = remember(ctx) { RetroAchievements.get(ctx) }
    var active by remember { mutableStateOf<Achievement?>(null) }

    LaunchedEffect(ra) {
        ra.unlockEvents.collect { a ->
            active = a
            delay(3600)
            if (active?.id == a.id) active = null
        }
    }

    Box(modifier.fillMaxWidth().padding(top = 12.dp, end = 12.dp), contentAlignment = Alignment.TopEnd) {
        AnimatedVisibility(
            visible = active != null,
            enter = slideInHorizontally { it } + fadeIn(),
            exit = slideOutHorizontally { it } + fadeOut(),
        ) {
            active?.let { a ->
                Row(
                    Modifier
                        .clip(RoundedCornerShape(14.dp))
                        .background(Brush.horizontalGradient(listOf(Color(0xF015182B), Color(0xF02B1E08))))
                        .border(1.5.dp, Dbz.SaiyanGold, RoundedCornerShape(14.dp))
                        .padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    Icon(Icons.Rounded.EmojiEvents, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(28.dp))
                    Column {
                        Text(
                            "CONQUISTA DESBLOQUEADA · +${a.points} PTS",
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Black,
                            color = Dbz.SaiyanGold,
                        )
                        Text(a.title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold, color = Color.White)
                        Text(a.description, style = MaterialTheme.typography.bodySmall, color = Color(0xFFD0D4E0), maxLines = 1, overflow = TextOverflow.Ellipsis)
                    }
                }
            }
        }
    }
}
