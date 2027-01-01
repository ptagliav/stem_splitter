package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun StemCard(
    name: String,
    enabled: Boolean,
    solo: Boolean,
    volume: Float,
    peakLevel: Float = 0f,
    accentColor: Color,
    hasScore: Boolean,
    waveBins: FloatArray = FloatArray(0),
    progress: Double = 0.0,
    onSeek: (Double) -> Unit = {},
    onToggleEnabled: (Boolean) -> Unit,
    onToggleSolo: () -> Unit,
    onOpenScore: () -> Unit,
    onVolumeChange: (Float) -> Unit
) {
    val borderColor = if (enabled) accentColor.copy(alpha = 0.75f) else BorderInactive
    val sliderColor = if (enabled) accentColor else Color(0xFF6E7681)

    Surface(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 12.dp, vertical = 4.dp),
        shape = RoundedCornerShape(12.dp),
        color = CardDark,
        border = BorderStroke(1.5.dp, borderColor)
    ) {
        Column(modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp)) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.fillMaxWidth()
            ) {
                Checkbox(
                    checked = enabled,
                    onCheckedChange = onToggleEnabled,
                    colors = CheckboxDefaults.colors(
                        checkedColor = accentColor,
                        uncheckedColor = Color(0xFF6E7681),
                        checkmarkColor = Color.White
                    ),
                    modifier = Modifier.size(26.dp)
                )
                Spacer(modifier = Modifier.width(8.dp))
                Text(
                    text = name,
                    color = if (enabled) Color.White else Color(0xFF8B949E),
                    fontSize = 15.sp,
                    fontWeight = FontWeight.SemiBold,
                    modifier = Modifier.weight(1f)
                )
                Surface(
                    onClick = onToggleSolo,
                    shape = RoundedCornerShape(16.dp),
                    color = if (solo) accentColor else PillDark
                ) {
                    Text(
                        text = "SOLO",
                        color = if (solo) Color.Black else Color.White,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 5.dp)
                    )
                }
                if (hasScore) {
                    Spacer(modifier = Modifier.width(8.dp))
                    Surface(
                        onClick = onOpenScore,
                        shape = RoundedCornerShape(16.dp),
                        color = PillDark
                    ) {
                        Text(
                            text = "♫ Spartito",
                            color = Color.White,
                            fontSize = 12.sp,
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 5.dp)
                        )
                    }
                }
            }

            if (waveBins.isNotEmpty()) {
                Spacer(modifier = Modifier.height(5.dp))
                Canvas(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(32.dp)
                        .pointerInput(Unit) {
                            detectTapGestures { offset ->
                                onSeek((offset.x / size.width).coerceIn(0f, 1f).toDouble())
                            }
                        }
                ) {
                    val midY = size.height / 2f
                    drawLine(BorderInactive, Offset(0f, midY), Offset(size.width, midY), strokeWidth = 1f)
                    val stride = (waveBins.size / 240).coerceAtLeast(1)
                    val bars = waveBins.size / stride
                    val stepX = size.width / bars.toFloat()
                    for (b in 0 until bars) {
                        var peak = 0f
                        for (k in 0 until stride) {
                            val v = waveBins[b * stride + k]
                            if (v > peak) peak = v
                        }
                        val amp = (peak * midY * 0.92f).coerceAtLeast(1.5f)
                        val played = (b.toDouble() / bars) <= progress
                        val barColor = when {
                            !enabled -> Color(0xFF30363D)
                            played -> accentColor
                            else -> accentColor.copy(alpha = 0.35f)
                        }
                        val x = b * stepX
                        drawLine(barColor, Offset(x, midY - amp), Offset(x, midY + amp), strokeWidth = (stepX * 0.78f).coerceAtLeast(1.5f))
                    }
                    val cx = (progress * size.width).toFloat()
                    drawLine(Color.White, Offset(cx, 0f), Offset(cx, size.height), strokeWidth = 2f)
                }
            }

            Spacer(modifier = Modifier.height(5.dp))
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.fillMaxWidth()
            ) {
                Text(
                    text = "Vol: ${(volume * 100).toInt()}%",
                    color = Color(0xFFC9D1D9),
                    fontSize = 11.sp,
                    modifier = Modifier.width(56.dp)
                )
                // Slider volume accorciato e più sottile
                Slider(
                    value = volume,
                    onValueChange = onVolumeChange,
                    colors = SliderDefaults.colors(
                        thumbColor = sliderColor,
                        activeTrackColor = sliderColor,
                        inactiveTrackColor = PillDark
                    ),
                    track = { sliderState ->
                        SliderDefaults.Track(
                            sliderState = sliderState,
                            modifier = Modifier.height(4.dp),
                            colors = SliderDefaults.colors(
                                activeTrackColor = sliderColor,
                                inactiveTrackColor = PillDark
                            )
                        )
                    },
                    modifier = Modifier
                        .weight(0.62f)
                        .height(20.dp)
                )
                Spacer(modifier = Modifier.width(12.dp))
                // Barra VU-Meter a 12 LED nello spazio ricavato a destra
                val numLeds = 12
                val scaledPeak = if (enabled && peakLevel > 0.001f) kotlin.math.sqrt(peakLevel.coerceIn(0f, 1f)) else 0f
                val activeLeds = (scaledPeak * numLeds * 1.15f).toInt().coerceIn(0, numLeds)
                Row(
                    horizontalArrangement = Arrangement.spacedBy(3.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    modifier = Modifier.weight(0.38f)
                ) {
                    for (led in 0 until numLeds) {
                        val lit = led < activeLeds
                        val ledColor = when {
                            !lit -> Color(0xFF21262D)
                            led >= 10 -> Color(0xFFF85149) // Rosso clip
                            led >= 7 -> Color(0xFFD29922)  // Giallo
                            else -> PlayGreen              // Verde
                        }
                        Box(
                            modifier = Modifier
                                .weight(1f)
                                .height(8.dp)
                                .clip(RoundedCornerShape(2.dp))
                                .background(ledColor)
                        )
                    }
                }
            }
        }
    }
}
