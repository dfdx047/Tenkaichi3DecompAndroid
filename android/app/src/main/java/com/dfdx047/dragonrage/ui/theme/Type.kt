// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.theme

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Shapes
import androidx.compose.material3.Typography
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private val base = Typography()

// Heavy, slanted display type: the energy of the series' logos without shipping a licensed font.
val DragonTypography = Typography(
    displaySmall = base.displaySmall.copy(fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, letterSpacing = 1.5.sp),
    headlineLarge = base.headlineLarge.copy(fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, letterSpacing = 1.sp),
    headlineMedium = base.headlineMedium.copy(fontWeight = FontWeight.ExtraBold, fontStyle = FontStyle.Italic),
    headlineSmall = base.headlineSmall.copy(fontWeight = FontWeight.ExtraBold),
    titleLarge = base.titleLarge.copy(fontWeight = FontWeight.Bold),
    titleMedium = base.titleMedium.copy(fontWeight = FontWeight.Bold),
    labelLarge = base.labelLarge.copy(fontWeight = FontWeight.Bold, letterSpacing = 0.6.sp),
)

val TitleStyle = TextStyle(fontSize = 40.sp, fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, letterSpacing = 2.sp)

val DragonShapes = Shapes(
    extraSmall = RoundedCornerShape(8.dp),
    small = RoundedCornerShape(12.dp),
    medium = RoundedCornerShape(18.dp),
    large = RoundedCornerShape(26.dp),
    extraLarge = RoundedCornerShape(32.dp),
)

// Each game has its own cut of cards and buttons (GameStyle):
// Budokai Tenkaichi 3: the slanted bars of its menus, two corners cut deep and two barely.
val Bt3Shapes = Shapes(
    extraSmall = androidx.compose.foundation.shape.CutCornerShape(topStart = 2.dp, topEnd = 8.dp, bottomEnd = 2.dp, bottomStart = 8.dp),
    small = androidx.compose.foundation.shape.CutCornerShape(topStart = 3.dp, topEnd = 12.dp, bottomEnd = 3.dp, bottomStart = 12.dp),
    medium = androidx.compose.foundation.shape.CutCornerShape(topStart = 4.dp, topEnd = 18.dp, bottomEnd = 4.dp, bottomStart = 18.dp),
    large = androidx.compose.foundation.shape.CutCornerShape(topStart = 6.dp, topEnd = 26.dp, bottomEnd = 6.dp, bottomStart = 26.dp),
    extraLarge = androidx.compose.foundation.shape.CutCornerShape(topStart = 8.dp, topEnd = 32.dp, bottomEnd = 8.dp, bottomStart = 32.dp),
)

// Budokai Tenkaichi 4: the even cut corners of a scouter's glass, every corner the same.
val Bt4Shapes = Shapes(
    extraSmall = androidx.compose.foundation.shape.CutCornerShape(5.dp),
    small = androidx.compose.foundation.shape.CutCornerShape(8.dp),
    medium = androidx.compose.foundation.shape.CutCornerShape(12.dp),
    large = androidx.compose.foundation.shape.CutCornerShape(16.dp),
    extraLarge = androidx.compose.foundation.shape.CutCornerShape(22.dp),
)

// Budokai Tenkaichi 2: round, soft capsules (Capsule Corp's).
val Bt2Shapes = Shapes(
    extraSmall = RoundedCornerShape(10.dp),
    small = RoundedCornerShape(16.dp),
    medium = RoundedCornerShape(24.dp),
    large = RoundedCornerShape(30.dp),
    extraLarge = RoundedCornerShape(40.dp),
)

// DBSBT: Versão Brasileira (MaxBound Studios): dynamic diagonal cuts blending Super energy with Brazilian identity.
val BtbrShapes = Shapes(
    extraSmall = androidx.compose.foundation.shape.CutCornerShape(topStart = 6.dp, topEnd = 2.dp, bottomEnd = 6.dp, bottomStart = 2.dp),
    small = androidx.compose.foundation.shape.CutCornerShape(topStart = 10.dp, topEnd = 4.dp, bottomEnd = 10.dp, bottomStart = 4.dp),
    medium = androidx.compose.foundation.shape.CutCornerShape(topStart = 16.dp, topEnd = 6.dp, bottomEnd = 16.dp, bottomStart = 6.dp),
    large = androidx.compose.foundation.shape.CutCornerShape(topStart = 22.dp, topEnd = 8.dp, bottomEnd = 22.dp, bottomStart = 8.dp),
    extraLarge = androidx.compose.foundation.shape.CutCornerShape(topStart = 28.dp, topEnd = 10.dp, bottomEnd = 28.dp, bottomStart = 10.dp),
)
