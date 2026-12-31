package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@Composable
fun StemCard(
    name: String,
    enabled: Boolean,
    solo: Boolean,
    volume: Float,
    accentColor: Color,
    hasScore: Boolean,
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
        Column(modifier = Modifier.padding(horizontal = 12.dp, vertical = 8.dp)) {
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
                    modifier = Modifier.size(28.dp)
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
                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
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
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                        )
                    }
                }
            }
            Spacer(modifier = Modifier.height(4.dp))
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.fillMaxWidth()
            ) {
                Text(
                    text = "Vol: ${(volume * 100).toInt()}%",
                    color = Color(0xFFC9D1D9),
                    fontSize = 12.sp,
                    modifier = Modifier.width(64.dp)
                )
                Slider(
                    value = volume,
                    onValueChange = onVolumeChange,
                    colors = SliderDefaults.colors(
                        thumbColor = sliderColor,
                        activeTrackColor = sliderColor,
                        inactiveTrackColor = PillDark
                    ),
                    modifier = Modifier
                    .weight(1f)
                    .height(28.dp)
                )
            }
        }
    }
}
