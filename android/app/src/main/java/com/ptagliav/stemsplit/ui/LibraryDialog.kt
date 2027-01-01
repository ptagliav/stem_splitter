package com.ptagliav.stemsplit.ui

import android.net.Uri
import android.os.Environment
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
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
import java.io.File

data class SplitSongItem(
    val title: String,
    val folderPath: String,
    val stemCount: Int,
    val metaLine: String
)

private fun isValidSplitFolder(dir: File): Boolean {
    if (!dir.exists() || !dir.isDirectory) return false
    return File(dir, "drums.wav").isFile && File(dir, "bass.wav").isFile
}

private fun scanSplitSongs(rootDirs: List<File>): List<SplitSongItem> {
    val found = mutableListOf<SplitSongItem>()
    val seen = mutableSetOf<String>()

    fun inspectDir(d: File, depth: Int) {
        if (!d.exists() || !d.isDirectory || depth > 3) return
        val canon = d.absolutePath
        if (canon in seen) return
        if (isValidSplitFolder(d)) {
            seen.add(canon)
            val has6 = File(d, "guitar.wav").isFile || File(d, "piano.wav").isFile
            val metaFile = File(d, "meta.txt")
            var metaStr = if (has6) "6 Stems" else "4 Stems"
            try {
                if (metaFile.isFile) {
                    val lines = metaFile.readLines().take(3).filter { it.isNotBlank() }
                    if (lines.isNotEmpty()) metaStr += " • " + lines.joinToString(" | ")
                }
            } catch (_: Exception) { }
            found.add(SplitSongItem(d.name, canon, if (has6) 6 else 4, metaStr))
            return
        }
        d.listFiles()?.forEach { sub ->
            if (sub.isDirectory && !sub.name.startsWith(".")) inspectDir(sub, depth + 1)
        }
    }

    rootDirs.forEach { inspectDir(it, 0) }
    return found.sortedBy { it.title.lowercase() }
}

@Composable
fun LibraryDialog(
    onDismiss: () -> Unit,
    onSelectSong: (String) -> Unit
) {
    val context = LocalContext.current
    val prefs = remember { context.getSharedPreferences("stemsplit_prefs", android.content.Context.MODE_PRIVATE) }
    var customRoot by remember { mutableStateOf(prefs.getString("library_root", "") ?: "") }

    val songs = remember(customRoot) {
        val roots = mutableListOf(
            File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "StemSplit"),
            Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC),
            Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)
        )
        if (customRoot.isNotEmpty()) roots.add(0, File(customRoot))
        scanSplitSongs(roots)
    }

    val dirPicker = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocumentTree()
    ) { uri: Uri? ->
        uri?.path?.let { raw ->
            val rel = raw.substringAfter("primary:", "")
            val full = if (rel.isNotEmpty()) "${Environment.getExternalStorageDirectory().absolutePath}/$rel" else raw
            val f = File(full)
            if (isValidSplitFolder(f)) {
                onSelectSong(f.absolutePath)
            } else {
                customRoot = full
                prefs.edit().putString("library_root", full).apply()
            }
        }
    }

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = CardDark,
        title = {
            Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
                Text("Brani Splittati (${songs.size})", color = Color.White, fontWeight = FontWeight.Bold, modifier = Modifier.weight(1f))
                Surface(onClick = { dirPicker.launch(null) }, color = PillDark, shape = RoundedCornerShape(8.dp)) {
                    Text("+ CARTELLA", color = Color(0xFF58A6FF), fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp))
                }
            }
        },
        text = {
            if (songs.isEmpty()) {
                Text("Nessuna song splittata trovata. Usa AI SPLIT o aggiungi una cartella.", color = Color(0xFF8B949E), fontSize = 13.sp)
            } else {
                LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.heightIn(max = 380.dp)) {
                    items(songs) { item ->
                        Surface(
                            onClick = { onSelectSong(item.folderPath) },
                            shape = RoundedCornerShape(10.dp),
                            color = PillDark,
                            border = BorderStroke(1.dp, BorderInactive),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Column(modifier = Modifier.padding(12.dp)) {
                                Text(item.title, color = Color.White, fontSize = 14.sp, fontWeight = FontWeight.Bold)
                                Spacer(Modifier.height(2.dp))
                                Text(item.metaLine, color = Color(0xFF8B949E), fontSize = 11.sp)
                            }
                        }
                    }
                }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text("CHIUDI", color = Color(0xFF8B949E)) }
        }
    )
}
