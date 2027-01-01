package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.io.File
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.URL

@Composable
fun ScoreSheetDialog(
    stemIndex: Int,
    stemName: String,
    accentColor: Color,
    isPlaying: Boolean,
    onTogglePlay: () -> Unit,
    onDismiss: () -> Unit
) {
    val context = LocalContext.current
    var analyzing by remember { mutableStateOf(true) }
    var statusText by remember { mutableStateOf("Trascrizione AI e calcolo spartito in corso...") }
    var rhythmMode by remember { mutableStateOf(false) }
    var scoreData by remember { mutableStateOf(IntArray(0)) }
    var currentSixteenth by remember { mutableIntStateOf(0) }
    var pageOffsetBars by remember { mutableIntStateOf(0) }
    var autoFollow by remember { mutableStateOf(true) }

    LaunchedEffect(stemIndex, rhythmMode) {
        analyzing = true
        withContext(Dispatchers.IO) {
            val modelsDir = File(context.filesDir, "models").apply { mkdirs() }
            NativePlayer.setModelsDir(modelsDir.absolutePath)
            val bpFile = File(modelsDir, "basic_pitch.onnx")
            if (stemIndex in listOf(3, 4, 5) && (!bpFile.exists() || bpFile.length() < 50_000L)) {
                withContext(Dispatchers.Main) { statusText = "Download modello trascrizione (230 KB)..." }
                try {
                    val hfUrl = listOf("https:/", "huggingface.co", "ossia-music", "basic-pitch-onnx", "resolve", "main", "nmp.onnx").joinToString("/")
                    val conn = URL(hfUrl).openConnection() as HttpURLConnection
                    conn.connectTimeout = 10000; conn.readTimeout = 15000; conn.connect()
                    val tmp = File(modelsDir, "basic_pitch.onnx.tmp")
                    conn.inputStream.use { inp -> FileOutputStream(tmp).use { out -> inp.copyTo(out) } }
                    tmp.renameTo(bpFile)
                } catch (_: Exception) { }
            }

            withContext(Dispatchers.Main) { statusText = "Trascrizione AI e calcolo spartito in corso..." }
            if (NativePlayer.getScoreData(stemIndex, rhythmMode).isEmpty()) {
                NativePlayer.analyzeScore(stemIndex)
                delay(150L)
                while (NativePlayer.isScoreAnalyzing(stemIndex)) {
                    delay(150L)
                }
            }
            val data = NativePlayer.getScoreData(stemIndex, rhythmMode)
            withContext(Dispatchers.Main) {
                scoreData = data
                analyzing = false
            }
        }
    }

    LaunchedEffect(isPlaying, autoFollow) {
        while (true) {
            val cur16 = NativePlayer.getCurrentSixteenth()
            currentSixteenth = cur16
            if (autoFollow) {
                val curBar = cur16 / 16
                pageOffsetBars = (curBar / 4) * 4
            }
            delay(50L)
        }
    }

    val totalSixteenths = scoreData.size / 8
    val totalBars = ((totalSixteenths + 15) / 16).coerceAtLeast(1)
    val hasTab = (stemIndex == 1 || stemIndex == 4)
    val isPiano = (stemIndex == 5)
    val isDrums = (stemIndex == 0)
    val isBass = (stemIndex == 1)

    Dialog(
        onDismissRequest = onDismiss,
        properties = DialogProperties(usePlatformDefaultWidth = false)
    ) {
        Surface(
            color = BgDark,
            shape = RoundedCornerShape(16.dp),
            border = BorderStroke(1.5.dp, accentColor),
            modifier = Modifier.fillMaxSize().padding(12.dp)
        ) {
            Column(modifier = Modifier.fillMaxSize().padding(14.dp)) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(
                        text = "♫ SPARTITO: ${stemName.uppercase()}",
                        color = accentColor, fontSize = 16.sp, fontWeight = FontWeight.Bold,
                        modifier = Modifier.weight(1f)
                    )
                    if (stemIndex == 4 || stemIndex == 5) {
                        Surface(
                            onClick = { rhythmMode = !rhythmMode },
                            color = if (rhythmMode) Color(0xFF1F6FEB) else PillDark,
                            shape = RoundedCornerShape(8.dp)
                        ) {
                            Text(
                                text = if (rhythmMode) "RHYTHM" else "LEAD",
                                color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                            )
                        }
                    }
                    Surface(
                        onClick = { autoFollow = !autoFollow },
                        color = if (autoFollow) Color(0xFF1F6FEB) else PillDark,
                        shape = RoundedCornerShape(8.dp)
                    ) {
                        Text(
                            text = if (autoFollow) "AUTO-SCROLL" else "MANUALE",
                            color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                            modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                        )
                    }
                    Surface(
                        onClick = onTogglePlay,
                        color = if (isPlaying) Color(0xFFDA3633) else PlayGreen,
                        shape = RoundedCornerShape(8.dp)
                    ) {
                        Text(
                            text = if (isPlaying) "STOP" else "PLAY",
                            color = Color.White, fontSize = 12.sp, fontWeight = FontWeight.Bold,
                            modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp)
                        )
                    }
                    Surface(onClick = onDismiss, color = PillDark, shape = RoundedCornerShape(8.dp)) {
                        Text(
                            text = "CHIUDI", color = Color(0xFFC9D1D9), fontSize = 12.sp, fontWeight = FontWeight.Bold,
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                        )
                    }
                }

                Spacer(Modifier.height(8.dp))

                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Surface(
                        onClick = { autoFollow = false; pageOffsetBars = (pageOffsetBars - 4).coerceAtLeast(0) },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) {
                        Text("< BATTUTE", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp))
                    }
                    Text(
                        text = "Battute ${pageOffsetBars + 1} - ${(pageOffsetBars + 4).coerceAtMost(totalBars)} / $totalBars",
                        color = Color(0xFFC9D1D9), fontSize = 12.sp, fontWeight = FontWeight.SemiBold
                    )
                    Surface(
                        onClick = { autoFollow = false; if (pageOffsetBars + 4 < totalBars) pageOffsetBars += 4 },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) {
                        Text("BATTUTE >", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp))
                    }
                }

                Spacer(Modifier.height(8.dp))

                Surface(
                    color = CardDark,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, BorderInactive),
                    modifier = Modifier.fillMaxSize()
                ) {
                    if (analyzing) {
                        Box(contentAlignment = Alignment.Center, modifier = Modifier.fillMaxSize()) {
                            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                CircularProgressIndicator(color = accentColor)
                                Spacer(Modifier.height(12.dp))
                                Text(statusText, color = Color.White, fontSize = 14.sp)
                            }
                        }
                    } else if (totalSixteenths == 0) {
                        Box(contentAlignment = Alignment.Center, modifier = Modifier.fillMaxSize()) {
                            Text("Nessun dato disponibile (carica prima un brano con beats.txt)", color = Color(0xFF8B949E))
                        }
                    } else {
                        Canvas(modifier = Modifier.fillMaxSize().padding(16.dp)) {
                            val w = size.width
                            val h = size.height
                            val lineGap = 17.dp.toPx()
                            val staffTop1 = h * 0.18f
                            val staffTop2 = h * 0.56f
                            val leftMargin = 54.dp.toPx()
                            val notesWidth = w - leftMargin
                            val lineColor = Color(0xFF6E7681)
                            val barColor = Color(0xFFA3B3BC)

                            // 5 righi pentagramma superiore
                            for (r in 0 until 5) {
                                val y = staffTop1 + r * lineGap
                                drawLine(lineColor, Offset(0f, y), Offset(w, y), strokeWidth = 3.2f)
                            }

                            // Disegna Chiave di Fa (Basso) / Chiave di Violino / Percussioni a sinistra
                            fun drawBassClef(topY: Float) {
                                val cx = 18.dp.toPx()
                                val cy = topY + lineGap // 2° rigo dall'alto = Fa3
                                drawCircle(Color.White, radius = 6f, center = Offset(cx, cy))
                                val p = Path().apply {
                                    moveTo(cx, cy)
                                    cubicTo(cx + 22f, cy - 18f, cx + 26f, cy + 24f, cx - 4f, topY + 3.8f * lineGap)
                                }
                                drawPath(p, Color.White, style = Stroke(width = 4.5f, cap = StrokeCap.Round))
                                drawCircle(Color.White, radius = 3.5f, center = Offset(cx + 25f, topY + 0.5f * lineGap))
                                drawCircle(Color.White, radius = 3.5f, center = Offset(cx + 25f, topY + 1.5f * lineGap))
                            }

                            val clefPaint = android.graphics.Paint().apply {
                                color = android.graphics.Color.WHITE
                                textSize = 54.sp.toPx()
                                isAntiAlias = true
                            }
                            val tabLabelPaint = android.graphics.Paint().apply {
                                color = android.graphics.Color.parseColor("#A3B3BC")
                                textSize = 15.sp.toPx()
                                isFakeBoldText = true
                                isAntiAlias = true
                                textAlign = android.graphics.Paint.Align.CENTER
                            }

                            if (isBass) {
                                drawBassClef(staffTop1)
                            } else if (isDrums) {
                                drawRect(Color.White, topLeft = Offset(16.dp.toPx(), staffTop1 + lineGap), size = androidx.compose.ui.geometry.Size(5f, 2 * lineGap))
                                drawRect(Color.White, topLeft = Offset(26.dp.toPx(), staffTop1 + lineGap), size = androidx.compose.ui.geometry.Size(5f, 2 * lineGap))
                            } else {
                                drawContext.canvas.nativeCanvas.drawText("𝄞", 10.dp.toPx(), staffTop1 + 3.6f * lineGap, clefPaint)
                            }

                            if (isPiano) {
                                for (r in 0 until 5) {
                                    val y = staffTop2 + r * lineGap
                                    drawLine(lineColor, Offset(0f, y), Offset(w, y), strokeWidth = 3.2f)
                                }
                                drawBassClef(staffTop2)
                            } else if (hasTab) {
                                val numStrings = if (stemIndex == 1) 4 else 6
                                for (s in 0 until numStrings) {
                                    val y = staffTop2 + s * (lineGap * 1.15f)
                                    drawLine(lineColor, Offset(0f, y), Offset(w, y), strokeWidth = 3.2f)
                                }
val midTabY = staffTop2 + ((numStrings - 1) * lineGap * 1.15f) * 0.5f
drawContext.canvas.nativeCanvas.drawText("T", 22.dp.toPx(), midTabY - 12f, tabLabelPaint)
drawContext.canvas.nativeCanvas.drawText("A", 22.dp.toPx(), midTabY + 5f, tabLabelPaint)
drawContext.canvas.nativeCanvas.drawText("B", 22.dp.toPx(), midTabY + 22f, tabLabelPaint)
}
val start16 = pageOffsetBars * 16
val visible16 = 64
val stepW = notesWidth / visible16.toFloat()
val textPaint = android.graphics.Paint().apply {
color = android.graphics.Color.WHITE
textSize = 15.sp.toPx()
isFakeBoldText = true
isAntiAlias = true
textAlign = android.graphics.Paint.Align.CENTER
}
val chordPaint = android.graphics.Paint().apply {
color = android.graphics.Color.parseColor("#58A6FF")
textSize = 18.sp.toPx()
isFakeBoldText = true
isAntiAlias = true
}
for (b in 0..4) {
val bx = leftMargin + b * 16 * stepW
val bottomY = if (isPiano || hasTab) staffTop2 + 4 * lineGap else staffTop1 + 4 * lineGap
drawLine(barColor, Offset(bx, staffTop1), Offset(bx, bottomY), strokeWidth = 3.5f)
if (b < 4 && (stemIndex == 4 || stemIndex == 5)) {
val hbIdx = (pageOffsetBars + b) * 2
val c1 = NativePlayer.getScoreChord(stemIndex, hbIdx)
if (c1.isNotEmpty()) drawContext.canvas.nativeCanvas.drawText(c1, bx + 8f, staffTop1 - 18f, chordPaint)
val c2 = NativePlayer.getScoreChord(stemIndex, hbIdx + 1)
if (c2.isNotEmpty()) drawContext.canvas.nativeCanvas.drawText(c2, bx + 8 * stepW + 8f, staffTop1 - 18f, chordPaint)
}
}
if (currentSixteenth in start16 until (start16 + visible16)) {
val cx = leftMargin + (currentSixteenth - start16 + 0.5f) * stepW
val bottomY = if (isPiano || hasTab) staffTop2 + 4 * lineGap + 12f else staffTop1 + 4 * lineGap + 12f
drawLine(PlayGreen, Offset(cx, staffTop1 - 24f), Offset(cx, bottomY), strokeWidth = 3.5f)
}
val midLine1 = staffTop1 + 2 * lineGap
val midLine2 = staffTop2 + 2 * lineGap
val stemH = lineGap * 2.4f
for (k in 0 until visible16) {
val idx = start16 + k
if (idx >= totalSixteenths) break
val base = idx * 8
if (scoreData[base + 0] != 1) continue
val dur = scoreData[base + 1].coerceAtLeast(1)
val step1 = scoreData[base + 2]
val sharp1 = scoreData[base + 3] == 1
val tabStr = scoreData[base + 4]
val tabFret = scoreData[base + 5]
val midi = scoreData[base + 7]
val nx = leftMargin + (k + 0.5f) * stepW
if (isDrums) {
if (step1 == 1) {
val ky = staffTop1 + 3.5f * lineGap
drawCircle(accentColor, radius = 8.5f, center = Offset(nx, ky))
drawLine(accentColor, Offset(nx - 7.5f, ky), Offset(nx - 7.5f, ky + stemH * 0.8f), strokeWidth = 2.8f)
}
if (sharp1) {
val sy = staffTop1 + 1.5f * lineGap
drawCircle(Color.White, radius = 8.5f, center = Offset(nx, sy))
drawLine(Color.White, Offset(nx + 7.5f, sy), Offset(nx + 7.5f, sy - stemH * 0.9f), strokeWidth = 2.8f)
}
if (tabStr == 1) {
val hy = staffTop1 - 0.5f * lineGap
drawLine(Color(0xFFD29922), Offset(nx - 7f, hy - 7f), Offset(nx + 7f, hy + 7f), 3f)
drawLine(Color(0xFFD29922), Offset(nx - 7f, hy + 7f), Offset(nx + 7f, hy - 7f), 3f)
drawLine(Color(0xFFD29922), Offset(nx + 7f, hy), Offset(nx + 7f, hy - stemH * 0.7f), strokeWidth = 2.5f)
}
} else {
if (midi > 0) {
val ny = midLine1 - step1 * (lineGap * 0.5f)
if (dur >= 8) {
drawCircle(accentColor, radius = 9f, center = Offset(nx, ny), style = Stroke(3f))
} else {
drawCircle(accentColor, radius = 9f, center = Offset(nx, ny))
}
// Punto di valore (3, 6, 12 sedicesimi)
if (dur == 3 || dur == 6 || dur == 12) {
    drawCircle(accentColor, radius = 3.2f, center = Offset(nx + 14f, ny - 2f))
}
// Gambetta + Codette (1/8 = 1 codetta, 1/16 = 2 codette)
if (dur < 16) {
    val up = step1 < 0
    val sx = if (up) nx + 8f else nx - 8f
    val syEnd = if (up) ny - stemH else ny + stemH
    drawLine(accentColor, Offset(sx, ny), Offset(sx, syEnd), strokeWidth = 2.8f)
    val flags = when {
        dur == 1 -> 2
        dur in 2..3 -> 1
        else -> 0
    }
    for (fl in 0 until flags) {
        val fy = if (up) syEnd + fl * 9f else syEnd - fl * 9f
        val fyTip = if (up) fy + 11f else fy - 11f
        drawLine(accentColor, Offset(sx, fy), Offset(sx + 10f, fyTip), strokeWidth = 2.8f)
    }
}
if (sharp1) drawContext.canvas.nativeCanvas.drawText("#", nx - 17f, ny + 5.5f, textPaint)
}
if (isPiano && tabStr == 1) {
val lhy = midLine2 - tabFret * (lineGap * 0.5f)
drawCircle(Color(0xFF58A6FF), radius = 8.5f, center = Offset(nx, lhy))
if (dur < 16) {
if (tabFret < 0) {
drawLine(Color(0xFF58A6FF), Offset(nx + 7.5f, lhy), Offset(nx + 7.5f, lhy - stemH), strokeWidth = 2.8f)
} else {
drawLine(Color(0xFF58A6FF), Offset(nx - 7.5f, lhy), Offset(nx - 7.5f, lhy + stemH), strokeWidth = 2.8f)
}
}
} else if (hasTab && tabStr > 0) {
val sy = staffTop2 + (tabStr - 1) * (lineGap * 1.15f)
drawCircle(CardDark, radius = 10.5f, center = Offset(nx, sy))
drawContext.canvas.nativeCanvas.drawText(tabFret.toString(), nx, sy + 5.5f, textPaint)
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
