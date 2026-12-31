package com.ptagliav.stemsplit.ui

import androidx.compose.material3.darkColorScheme
import androidx.compose.ui.graphics.Color

val BgDark = Color(0xFF0D1117)
val CardDark = Color(0xFF161B22)
val PillDark = Color(0xFF21262D)
val BorderInactive = Color(0xFF30363D)
val PlayGreen = Color(0xFF2EA043)
val StopRed = Color(0xFFDA3633)

val StemPalette = mapOf(
    "Drums" to Color(0xFFF85149),
    "Bass" to Color(0xFFA371F7),
    "Vocals" to Color(0xFF58A6FF),
    "Guitar" to Color(0xFFD29922),
    "Piano" to Color(0xFF3FB950),
    "Other" to Color(0xFFDB61A2)
)

val PolyMetronomeColorScheme = darkColorScheme(
    primary = PlayGreen,
    background = BgDark,
    surface = CardDark,
    surfaceVariant = PillDark,
    onBackground = Color.White,
    onSurface = Color.White
)
