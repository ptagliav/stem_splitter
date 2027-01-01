package com.ptagliav.stemsplit.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.*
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
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONArray
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder

@Composable
fun EditMetaDialog(folderPath: String, onDismiss: () -> Unit, onSaved: () -> Unit) {
    val dir = remember(folderPath) { File(folderPath) }
    val metaFile = remember(folderPath) { File(dir, "meta.txt") }
    var title by remember { mutableStateOf(dir.name) }
    var artist by remember { mutableStateOf("") }
    var album by remember { mutableStateOf("") }
    var extra by remember { mutableStateOf("") }

    LaunchedEffect(folderPath) {
        if (metaFile.isFile) {
            val extraLines = mutableListOf<String>()
            for (ln in metaFile.readLines()) {
                when {
                    ln.startsWith("Title:", true) -> title = ln.substringAfter(":").trim()
                    ln.startsWith("Artist:", true) -> artist = ln.substringAfter(":").trim()
                    ln.startsWith("Album:", true) -> album = ln.substringAfter(":").trim()
                    ln.isNotBlank() -> extraLines.add(ln)
                }
            }
            if (artist.isEmpty() && title.contains(" - ")) {
                artist = title.substringBefore(" - ").trim()
                title = title.substringAfter(" - ").trim()
            }
            extra = extraLines.joinToString("\n")
        } else if (dir.name.contains(" - ")) {
            artist = dir.name.substringBefore(" - ").trim()
            title = dir.name.substringAfter(" - ").trim()
        }
    }

    AlertDialog(
        onDismissRequest = onDismiss, containerColor = CardDark,
        title = { Text("Dati Brano Splittato", color = Color.White, fontWeight = FontWeight.Bold) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                if (!dir.exists() || !dir.isDirectory) {
                    Text("Carica prima un brano splittato.", color = Color(0xFFF85149), fontSize = 13.sp)
                } else {
                    OutlinedTextField(value = title, onValueChange = { title = it }, label = { Text("Titolo") }, singleLine = true, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.fillMaxWidth())
                    OutlinedTextField(value = artist, onValueChange = { artist = it }, label = { Text("Artista / Band") }, singleLine = true, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.fillMaxWidth())
                    OutlinedTextField(value = album, onValueChange = { album = it }, label = { Text("Album") }, singleLine = true, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.fillMaxWidth())
                    OutlinedTextField(value = extra, onValueChange = { extra = it }, label = { Text("Note / Strumenti") }, maxLines = 3, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.fillMaxWidth())
                }
            }
        },
        confirmButton = {
            Button(enabled = dir.exists() && dir.isDirectory, colors = ButtonDefaults.buttonColors(containerColor = PlayGreen), onClick = {
                metaFile.writeText(buildString {
                    if (title.isNotBlank()) appendLine("Title: ${title.trim()}")
                    if (artist.isNotBlank()) appendLine("Artist: ${artist.trim()}")
                    if (album.isNotBlank()) appendLine("Album: ${album.trim()}")
                    if (extra.isNotBlank()) appendLine(extra.trim())
                })
                onSaved()
            }) { Text("SALVA DATI", fontWeight = FontWeight.Bold) }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("ANNULLA", color = Color(0xFF8B949E)) } }
    )
}

