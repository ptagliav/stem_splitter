package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.delay

@Composable
fun ChordGridDialog(isPlaying: Boolean, onTogglePlay: () -> Unit, onDismiss: () -> Unit) {
    val totalBeats = remember { NativePlayer.getTotalBeats() }
    val chords = remember(totalBeats) {
        if (totalBeats > 0) List(totalBeats) { i -> NativePlayer.getBeatChord(i).ifEmpty { "--" } }
        else emptyList()
    }
    var curBeat by remember { mutableIntStateOf(NativePlayer.getCurrentBeatIndex()) }
    var fullSongMode by remember { mutableStateOf(false) }
    val listState = rememberLazyListState()

    LaunchedEffect(isPlaying, totalBeats) {
        while (true) {
            val b = NativePlayer.getCurrentBeatIndex()
            if (b != curBeat) {
                curBeat = b
                if (fullSongMode && b >= 0) listState.animateScrollToItem(((b / 4) - 1).coerceAtLeast(0))
            }
            delay(60L)
        }
    }

    val gold = Color(0xFFF2C726)
    val curBar = if (curBeat >= 0) (curBeat / 4) else 0
    val totalBars = ((totalBeats + 3) / 4).coerceAtLeast(1)

    Dialog(onDismissRequest = onDismiss, properties = DialogProperties(usePlatformDefaultWidth = false)) {
        Surface(color = BgDark, shape = RoundedCornerShape(16.dp), border = BorderStroke(1.5.dp, gold), modifier = Modifier.fillMaxSize().padding(14.dp)) {
            Column(modifier = Modifier.fillMaxSize().padding(14.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                    Text("🎸 GRIGLIA ACCORDI", color = gold, fontSize = 16.sp, fontWeight = FontWeight.Bold, modifier = Modifier.weight(1f))
                    Surface(onClick = { fullSongMode = !fullSongMode }, color = if (fullSongMode) Color(0xFF1F6FEB) else PillDark, shape = RoundedCornerShape(8.dp)) {
                        Text(if (fullSongMode) "3 BATTUTE LIVE" else "TUTTO IL BRANO", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp))
                    }
                    Surface(onClick = onTogglePlay, color = if (isPlaying) StopRed else PlayGreen, shape = RoundedCornerShape(8.dp)) {
                        Text(if (isPlaying) "STOP" else "PLAY", color = Color.White, fontSize = 12.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp))
                    }
                    Surface(onClick = onDismiss, color = PillDark, shape = RoundedCornerShape(8.dp)) {
                        Text("CHIUDI", color = Color(0xFFC9D1D9), fontSize = 12.sp, modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp))
                    }
                }
                Spacer(Modifier.height(10.dp))
                if (chords.isEmpty()) {
                    Box(contentAlignment = Alignment.Center, modifier = Modifier.fillMaxSize()) {
                        Text("Nessun accordo rilevato (carica prima un brano con beats.txt)", color = Color(0xFF8B949E))
                    }
                } else if (!fullSongMode) {
                    val rowNames = listOf("PRECEDENTE", "CORRENTE", "SUCCESSIVA")
                    Column(verticalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterVertically), horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.fillMaxSize()) {
                        for (r in 0 until 3) {
                            val barIdx = curBar + (r - 1)
                            val isCurRow = (r == 1)
                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth(0.80f).height(72.dp)) {
                                Column(modifier = Modifier.width(96.dp)) {
                                    Text(rowNames[r], color = if (isCurRow) gold else Color(0xFF8B949E), fontSize = 11.sp, fontWeight = FontWeight.Bold)
                                    Text(if (barIdx in 0 until totalBars) "Battuta ${barIdx + 1}" else "--", color = if (isCurRow) Color.White else Color(0xFF6E7681), fontSize = 12.sp)
                                }
                                for (c in 0 until 4) {
                                    val bIdx = barIdx * 4 + c
                                    val valid = bIdx in chords.indices
                                    val isNow = valid && (bIdx == curBeat)
                                    val bg = when { isNow -> gold; isCurRow && valid -> Color(0xFF21262D); valid -> CardDark; else -> Color(0xFF12151B) }
                                    Box(contentAlignment = Alignment.Center, modifier = Modifier.weight(1f).fillMaxHeight().background(bg, RoundedCornerShape(10.dp)).border(if (isCurRow) 2.dp else 1.dp, if (isCurRow) gold else BorderInactive, RoundedCornerShape(10.dp))) {
                                        Text(if (valid) chords[bIdx] else "--", color = if (isNow) Color.Black else Color.White, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Bold, fontSize = if (isCurRow) 24.sp else 18.sp)
                                    }
                                }
                            }
                        }
                    }
                } else {
                    LazyColumn(state = listState, verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxSize()) {
                        items(totalBars) { barIdx ->
                            val isCurRow = (barIdx == curBar)
                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth().height(56.dp)) {
                                Text("Bar ${barIdx + 1}", color = if (isCurRow) gold else Color(0xFF8B949E), fontWeight = FontWeight.Bold, fontSize = 12.sp, modifier = Modifier.width(64.dp))
                                for (c in 0 until 4) {
                                    val bIdx = barIdx * 4 + c
                                    val valid = bIdx in chords.indices
                                    val isNow = valid && (bIdx == curBeat)
                                    Box(contentAlignment = Alignment.Center, modifier = Modifier.weight(1f).fillMaxHeight().background(if (isNow) gold else CardDark, RoundedCornerShape(8.dp)).border(1.dp, if (isCurRow) gold else BorderInactive, RoundedCornerShape(8.dp))) {
                                        Text(if (valid) chords[bIdx] else "--", color = if (isNow) Color.Black else Color.White, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Bold, fontSize = 16.sp)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
