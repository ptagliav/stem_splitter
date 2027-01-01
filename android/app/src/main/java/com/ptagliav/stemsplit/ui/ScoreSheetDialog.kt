package com.ptagliav.stemsplit.ui

import android.content.Intent
import android.media.MediaScannerConnection
import android.os.Environment
import androidx.core.content.FileProvider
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
import kotlinx.coroutines.launch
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
    val scope = rememberCoroutineScope()
    var analyzing by remember { mutableStateOf(true) }
    var statusText by remember { mutableStateOf("Trascrizione AI e calcolo spartito in corso...") }
    var exportBanner by remember { mutableStateOf("") }
    var lastExportedFile by remember { mutableStateOf<File?>(null) }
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
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(
                        text = "♫ ${stemName.uppercase()}",
                        color = accentColor, fontSize = 15.sp, fontWeight = FontWeight.Bold,
                        modifier = Modifier.weight(1f)
                    )
                    if (!analyzing && totalSixteenths > 0) {
                        Surface(
                            onClick = {
                                scope.launch(Dispatchers.IO) {
                                    val expDir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "StemSplitExports").apply { mkdirs() }
                                    val outFile = File(expDir, "${stemName.lowercase()}_${System.currentTimeMillis() % 10000}.pdf")
                                    val ok = com.ptagliav.stemsplit.ScorePdfExporter.exportToPdf(outFile, stemName, stemName, stemIndex, scoreData)
                                    withContext(Dispatchers.Main) {
                                        if (ok) { MediaScannerConnection.scanFile(context, arrayOf(outFile.absolutePath), null, null); lastExportedFile = outFile; exportBanner = "Salvato PDF: ${outFile.name}" } else { exportBanner = "Errore export PDF" }
                                    }
                                }
                            },
                            color = Color(0xFFDA3633), shape = RoundedCornerShape(8.dp)
                        ) { Text("PDF", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) }

                        Surface(
                            onClick = {
                                scope.launch(Dispatchers.IO) {
                                    val expDir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "StemSplitExports").apply { mkdirs() }
                                    val outFile = File(expDir, "${stemName.lowercase()}_${System.currentTimeMillis() % 10000}.musicxml")
                                    val ok = NativePlayer.exportScoreMxml(stemIndex, outFile.absolutePath, rhythmMode)
                                    withContext(Dispatchers.Main) {
                                        if (ok) { MediaScannerConnection.scanFile(context, arrayOf(outFile.absolutePath), null, null); lastExportedFile = outFile; exportBanner = "Salvato XML: ${outFile.name}" } else { exportBanner = "Errore export MusicXML" }
                                    }
                                }
                            },
                            color = Color(0xFF8957E5), shape = RoundedCornerShape(8.dp)
                        ) { Text("MusicXML", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) }
                    }
                    if (stemIndex == 4 || stemIndex == 5) {
                        Surface(
                            onClick = { rhythmMode = !rhythmMode },
                            color = if (rhythmMode) Color(0xFF1F6FEB) else PillDark,
                            shape = RoundedCornerShape(8.dp)
                        ) {
                            Text(
                                text = if (rhythmMode) "RHYTHM" else "LEAD",
                                color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 9.dp, vertical = 6.dp)
                            )
                        }
                    }
                    Surface(
                        onClick = { autoFollow = !autoFollow },
                        color = if (autoFollow) Color(0xFF1F6FEB) else PillDark,
                        shape = RoundedCornerShape(8.dp)
                    ) {
                        Text(
                            text = if (autoFollow) "AUTO" else "MAN",
                            color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                            modifier = Modifier.padding(horizontal = 9.dp, vertical = 6.dp)
                        )
                    }
                    Surface(
                        onClick = onTogglePlay,
                        color = if (isPlaying) Color(0xFFDA3633) else PlayGreen,
                        shape = RoundedCornerShape(8.dp)
                    ) {
                        Text(
                            text = if (isPlaying) "STOP" else "PLAY",
                            color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                        )
                    }
                    Surface(onClick = onDismiss, color = PillDark, shape = RoundedCornerShape(8.dp)) {
                        Text("CHIUDI", color = Color(0xFFC9D1D9), fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp))
                    }
                }

                if (exportBanner.isNotEmpty()) {
                    Spacer(Modifier.height(4.dp))
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text(exportBanner, color = PlayGreen, fontSize = 12.sp, fontWeight = FontWeight.SemiBold)
                        lastExportedFile?.let { file ->
                            Surface(
                                onClick = {
                                    try {
                                        val uri = FileProvider.getUriForFile(context, "${context.packageName}.fileprovider", file)
                                        val mime = if (file.extension == "pdf") "application/pdf" else "application/vnd.recordare.musicxml+xml"
                                        val intent = Intent(Intent.ACTION_VIEW).apply {
                                            setDataAndType(uri, mime)
                                            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                                        }
                                        context.startActivity(Intent.createChooser(intent, "Apri spartito con..."))
                                    } catch (_: Exception) { }
                                },
                                color = Color(0xFF1F6FEB), shape = RoundedCornerShape(6.dp)
                            ) {
                                Text("APRI / CONDIVIDI", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp))
                            }
                        }
                    }
                }

                Spacer(Modifier.height(6.dp))

                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Surface(
                        onClick = { autoFollow = false; pageOffsetBars = (pageOffsetBars - 4).coerceAtLeast(0) },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) { Text("< BATTUTE", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)) }
                    Text(
                        text = "Battute ${pageOffsetBars + 1} - ${(pageOffsetBars + 4).coerceAtMost(totalBars)} / $totalBars",
                        color = Color(0xFFC9D1D9), fontSize = 12.sp, fontWeight = FontWeight.SemiBold
                    )
                    Surface(
                        onClick = { autoFollow = false; if (pageOffsetBars + 4 < totalBars) pageOffsetBars += 4 },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) { Text("BATTUTE >", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)) }
                }

                Spacer(Modifier.height(6.dp))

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
                            val staffTop1 = h * 0.20f
                            val staffTop2 = h * 0.58f
                            val leftMargin = 54.dp.toPx()
                            val notesWidth = w - leftMargin
                            val lineColor = Color(0xFF6E7681)
                            val barColor = Color(0xFFA3B3BC)

                            for (r in 0 until 5) {
                                val y = staffTop1 + r * lineGap
                                drawLine(lineColor, Offset(0f, y), Offset(w, y), strokeWidth = 3.2f)
                            }

                            fun drawBassClef(topY: Float) {
                                val cx = 18.dp.toPx()
                                val cy = topY + lineGap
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

                            if (isBass) drawBassClef(staffTop1)
                            else if (isDrums) {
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

                            // Helper per disegnare i tagli addizionali (stanghettine orizzontali sopra/sotto il pentagramma)
                            fun drawLedgerLines(nx: Float, step: Int, midY: Float) {
                                if (step >= 6) {
                                    var st = 6
                                    while (st <= step) {
                                        val ly = midY - st * (lineGap * 0.5f)
                                        drawLine(lineColor, Offset(nx - 14f, ly), Offset(nx + 14f, ly), strokeWidth = 3f)
                                        st += 2
                                    }
                                } else if (step <= -6) {
                                    var st = -6
                                    while (st >= step) {
                                        val ly = midY - st * (lineGap * 0.5f)
                                        drawLine(lineColor, Offset(nx - 14f, ly), Offset(nx + 14f, ly), strokeWidth = 3f)
                                        st -= 2
                                    }
                                }
                            }

                            // Analizza raggruppamenti per beat (ogni 4 sedicesimi) per riunire note della stessa durata (1/8 o 1/16)
                            val beamedGroup = IntArray(visible16) { -1 } // groupId se raggruppata
                            val groupDur = IntArray(visible16) { 0 }
                            val groupUp = BooleanArray(visible16) { true }
                            val groupBeamY = FloatArray(visible16) { 0f }

                            if (!isDrums) {
                                for (beat in 0 until 16) {
val bStart = beat * 4
val notesInBeat = mutableListOf<Int>()
for (j in 0 until 4) {
val k = bStart + j
val idx = start16 + k
if (idx >= totalSixteenths) break
val base = idx * 8
if (scoreData[base + 0] == 1 && scoreData[base + 7] > 0) {
notesInBeat.add(k)
}
}
// Raggruppa sequenze contigue nella stessa pulsazione con uguale durata (1 o 2 sedicesimi)
var m = 0
while (m < notesInBeat.size) {
val k0 = notesInBeat[m]
val d0 = scoreData[(start16 + k0) * 8 + 1]
if (d0 == 1 || d0 == 2) {
var endM = m
while (endM + 1 < notesInBeat.size &&
scoreData[(start16 + notesInBeat[endM + 1]) * 8 + 1] == d0) {
endM++
}
if (endM > m) {
var avgStep = 0
var minNy = Float.MAX_VALUE
var maxNy = -Float.MAX_VALUE
for (q in m..endM) {
val stp = scoreData[(start16 + notesInBeat[q]) * 8 + 2]
avgStep += stp
val ny = midLine1 - stp * (lineGap * 0.5f)
if (ny < minNy) minNy = ny
if (ny > maxNy) maxNy = ny
}
val up = (avgStep / (endM - m + 1)) < 0
val beamY = if (up) (minNy - stemH) else (maxNy + stemH)
for (q in m..endM) {
val kq = notesInBeat[q]
beamedGroup[kq] = k0
groupDur[kq] = d0
groupUp[kq] = up
groupBeamY[kq] = beamY
}
// Disegna la travatura orizzontale che riunisce il gruppo
val xFirst = leftMargin + (notesInBeat[m] + 0.5f) * stepW + (if (up) 8f else -8f)
val xLast = leftMargin + (notesInBeat[endM] + 0.5f) * stepW + (if (up) 8f else -8f)
drawLine(accentColor, Offset(xFirst, beamY), Offset(xLast, beamY), strokeWidth = 5.5f)
if (d0 == 1) {
val secondY = if (up) beamY + 8.5f else beamY - 8.5f
drawLine(accentColor, Offset(xFirst, secondY), Offset(xLast, secondY), strokeWidth = 5.5f)
}
}
m = endM + 1
} else {
m++
}
}
}
}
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
drawLedgerLines(nx, step1, midLine1)
if (dur >= 8) {
drawCircle(accentColor, radius = 9f, center = Offset(nx, ny), style = Stroke(3f))
} else {
drawCircle(accentColor, radius = 9f, center = Offset(nx, ny))
}
if (dur == 3 || dur == 6 || dur == 12) {
drawCircle(accentColor, radius = 3.2f, center = Offset(nx + 14f, ny - 2f))
}
if (dur < 16) {
if (beamedGroup[k] >= 0) {
val up = groupUp[k]
val sx = if (up) nx + 8f else nx - 8f
drawLine(accentColor, Offset(sx, ny), Offset(sx, groupBeamY[k]), strokeWidth = 2.8f)
} else {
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
}
if (sharp1) drawContext.canvas.nativeCanvas.drawText("#", nx - 17f, ny + 5.5f, textPaint)
}
if (isPiano && tabStr == 1) {
val lhy = midLine2 - tabFret * (lineGap * 0.5f)
drawLedgerLines(nx, tabFret, midLine2)
drawCircle(Color(0xFF58A6FF), radius = 8.5f, center = Offset(nx, lhy))
if (dur < 16) {
if (tabFret < 0) drawLine(Color(0xFF58A6FF), Offset(nx + 7.5f, lhy), Offset(nx + 7.5f, lhy - stemH), strokeWidth = 2.8f)
else drawLine(Color(0xFF58A6FF), Offset(nx - 7.5f, lhy), Offset(nx - 7.5f, lhy + stemH), strokeWidth = 2.8f)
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