@Composable
fun EditLyricsDialog(folderPath: String, onDismiss: () -> Unit, onSaved: () -> Unit) {
    val scope = rememberCoroutineScope()
    val dir = remember(folderPath) { File(folderPath) }
    val lrcFile = remember(folderPath) { File(dir, "lyrics.lrc") }
    var query by remember { mutableStateOf(dir.name.replace("_", " ")) }
    var lrcText by remember { mutableStateOf("") }
    var searching by remember { mutableStateOf(false) }
    var statusMsg by remember { mutableStateOf("") }

    LaunchedEffect(folderPath) {
        if (dir.exists()) {
            val existingLrc = dir.listFiles()?.firstOrNull { it.extension.equals("lrc", true) }
            if (existingLrc != null && existingLrc.isFile) {
                lrcText = existingLrc.readText(); statusMsg = "Caricato file: ${existingLrc.name}"
            } else {
                val loaded = NativePlayer.loadLyricsText()
                if (loaded.isNotEmpty()) lrcText = loaded
            }
            val metaFile = File(dir, "meta.txt")
            if (metaFile.isFile) {
                var t = ""; var a = ""
                for (ln in metaFile.readLines()) {
                    if (ln.startsWith("Title:", true)) t = ln.substringAfter(":").trim()
                    if (ln.startsWith("Artist:", true)) a = ln.substringAfter(":").trim()
                }
                if (t.isNotEmpty() || a.isNotEmpty()) query = "$a $t".trim()
            }
        }
    }

    Dialog(onDismissRequest = onDismiss, properties = DialogProperties(usePlatformDefaultWidth = false)) {
        Surface(color = BgDark, shape = RoundedCornerShape(16.dp), border = BorderStroke(1.5.dp, Color(0xFF58A6FF)), modifier = Modifier.fillMaxSize().padding(14.dp)) {
            Column(modifier = Modifier.fillMaxSize().padding(14.dp)) {
                val saveLrcAction = {
                    if (folderPath.isBlank()) {
                        statusMsg = "Carica prima un brano con APRI!"
                    } else {
                        try {
                            dir.mkdirs()
                            lrcFile.writeText(lrcText)
                            NativePlayer.loadLyricsText()
                            onSaved()
                        } catch (e: Exception) {
                            statusMsg = "Permesso scrittura negato: abilita Accesso a tutti i file nelle Impostazioni Android (${e.message})"
                        }
                    }
                }
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                    Text("Cerca & Modifica Testo (.LRC)", color = Color.White, fontSize = 15.sp, fontWeight = FontWeight.Bold, modifier = Modifier.weight(1f))
                    Surface(onClick = { saveLrcAction() }, color = PlayGreen, shape = RoundedCornerShape(8.dp)) {
                        Text("SALVA", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp))
                    }
                    Surface(onClick = onDismiss, color = PillDark, shape = RoundedCornerShape(8.dp)) {
                        Text("CHIUDI", color = Color(0xFFC9D1D9), fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp))
                    }
                }
                Spacer(Modifier.height(8.dp))
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                    OutlinedTextField(value = query, onValueChange = { query = it }, label = { Text("Artista - Titolo brano") }, singleLine = true, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.weight(1f))
                    Button(enabled = !searching && query.isNotBlank(), colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF1F6FEB)), onClick = {
                        searching = true; statusMsg = "Ricerca testo sincronizzato su LRCLIB..."
                        scope.launch(Dispatchers.IO) {
                            try {
                                val enc = URLEncoder.encode(query.trim(), "UTF-8")
                                val urlStr = listOf("https:/", "lrclib.net", "api", "search?q=$enc").joinToString("/")
                                val conn = URL(urlStr).openConnection() as HttpURLConnection
                                conn.setRequestProperty("User-Agent", "StemSplit-Android/1.9.0")
                                conn.connectTimeout = 10000; conn.readTimeout = 10000
                                val arr = JSONArray(conn.inputStream.bufferedReader().readText())
                                var synced = ""; var plain = ""
                                for (i in 0 until arr.length()) {
                                    val obj = arr.getJSONObject(i)
                                    if (synced.isEmpty()) synced = obj.optString("syncedLyrics", "")
                                    if (plain.isEmpty()) plain = obj.optString("plainLyrics", "")
                                }
                                withContext(Dispatchers.Main) {
                                    searching = false
                                    when {
                                        synced.isNotEmpty() -> { lrcText = synced; statusMsg = "Trovato testo sincronizzato LRC!" }
                                        plain.isNotEmpty() -> { lrcText = plain; statusMsg = "Trovato testo semplice." }
                                        else -> statusMsg = "Nessun testo trovato per '$query'."
                                    }
                                }
                            } catch (e: Exception) {
                                withContext(Dispatchers.Main) { searching = false; statusMsg = "Errore rete: ${e.message}" }
                            }
                        }
                    }) { Text(if (searching) "..." else "CERCA ONLINE", fontWeight = FontWeight.Bold, fontSize = 12.sp) }
                }
                if (statusMsg.isNotEmpty()) { Spacer(Modifier.height(4.dp)); Text(statusMsg, color = Color(0xFF58A6FF), fontSize = 12.sp) }
                Spacer(Modifier.height(8.dp))
                OutlinedTextField(value = lrcText, onValueChange = { lrcText = it }, label = { Text("Contenuto testo / timestamp [mm:ss.xx]") }, colors = OutlinedTextFieldDefaults.colors(focusedTextColor = Color.White, unfocusedTextColor = Color.White), modifier = Modifier.weight(1f).fillMaxWidth())
                Spacer(Modifier.height(10.dp))
                Row(horizontalArrangement = Arrangement.End, modifier = Modifier.fillMaxWidth()) {
                    Button(colors = ButtonDefaults.buttonColors(containerColor = PlayGreen), onClick = { saveLrcAction() }) {
                        Text("SALVA TESTO NEL BRANO", fontWeight = FontWeight.Bold)
                    }
                }
            }
        }
    }
}
