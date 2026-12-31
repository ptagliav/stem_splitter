package com.ptagliav.stemsplit.ui

import android.app.ActivityManager
import android.content.Context
import android.net.Uri
import android.os.Environment
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ptagliav.stemsplit.AudioDecoder
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.File
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.URL
import java.util.zip.ZipInputStream

data class OnnxModelInfo(
    val id: String,
    val label: String,
    val filename: String,
    val pathOnHf: String,
    val sizeLabel: String
)

private fun getDeviceTotalRamGb(context: Context): Double {
    val am = context.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
    val mi = ActivityManager.MemoryInfo()
    am.getMemoryInfo(mi)
    return mi.totalMem / (1024.0 * 1024.0 * 1024.0)
}

@Composable
fun AiSplitDialog(
    onDismiss: () -> Unit,
    onSplitCompleted: (String) -> Unit
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val prefs = remember { context.getSharedPreferences("stemsplit_prefs", Context.MODE_PRIVATE) }
    val modelsDir = remember { File(context.filesDir, "models").apply { mkdirs() } }
    val hfBase = listOf("https:/", "huggingface.co").joinToString("/")

    val totalRamGb = remember { getDeviceTotalRamGb(context) }
    val hasEnoughLocalRam = totalRamGb >= 5.5

    var useRemoteServer by remember { mutableStateOf(!hasEnoughLocalRam) }
    var serverHost by remember { mutableStateOf(prefs.getString("server_host", "192.168.1.100:8765") ?: "192.168.1.100:8765") }
    var remoteStemsCount by remember { mutableIntStateOf(4) }

    val models = remember {
        listOf(
            OnnxModelInfo("4s", "HTDemucs 4 Stems (Veloce)", "htdemucs_fp16weights.onnx",
                "StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx", "~166 MB"),
            OnnxModelInfo("6s", "HTDemucs 6 Stems (+Chitarra/Piano)", "htdemucs_6s_fp16weights.onnx",
                "StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s_fp16weights.onnx", "~215 MB")
        )
    }

    var selectedModelIdx by remember { mutableIntStateOf(0) }
    var isBusy by remember { mutableStateOf(false) }
    var statusMsg by remember {
        mutableStateOf(
            if (hasEnoughLocalRam) "RAM rilevata: ${String.format("%.1f", totalRamGb)} GB (Stand-Alone OK)"
            else "RAM rilevata: ${String.format("%.1f", totalRamGb)} GB -> Consigliato Server Pi/PC"
        )
    }
    var progressPct by remember { mutableFloatStateOf(0f) }
    var refreshTick by remember { mutableIntStateOf(0) }

    val currentModel = models[selectedModelIdx]
    val modelFile = remember(selectedModelIdx, refreshTick) { File(modelsDir, currentModel.filename) }
    val isModelInstalled = modelFile.exists() && modelFile.length() > 10_000_000L

    val audioPicker = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        if (!useRemoteServer && !isModelInstalled) return@rememberLauncherForActivityResult

        isBusy = true
        progressPct = 0f
        prefs.edit().putString("server_host", serverHost.trim()).apply()

        scope.launch(Dispatchers.IO) {
            try {
                val songName = (uri.lastPathSegment ?: "brano")
                    .substringAfterLast("/").substringBeforeLast(".")
                    .replace(Regex("[^a-zA-Z0-9_-]"), "_")
                    .ifEmpty { "song_${System.currentTimeMillis()}" }

                val musicDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC)
                val outDir = File(File(musicDir, "StemSplit"), songName).apply { mkdirs() }

                if (useRemoteServer) {
                    val baseUrl = "http://${serverHost.trim()}"
                    withContext(Dispatchers.Main) { statusMsg = "Invio audio al server ${serverHost.trim()}..." }

                    val conn = URL("$baseUrl/split?stems=$remoteStemsCount").openConnection() as HttpURLConnection
                    conn.requestMethod = "POST"
                    conn.doOutput = true
                    conn.connectTimeout = 10000
                    conn.setChunkedStreamingMode(65536)

                    context.contentResolver.openInputStream(uri)?.use { input ->
                        conn.outputStream.use { output -> input.copyTo(output, 65536) }
                    }
                    if (conn.responseCode != 200) throw RuntimeException("Server HTTP ${conn.responseCode}")

                    while (true) {
                        delay(1000L)
                        val stText = URL("$baseUrl/status").readText()
                        val obj = JSONObject(stText)
                        val st = obj.getString("status")
                        if (st == "running") {
                            val d = obj.getInt("done")
                            val t = obj.getInt("total").coerceAtLeast(1)
                            progressPct = d.toFloat() / t.toFloat()
                            withContext(Dispatchers.Main) {
                                statusMsg = "Server AI: chunk $d / $t (${(progressPct * 100).toInt()}%)"
                            }
                        } else if (st == "done") {
                            break
                        } else if (st == "error") {
                            throw RuntimeException(obj.getString("error"))
                        }
                    }

                    withContext(Dispatchers.Main) { statusMsg = "Scaricamento stem dal server..." }
                    val zipConn = URL("$baseUrl/result").openConnection() as HttpURLConnection
                    zipConn.inputStream.use { zisRaw ->
                        ZipInputStream(zisRaw).use { zis ->
                            var entry = zis.nextEntry
                            while (entry != null) {
                                val outFile = if (entry.name == "basic_pitch.onnx") File(modelsDir, "basic_pitch.onnx") else File(outDir, entry.name)
                                FileOutputStream(outFile).use { fos -> zis.copyTo(fos, 65536) }
                                zis.closeEntry()
                                entry = zis.nextEntry
                            }
                        }
                    }

                    withContext(Dispatchers.Main) {
                        isBusy = false
                        onSplitCompleted(outDir.absolutePath)
                    }
                } else {
                    val tmpWav = File(context.cacheDir, "input_44k.wav")
                    val okDec = AudioDecoder.decodeUriToWav44k(context, uri, tmpWav) { msg -> statusMsg = msg }
                    if (!okDec) {
                        withContext(Dispatchers.Main) { statusMsg = "Errore decodifica audio"; isBusy = false }
                        return@launch
                    }

                    NativePlayer.unload()
                    System.gc()
                    withContext(Dispatchers.Main) { statusMsg = "Separazione AI locale in corso..." }

                    val res = NativePlayer.separateWav(
                        modelFile.absolutePath, tmpWav.absolutePath, outDir.absolutePath
                    ) { done, total ->
                        if (total > 0) {
                            progressPct = done.toFloat() / total.toFloat()
                            statusMsg = "Separazione AI: chunk $done / $total (${(progressPct * 100).toInt()}%)"
                        }
                    }

                    tmpWav.delete()
                    withContext(Dispatchers.Main) {
                        isBusy = false
                        if (res == 0) onSplitCompleted(outDir.absolutePath)
                        else statusMsg = "Errore inferenza ONNX (codice $res)"
                    }
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) { isBusy = false; statusMsg = "Errore: ${e.message}" }
            }
        }
    }

    AlertDialog(
        onDismissRequest = { if (!isBusy) onDismiss() },
        containerColor = CardDark,
        title = { Text("AI Stem Separation", color = Color.White, fontWeight = FontWeight.Bold) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                    Surface(
                        onClick = { if (!isBusy) useRemoteServer = true },
                        shape = RoundedCornerShape(8.dp),
                        color = if (useRemoteServer) Color(0xFF1F6FEB) else PillDark,
                        modifier = Modifier.weight(1f).height(36.dp)
                    ) {
                        Box(contentAlignment = Alignment.Center) {
                            Text("SERVER PI / PC", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                        }
                    }
                    Surface(
                        onClick = { if (!isBusy) useRemoteServer = false },
                        shape = RoundedCornerShape(8.dp),
                        color = if (!useRemoteServer) Color(0xFF1F6FEB) else PillDark,
                        modifier = Modifier.weight(1f).height(36.dp)
                    ) {
                        Box(contentAlignment = Alignment.Center) {
                            Text("STAND-ALONE", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                        }
                    }
                }

                if (useRemoteServer) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(
                            value = serverHost,
                            onValueChange = { if (!isBusy) serverHost = it },
                            label = { Text("IP:Porta Server", fontSize = 11.sp) },
                            singleLine = true,
                            modifier = Modifier.weight(1f)
                        )
                        Surface(
                            onClick = {
                                if (!isBusy) {
                                    statusMsg = "Ricerca PC / Raspberry Pi sulla rete..."
                                    scope.launch(Dispatchers.IO) {
                                        try {
                                            val sock = DatagramSocket()
                                            sock.broadcast = true
                                            sock.soTimeout = 1500
                                            val data = "STEMSPLIT_DISCOVER".toByteArray()
                                            val pkt = DatagramPacket(data, data.size, InetAddress.getByName("255.255.255.255"), 8766)
                                            sock.send(pkt)
                                            val buf = ByteArray(128)
                                            val resp = DatagramPacket(buf, buf.size)
                                            sock.receive(resp)
                                            val text = String(resp.data, 0, resp.length)
                                            val port = text.substringAfter(":", "8765")
                                            val foundHost = "${resp.address.hostAddress}:$port"
                                            sock.close()
                                            withContext(Dispatchers.Main) {
                                                serverHost = foundHost
                                                prefs.edit().putString("server_host", foundHost).apply()
                                                statusMsg = "Server trovato: $foundHost"
                                            }
                                        } catch (e: Exception) {
                                            withContext(Dispatchers.Main) {
                                                statusMsg = "Nessun server trovato. Attiva Server Tablet sul PC!"
                                            }
                                        }
                                    }
                                }
                            },
                            shape = RoundedCornerShape(8.dp),
                            color = Color(0xFF1F6FEB),
                            modifier = Modifier.height(52.dp)
                        ) {
                            Box(contentAlignment = Alignment.Center, modifier = Modifier.padding(horizontal = 12.dp)) {
                                Text("CERCA", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                            }
                        }
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        listOf(4, 6).forEach { cnt ->
                            Surface(
                                onClick = { if (!isBusy) remoteStemsCount = cnt },
                                shape = RoundedCornerShape(8.dp),
                                color = if (remoteStemsCount == cnt) PlayGreen else PillDark,
                                modifier = Modifier.weight(1f).height(34.dp)
                            ) {
                                Box(contentAlignment = Alignment.Center) {
                                    Text("$cnt Stems", color = Color.White, fontSize = 12.sp, fontWeight = FontWeight.Bold)
                                }
                            }
                        }
                    }
                    Button(
                        enabled = !isBusy,
                        onClick = { audioPicker.launch(arrayOf("audio/*")) },
                        colors = ButtonDefaults.buttonColors(containerColor = PlayGreen),
                        modifier = Modifier.fillMaxWidth()
                    ) { Text("INVIA BRANO AL SERVER E SEPARA", fontWeight = FontWeight.Bold) }
                } else {
                    models.forEachIndexed { idx, m ->
                        val selected = idx == selectedModelIdx
                        Surface(
                            onClick = { if (!isBusy) selectedModelIdx = idx },
                            shape = RoundedCornerShape(10.dp),
                            color = if (selected) Color(0xFF1F2937) else PillDark,
                            border = BorderStroke(1.5.dp, if (selected) Color(0xFF58A6FF) else BorderInactive),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Row(modifier = Modifier.padding(10.dp), verticalAlignment = Alignment.CenterVertically) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Text(m.label, color = Color.White, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                                    Text(m.sizeLabel, color = Color(0xFF8B949E), fontSize = 11.sp)
                                }
                                val f = File(modelsDir, m.filename)
                                Text(
                                    text = if (f.exists() && f.length() > 10_000_000L) "PRONTO" else "DA SCARICARE",
color = if (f.exists() && f.length() > 10_000_000L) PlayGreen else Color(0xFFD29922),
fontSize = 11.sp, fontWeight = FontWeight.Bold
)
}
}
}
if (!isModelInstalled) {
Button(
enabled = !isBusy,
onClick = {
isBusy = true; progressPct = 0f; statusMsg = "Download ${currentModel.filename}..."
scope.launch(Dispatchers.IO) {
try {
val conn = URL("$hfBase/${currentModel.pathOnHf}").openConnection() as HttpURLConnection
conn.connectTimeout = 15000; conn.readTimeout = 30000; conn.connect()
val totalBytes = conn.contentLengthLong
val tmpFile = File(modelsDir, currentModel.filename + ".tmp")
conn.inputStream.use { input ->
FileOutputStream(tmpFile).use { output ->
val buf = ByteArray(65536); var downloaded = 0L; var n: Int
while (input.read(buf).also { n = it } != -1) {
output.write(buf, 0, n); downloaded += n
if (totalBytes > 0) {
progressPct = downloaded.toFloat() / totalBytes.toFloat()
statusMsg = "Download: ${downloaded / (1024 * 1024)} / ${totalBytes / (1024 * 1024)} MB"
}
}
}
}
tmpFile.renameTo(modelFile)
withContext(Dispatchers.Main) { isBusy = false; refreshTick++; statusMsg = "Modello scaricato!" }
} catch (e: Exception) {
withContext(Dispatchers.Main) { isBusy = false; statusMsg = "Errore download: ${e.message}" }
}
}
},
colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF1F6FEB)),
modifier = Modifier.fillMaxWidth()
) { Text("SCARICA MODELLO (${currentModel.sizeLabel})", fontWeight = FontWeight.Bold) }
} else {
Button(
enabled = !isBusy,
onClick = { audioPicker.launch(arrayOf("audio/*")) },
colors = ButtonDefaults.buttonColors(containerColor = PlayGreen),
modifier = Modifier.fillMaxWidth()
) { Text("SCEGLI FILE AUDIO E SEPARA", fontWeight = FontWeight.Bold) }
}
}
if (isBusy) {
LinearProgressIndicator(progress = { progressPct }, color = Color(0xFF58A6FF), trackColor = PillDark, modifier = Modifier.fillMaxWidth())
}
Text(statusMsg, color = Color(0xFFC9D1D9), fontSize = 12.sp)
}
},
confirmButton = {
TextButton(enabled = !isBusy, onClick = onDismiss) { Text("CHIUDI", color = Color(0xFF8B949E)) }
}
)
}
