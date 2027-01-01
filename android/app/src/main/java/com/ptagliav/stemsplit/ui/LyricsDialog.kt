package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.delay
import java.io.File

private fun parseLrcContent(raw: String, offsetSec: Double): List<Pair<Double, String>> {
    val regex = Regex("""\[(\d{1,2}):(\d{2})(?:[.:](\d{1,3}))?]""")
    val out = mutableListOf<Pair<Double, String>>()
    for (line in raw.lines()) {
        val matches = regex.findAll(line).toList()
        if (matches.isEmpty()) continue
        val text = line.replace(regex, "").trim()
        if (text.isEmpty()) continue
        for (m in matches) {
            val min = m.groupValues[1].toDoubleOrNull() ?: 0.0
            val sec = m.groupValues[2].toDoubleOrNull() ?: 0.0
            val fracStr = m.groupValues[3]
            val frac = when (fracStr.length) {
                1 -> (fracStr.toDoubleOrNull() ?: 0.0) / 10.0
                2 -> (fracStr.toDoubleOrNull() ?: 0.0) / 100.0
                3 -> (fracStr.toDoubleOrNull() ?: 0.0) / 1000.0
                else -> 0.0
            }
            val t = (min * 60.0 + sec + frac + offsetSec).coerceAtLeast(0.0)
            out.add(t to text)
        }
    }
    return out.sortedBy { it.first }
}

@Composable
fun LyricsDialog(
    isPlaying: Boolean,
    onTogglePlay: () -> Unit,
    onDismiss: () -> Unit
) {
    var lines by remember { mutableStateOf(listOf<Pair<Double, String>>()) }
    var plainText by remember { mutableStateOf("") }
    var activeIdx by remember { mutableIntStateOf(-1) }
    var offsetSec by remember { mutableDoubleStateOf(0.0) }
    val listState = rememberLazyListState()

    fun reloadLyrics() {
        var raw = NativePlayer.loadLyricsText()
        val folder = NativePlayer.getActiveFolder()
        if (folder.isNotEmpty()) {
            val f = File(folder, "lyrics.lrc")
            if (f.isFile) {
                try { raw = f.readText() } catch (_: Exception) { }
            }
        }
        plainText = raw
        val parsed = parseLrcContent(raw, offsetSec)
        if (parsed.isNotEmpty()) {
            lines = parsed
        } else {
            val cParsed = mutableListOf<Pair<Double, String>>()
            for (i in 0 until 512) {
                val sec = NativePlayer.getLyricLineSec(i)
                val txt = NativePlayer.getLyricLineText(i)
                if (sec < 0.0 && txt.isEmpty()) break
                if (txt.isNotEmpty()) cParsed.add((sec + offsetSec) to txt)
            }
            lines = cParsed
        }
    }

    LaunchedEffect(Unit) { reloadLyrics() }

    LaunchedEffect(isPlaying, lines, offsetSec) {
        while (true) {
            if (lines.isNotEmpty()) {
                val curSec = NativePlayer.getProgress() * NativePlayer.getDuration()
                var found = -1
                for (i in lines.indices) {
                    if (lines[i].first <= curSec + 0.15) found = i else break
                }
                if (found != activeIdx) {
                    activeIdx = found
                    if (found >= 0) {
                        listState.animateScrollToItem((found - 2).coerceAtLeast(0))
                    }
                }
            }
            delay(100L)
        }
    }

    Dialog(
        onDismissRequest = onDismiss,
        properties = DialogProperties(usePlatformDefaultWidth = false)
    ) {
        Surface(
            color = BgDark,
            shape = RoundedCornerShape(16.dp),
            border = BorderStroke(1.5.dp, Color(0xFF58A6FF)),
            modifier = Modifier.fillMaxSize().padding(14.dp)
        ) {
            Column(modifier = Modifier.fillMaxSize().padding(16.dp)) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(
                        text = "🎤 TESTO & KARAOKE",
                        color = Color(0xFF58A6FF), fontSize = 16.sp, fontWeight = FontWeight.Bold,
                        modifier = Modifier.weight(1f)
                    )
                    Surface(
                        onClick = { offsetSec -= 0.5; NativePlayer.nudgeLyricsOffset(-0.5); reloadLyrics() },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) { Text("-0.5s", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) }
                    Surface(
                        onClick = { offsetSec += 0.5; NativePlayer.nudgeLyricsOffset(0.5); reloadLyrics() },
                        color = PillDark, shape = RoundedCornerShape(8.dp)
                    ) { Text("+0.5s", color = Color.White, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) }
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
                        Text("CHIUDI", color = Color(0xFFC9D1D9), fontSize = 12.sp, modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp))
                    }
                }

                Spacer(Modifier.height(12.dp))

                Surface(
                    color = CardDark,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, BorderInactive),
                    modifier = Modifier.fillMaxSize()
                ) {
                    if (lines.isNotEmpty()) {
                        LazyColumn(
                            state = listState,
                            contentPadding = PaddingValues(18.dp),
                            verticalArrangement = Arrangement.spacedBy(8.dp)
                        ) {
                            itemsIndexed(lines) { idx, (_, text) ->
                                val isCur = idx == activeIdx
                                Box(
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .background(
                                            if (isCur) Color(0xFFFFD60A).copy(alpha = 0.14f) else Color.Transparent,
                                            RoundedCornerShape(8.dp)
                                        )
                                        .padding(horizontal = 10.dp, vertical = 6.dp)
                                ) {
                                    Text(
                                        text = text,
                                        color = if (isCur) Color(0xFFFFD60A) else Color(0xFF8B949E),
                                        fontSize = if (isCur) 21.sp else 16.sp,
                                        fontWeight = if (isCur) FontWeight.Bold else FontWeight.Normal
                                    )
                                }
                            }
                        }
                    } else if (plainText.isNotEmpty()) {
                        Text(plainText, color = Color.White, fontSize = 16.sp, modifier = Modifier.padding(18.dp))
                    } else {
                        Box(contentAlignment = Alignment.Center, modifier = Modifier.fillMaxSize()) {
                            Text("Nessun file .lrc o .txt trovato nella cartella del brano", color = Color(0xFF8B949E))
                        }
                    }
                }
            }
        }
    }
}
