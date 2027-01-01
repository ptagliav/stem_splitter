package com.ptagliav.stemsplit.ui

import android.media.MediaScannerConnection
import android.os.Environment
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
import com.ptagliav.stemsplit.AudioExporter
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

@Composable
fun ExportMixDialog(
    songTitle: String,
    stems: List<StemState>,
    onDismiss: () -> Unit
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val formats = listOf("WAV", "FLAC", "AAC (M4A)", "MP3")
    var selectedFmt by remember { mutableIntStateOf(0) }
    val checkedMap = remember {
        mutableStateMapOf<Int, Boolean>().apply {
            stems.forEach { put(it.index, it.enabled) }
        }
    }
    var exporting by remember { mutableStateOf(false) }
    var statusMsg by remember { mutableStateOf("Scegli le tracce da includere nel mix e il formato:") }

    AlertDialog(
        onDismissRequest = { if (!exporting) onDismiss() },
        containerColor = CardDark,
        title = { Text("Esporta Mix Audio", color = Color.White, fontWeight = FontWeight.Bold) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text("Tracce da includere:", color = Color(0xFFC9D1D9), fontSize = 12.sp)
                stems.forEach { st ->
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
                        Checkbox(
                            checked = checkedMap[st.index] == true,
                            onCheckedChange = { if (!exporting) checkedMap[st.index] = it },
                            colors = CheckboxDefaults.colors(checkedColor = PlayGreen)
                        )
                        Text(st.name, color = Color.White, fontSize = 13.sp)
                    }
                }

                Text("Formato di uscita:", color = Color(0xFFC9D1D9), fontSize = 12.sp)
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
                    formats.forEachIndexed { idx, label ->
                        Surface(
                            onClick = { if (!exporting) selectedFmt = idx },
                            shape = RoundedCornerShape(8.dp),
                            color = if (selectedFmt == idx) Color(0xFF1F6FEB) else PillDark,
                            border = BorderStroke(1.dp, if (selectedFmt == idx) Color(0xFF58A6FF) else BorderInactive),
                            modifier = Modifier.weight(1f).height(34.dp)
                        ) {
                            Box(contentAlignment = Alignment.Center) {
                                Text(label, color = Color.White, fontSize = 10.sp, fontWeight = FontWeight.Bold)
                            }
                        }
                    }
                }

                if (exporting) {
                    LinearProgressIndicator(color = PlayGreen, modifier = Modifier.fillMaxWidth())
                }
                Text(statusMsg, color = Color(0xFFC9D1D9), fontSize = 12.sp)
            }
        },
        confirmButton = {
            Button(
                enabled = !exporting,
                colors = ButtonDefaults.buttonColors(containerColor = PlayGreen),
                onClick = {
                    var mask = 0
                    for ((idx, on) in checkedMap) if (on) mask = mask or (1 shl idx)
                    if (mask == 0) {
                        statusMsg = "Seleziona almeno una traccia!"
                        return@Button
                    }
                    exporting = true
                    statusMsg = "Rendering mix in corso..."
                    scope.launch(Dispatchers.IO) {
                        val expDir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "StemSplitExports").apply { mkdirs() }
                        val cleanName = songTitle.substringBefore(" (").replace(Regex("[^a-zA-Z0-9_-]"), "_").ifEmpty { "mix" }
                        val stamp = System.currentTimeMillis() % 10000
                        val ok = when (selectedFmt) {
                            0 -> NativePlayer.renderMixFormatted(File(expDir, "${cleanName}_$stamp.wav").absolutePath, mask, 0)
                            1 -> NativePlayer.renderMixFormatted(File(expDir, "${cleanName}_$stamp.flac").absolutePath, mask, 1)
                            2 -> {
                                val tmpWav = File(context.cacheDir, "exp_tmp.wav")
                                val r = NativePlayer.renderMixWav(tmpWav.absolutePath, mask)
                                val enc = if (r) AudioExporter.encodeWavToAacM4a(tmpWav, File(expDir, "${cleanName}_$stamp.m4a")) else false
                                tmpWav.delete()
                                enc
                            }
                            else -> NativePlayer.renderMixFormatted(File(expDir, "${cleanName}_$stamp.mp3").absolutePath, mask, 2)
                        }
                        withContext(Dispatchers.Main) {
                            exporting = false
                            if (ok) { MediaScannerConnection.scanFile(context, arrayOf(expDir.absolutePath), null, null); statusMsg = "Esportato in Music/StemSplitExports/!" } else { statusMsg = "Errore esportazione formato selezionato" }
                        }
                    }
                }
            ) { Text("ESPORTA", fontWeight = FontWeight.Bold) }
        },
        dismissButton = {
            TextButton(enabled = !exporting, onClick = onDismiss) { Text("CHIUDI", color = Color(0xFF8B949E)) }
        }
    )
}
