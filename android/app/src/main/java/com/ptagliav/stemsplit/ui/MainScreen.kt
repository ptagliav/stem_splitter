package com.ptagliav.stemsplit.ui

import android.app.Activity
import android.net.Uri
import android.os.Environment
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ptagliav.stemsplit.NativePlayer
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class StemState(
    val index: Int,
    val name: String,
    val enabled: Boolean = true,
    val solo: Boolean = false,
    val volume: Float = 0.85f,
    val hasScore: Boolean = true
)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun MainScreen(statusText: String) {
    var isPlaying by remember { mutableStateOf(false) }
    var isLoopEnabled by remember { mutableStateOf(false) }
    var loopStart by remember { mutableDoubleStateOf(0.0) }
    var loopEnd by remember { mutableDoubleStateOf(1.0) }
    var tempoPct by remember { mutableFloatStateOf(1.0f) }
    var pitchSemi by remember { mutableFloatStateOf(0f) }
    var masterVol by remember { mutableFloatStateOf(1.0f) }
    var masterPeak by remember { mutableFloatStateOf(0f) }
    var progress by remember { mutableDoubleStateOf(0.0) }
    var currentChord by remember { mutableStateOf("--") }
    var songInfo by remember { mutableStateOf("") }
    var loadedFolder by remember { mutableStateOf(statusText) }
    var waveBins by remember { mutableStateOf(FloatArray(0)) }
    var stemWaves by remember { mutableStateOf<Map<Int, FloatArray>>(emptyMap()) }
    var stemPeaks by remember { mutableStateOf<Map<Int, Float>>(emptyMap()) }
    var showAiDialog by remember { mutableStateOf(false) }
    var scoreStem by remember { mutableStateOf<StemState?>(null) }
    var showLyrics by remember { mutableStateOf(false) }
    var showChordGrid by remember { mutableStateOf(false) }
    var showLibrary by remember { mutableStateOf(false) }
    var showExport by remember { mutableStateOf(false) }
    var showAbout by remember { mutableStateOf(false) }
    var showMenu by remember { mutableStateOf(false) }
    var showEditMeta by remember { mutableStateOf(false) }
    var showEditLyrics by remember { mutableStateOf(false) }
    var isLoadingSong by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()
    val ctx = LocalContext.current

    // Allinea gli indici (0..5) all'ordine definito nel tuo player.c
    fun buildActiveStems(): List<StemState> {
        val list = mutableListOf(
            StemState(index = 0, name = "Drums"),
            StemState(index = 1, name = "Bass"),
            StemState(index = 3, name = "Vocals")
        )
        if (NativePlayer.hasStem(4)) list.add(StemState(index = 4, name = "Guitar"))
        if (NativePlayer.hasStem(5)) list.add(StemState(index = 5, name = "Piano"))
        list.add(StemState(index = 2, name = "Other", hasScore = false))
        list.add(StemState(index = 6, name = "Click (Metro)", hasScore = false, volume = 0.65f))
        return list
    }

    val stems = remember {
        mutableStateListOf<StemState>().apply {
            addAll(
                listOf(
                    StemState(index = 0, name = "Drums"),
                    StemState(index = 1, name = "Bass"),
                    StemState(index = 3, name = "Vocals"),
                    StemState(index = 2, name = "Other", hasScore = false),
                    StemState(index = 6, name = "Click (Metro)", hasScore = false, volume = 0.65f)
                )
            )
        }
    }

    // Selettore cartella Android per caricare una directory con gli stem .wav
    fun refreshAllWaveforms() {
        val map = mutableMapOf<Int, FloatArray>()
        var maxLen = 0
        for (st in stems) {
            val arr = NativePlayer.getWaveBins(st.index)
            map[st.index] = arr
            if (arr.size > maxLen) maxLen = arr.size
        }
        stemWaves = map
        if (maxLen > 0) {
            val mix = FloatArray(maxLen)
            var peakAll = 0.001f
            for (i in 0 until maxLen) {
                var sum = 0f
                for ((idx, arr) in map) {
                    if (idx != 6 && i < arr.size) sum += arr[i]
                }
                mix[i] = sum
                if (sum > peakAll) peakAll = sum
            }
            for (i in 0 until maxLen) mix[i] = (mix[i] / peakAll).coerceIn(0f, 1f)
            waveBins = mix
        }
    }


    fun openSplitSongFolder(fullPath: String) {
        if (isLoadingSong) return
        isLoadingSong = true
        loadedFolder = "Caricamento ${fullPath.substringAfterLast("/")}..."
        scope.launch(Dispatchers.IO) {
            val ok = NativePlayer.loadDir(fullPath)
            val infoStr = if (ok) NativePlayer.getSongInfo() else ""
            val dur = if (ok) NativePlayer.getDuration().toInt() else 0
            val activeList = if (ok) buildActiveStems() else emptyList()
            withContext(Dispatchers.Main) {
                isLoadingSong = false
                if (ok) {
                    loadedFolder = "${fullPath.substringAfterLast("/")} (${String.format("%02d:%02d", dur / 60, dur % 60)})"
                    songInfo = infoStr
                    isPlaying = false
                    progress = 0.0
                    isLoopEnabled = false
                    loopStart = 0.0
                    loopEnd = 1.0
                    NativePlayer.setLoop(false)
                    NativePlayer.setLoopBounds(0.0, 1.0)
                    stemPeaks = emptyMap(); masterPeak = 0f
                    stems.clear()
                    stems.addAll(activeList)
                    stems.forEach { st ->
                        NativePlayer.setMute(st.index, false)
                        NativePlayer.setSolo(st.index, false)
                        NativePlayer.setGain(st.index, st.volume)
                    }
                    refreshAllWaveforms()
                } else {
                    loadedFolder = "Errore caricamento: $fullPath"
                }
            }
        }
    }

    val folderPicker = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocumentTree()
    ) { uri: Uri? ->
        uri?.path?.let { rawPath ->
            val relPath = rawPath.substringAfter("primary:", "")
            val fullPath = if (relPath.isNotEmpty()) {
                "${Environment.getExternalStorageDirectory().absolutePath}/$relPath"
            } else rawPath

            val ok = NativePlayer.loadDir(fullPath)
            if (ok) {
                val dur = NativePlayer.getDuration().toInt()
                val mins = dur / 60
                val secs = dur % 60
                loadedFolder = "${fullPath.substringAfterLast("/")} (${String.format("%02d:%02d", mins, secs)})"
                isPlaying = false
                progress = 0.0
                stems.clear()
                stems.addAll(buildActiveStems())
                stems.forEach { st ->
                    NativePlayer.setMute(st.index, false)
                    NativePlayer.setSolo(st.index, false)
                    NativePlayer.setGain(st.index, st.volume)
                }
                refreshAllWaveforms()
            } else {
                loadedFolder = "Errore caricamento: $fullPath"
            }
        }
    }

    // Loop di aggiornamento UI sincronizzato con il motore C (25 fps)
    LaunchedEffect(isPlaying) {
        while (isPlaying) {
            progress = NativePlayer.getProgress()
            val chord = NativePlayer.getChord()
            if (chord.isNotEmpty()) currentChord = chord
            val pk = mutableMapOf<Int, Float>()
            for (st in stems) {
                val raw = NativePlayer.getPeak(st.index)
                val prev = (stemPeaks[st.index] ?: 0f) * 0.78f
                pk[st.index] = maxOf(raw, prev)
            }
            stemPeaks = pk
            val maxStemPk = pk.values.maxOrNull() ?: 0f
            masterPeak = (maxStemPk * masterVol).coerceIn(0f, 1f)
            delay(40L)
        }
    }

    scoreStem?.let { st ->
        ScoreSheetDialog(
            stemIndex = st.index,
            stemName = st.name,
            accentColor = Color(0xFF58A6FF),
            isPlaying = isPlaying,
            onTogglePlay = {
                if (isPlaying) NativePlayer.pause() else NativePlayer.play()
                isPlaying = !isPlaying
            },
            onDismiss = { scoreStem = null }
        )
    }

    if (showChordGrid) {
        ChordGridDialog(
            isPlaying = isPlaying,
            onTogglePlay = {
                if (isPlaying) {
                    NativePlayer.pause()
                    isPlaying = false
                    stemPeaks = emptyMap(); masterPeak = 0f
                } else {
                    NativePlayer.play()
                    isPlaying = true
                }
            },
            onDismiss = { showChordGrid = false }
        )
    }

    if (showLyrics) {
        LyricsDialog(
            isPlaying = isPlaying,
            onTogglePlay = {
                if (isPlaying) NativePlayer.pause() else NativePlayer.play()
                isPlaying = !isPlaying
            },
            onDismiss = { showLyrics = false }
        )
    }

    if (showAiDialog) {
        AiSplitDialog(
            onDismiss = { showAiDialog = false },
            onSplitCompleted = { outFolder ->
                showAiDialog = false
                openSplitSongFolder(outFolder)
            }
        )
    }

    if (showLibrary) {
        LibraryDialog(
            onDismiss = { showLibrary = false },
            onSelectSong = { folder ->
                showLibrary = false
                openSplitSongFolder(folder)
            }
        )
    }

    if (showEditMeta) {
        EditMetaDialog(
            folderPath = NativePlayer.getActiveFolder(),
            onDismiss = { showEditMeta = false },
            onSaved = {
                showEditMeta = false
                val active = NativePlayer.getActiveFolder()
                if (active.isNotEmpty()) openSplitSongFolder(active)
            }
        )
    }

    if (showEditLyrics) {
        EditLyricsDialog(
            folderPath = NativePlayer.getActiveFolder(),
            onDismiss = { showEditLyrics = false },
            onSaved = {
                showEditLyrics = false
                showLyrics = true
            }
        )
    }

    if (showAbout) {
        AlertDialog(
            onDismissRequest = { showAbout = false },
            containerColor = CardDark,
            title = {
                Text("Stem Split • v1.9.0", color = Color.White, fontWeight = FontWeight.Bold)
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        "Workstation multitraccia, separazione AI e trascrizione spartiti per Android & Desktop.",
                        color = Color(0xFFC9D1D9),
                        fontSize = 13.sp
                    )
                    HorizontalDivider(color = BorderInactive)
                    Text("Autore: Paolo Tagliavini (ptagliav)", color = Color.White, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                    Text("Motore Audio & DSP: C/C++, miniaudio, SoundTouch, libsndfile", color = Color(0xFF8B949E), fontSize = 12.sp)
                    Text("AI Separation & Pitch: ONNX Runtime, HTDemucs, Basic Pitch, Beat This!", color = Color(0xFF8B949E), fontSize = 12.sp)
                    Text("Licenza: MIT Open Source", color = Color(0xFF58A6FF), fontSize = 12.sp)
                }
            },
            confirmButton = {
                TextButton(onClick = { showAbout = false }) {
                    Text("CHIUDI", color = PlayGreen, fontWeight = FontWeight.Bold)
                }
            }
        )
    }

    if (showExport) {
        ExportMixDialog(
            songTitle = loadedFolder,
            stems = stems.toList(),
            onDismiss = { showExport = false }
        )
    }

    Column(
        modifier = Modifier
        .fillMaxSize()
        .background(BgDark)
        .statusBarsPadding()
        .navigationBarsPadding()
    ) {
        // 1. Visualizzatore Waveform + Beat (toccabile per fare Seek)
        Box(
            modifier = Modifier
            .fillMaxWidth()
            .height(165.dp)
            .padding(12.dp)
            .pointerInput(Unit) {
                detectTapGestures { offset ->
                    val frac = (offset.x / size.width).coerceIn(0f, 1f).toDouble()
                    NativePlayer.seek(frac)
                    progress = frac
                }
            },
            contentAlignment = Alignment.Center
        ) {
            Canvas(modifier = Modifier.fillMaxSize()) {
                val centerY = size.height / 2f
                drawLine(
                    color = BorderInactive,
                    start = Offset(0f, centerY),
                    end = Offset(size.width, centerY),
                    strokeWidth = 2f
                )

                // Disegna la waveform reale estratta da player_get_wave_peak()
                if (waveBins.isNotEmpty()) {
                    val stepX = size.width / waveBins.size
                    for (i in waveBins.indices) {
                        val x = i * stepX
                        val amp = (waveBins[i] * centerY * 0.9f).coerceAtLeast(2f)
                        val played = (i.toDouble() / waveBins.size) <= progress
                        drawLine(
                            color = if (played) Color(0xFF58A6FF) else Color(0xFF30363D),
                            start = Offset(x, centerY - amp),
                            end = Offset(x, centerY + amp),
                            strokeWidth = (stepX * 0.8f).coerceAtLeast(1.5f)
                        )
                    }
                }

                // Evidenziazione visiva Loop A-B sulla waveform
                if (isLoopEnabled || loopStart > 0.001 || loopEnd < 0.999) {
                    val ax = (loopStart * size.width).toFloat()
                    val bx = (loopEnd * size.width).toFloat()
                    if (bx > ax) {
                        drawRect(
                            color = Color(0xFF1F6FEB).copy(alpha = if (isLoopEnabled) 0.24f else 0.10f),
                            topLeft = Offset(ax, 6f),
                            size = androidx.compose.ui.geometry.Size(bx - ax, size.height - 12f)
                        )
                    }
                    drawLine(PlayGreen, Offset(ax, 4f), Offset(ax, size.height - 4f), strokeWidth = 3f)
                    drawLine(Color(0xFFD29922), Offset(bx, 4f), Offset(bx, size.height - 4f), strokeWidth = 3f)
                }

                // Cursore di riproduzione verticale
                val cursorX = (progress * size.width).toFloat()
                drawLine(
                    color = Color(0xFFF85149),
                    start = Offset(cursorX, 8f),
                    end = Offset(cursorX, size.height - 8f),
                    strokeWidth = 4f
                )
            }

            // Badge Accordo corrente in alto a sinistra (toccabile per aprire la Griglia Accordi)
            Surface(
                onClick = { showChordGrid = true },
                color = CardDark.copy(alpha = 0.85f),
                shape = RoundedCornerShape(8.dp),
                modifier = Modifier.align(Alignment.TopStart)
            ) {
                Text(
                    text = if (songInfo.isNotEmpty()) "Chord: $currentChord  •  $songInfo" else "Chord: $currentChord",
                    color = Color(0xFF58A6FF),
                    fontSize = 13.sp,
                    fontWeight = FontWeight.Bold,
                    modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp)
                )
            }

            Box(modifier = Modifier.align(Alignment.TopEnd)) {
                Surface(
                    onClick = { showMenu = true },
                    color = CardDark.copy(alpha = 0.90f),
                    shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.size(34.dp)
                ) {
                    Box(contentAlignment = Alignment.Center) {
                        Text("☰", color = Color(0xFF58A6FF), fontSize = 17.sp, fontWeight = FontWeight.Bold)
                    }
                }
                DropdownMenu(
                    expanded = showMenu,
                    onDismissRequest = { showMenu = false },
                    containerColor = CardDark
                ) {
                    DropdownMenuItem(
                        text = { Text("Griglia Accordi", color = Color(0xFFF2C726), fontSize = 14.sp, fontWeight = FontWeight.Bold) },
                        onClick = { showMenu = false; showChordGrid = true }
                    )
                    DropdownMenuItem(
                        text = { Text("Modifica Dati Brano", color = Color.White, fontSize = 14.sp) },
                        onClick = { showMenu = false; showEditMeta = true }
                    )
                    DropdownMenuItem(
                        text = { Text("Cerca / Modifica Testo (.LRC)", color = Color.White, fontSize = 14.sp) },
                        onClick = { showMenu = false; showEditLyrics = true }
                    )
                    HorizontalDivider(color = BorderInactive)
                    DropdownMenuItem(
                        text = { Text("Versione e Credits", color = Color(0xFF58A6FF), fontSize = 14.sp) },
                        onClick = { showMenu = false; showAbout = true }
                    )
                    HorizontalDivider(color = BorderInactive)
                    DropdownMenuItem(
                        text = { Text("Esci", color = Color(0xFFF85149), fontSize = 14.sp, fontWeight = FontWeight.Bold) },
                        onClick = {
                            showMenu = false
                            NativePlayer.stop()
                            NativePlayer.unload()
                            (ctx as? Activity)?.finishAffinity()
                        }
                    )
                }
            }

            Text(
                text = loadedFolder,
                color = Color(0xFF8B949E),
                fontSize = 11.sp,
                modifier = Modifier.align(Alignment.BottomEnd)
            )
        }

        if (isLoadingSong) {
            LinearProgressIndicator(color = Color(0xFF58A6FF), trackColor = PillDark, modifier = Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 2.dp))
        }

        // 2. Barra Azioni Principali (START/STOP, LOOP A-B, RESET, APRI)
        Row(
            modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 12.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Button(
                onClick = {
                    if (isPlaying) {
                        NativePlayer.pause()
                        isPlaying = false
                        stemPeaks = emptyMap(); masterPeak = 0f
                    } else {
                        NativePlayer.play()
                        isPlaying = true
                    }
                },
                colors = ButtonDefaults.buttonColors(
                    containerColor = if (isPlaying) StopRed else PlayGreen
                ),
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(1.2f)
            ) {
                Text(if (isPlaying) "STOP" else "START", fontWeight = FontWeight.Bold)
            }

            Row(
                horizontalArrangement = Arrangement.spacedBy(4.dp),
                modifier = Modifier.weight(1.45f).height(40.dp)
            ) {
                Surface(
                    onClick = {
                        loopStart = progress.coerceIn(0.0, 0.99)
                        if (loopEnd <= loopStart + 0.01) loopEnd = 1.0
                        NativePlayer.setLoopBounds(loopStart, loopEnd)
                    },
                    color = PillDark,
                    shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(0.85f).fillMaxHeight()
                ) {
                    Box(contentAlignment = Alignment.Center) {
                        Text("IN", color = PlayGreen, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                    }
                }
                Surface(
                    onClick = {
                        isLoopEnabled = !isLoopEnabled
                        NativePlayer.setLoopBounds(loopStart, loopEnd)
                        NativePlayer.setLoop(isLoopEnabled)
                    },
                    color = if (isLoopEnabled) Color(0xFF1F6FEB) else PillDark,
                    shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(1.1f).fillMaxHeight()
                ) {
                    Box(contentAlignment = Alignment.Center) {
                        Text("LOOP", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                    }
                }
                Surface(
                    onClick = {
                        loopEnd = progress.coerceIn(0.01, 1.0)
                        if (loopStart >= loopEnd - 0.01) loopStart = 0.0
                        NativePlayer.setLoopBounds(loopStart, loopEnd)
                        isLoopEnabled = true
                        NativePlayer.setLoop(true)
                    },
                    color = PillDark,
                    shape = RoundedCornerShape(8.dp),
                    modifier = Modifier.weight(0.95f).fillMaxHeight()
                ) {
                    Box(contentAlignment = Alignment.Center) {
                        Text("OUT", color = Color(0xFFD29922), fontSize = 11.sp, fontWeight = FontWeight.Bold)
                    }
                }
            }

            Surface(
                onClick = {
                    NativePlayer.stop()
                    NativePlayer.rewind()
                    isPlaying = false
                    stemPeaks = emptyMap(); masterPeak = 0f
                    progress = 0.0
                },
                color = PillDark,
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(1f).height(40.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("REWIND", color = Color.White, fontSize = 12.sp, fontWeight = FontWeight.SemiBold)
                }
            }

            Surface(
                onClick = { showLibrary = true },
                color = PillDark,
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(0.9f).height(40.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("APRI", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                }
            }

            Surface(
                onClick = { showAiDialog = true },
                color = Color(0xFF1F6FEB),
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(1.0f).height(40.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("AI SPLIT", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                }
            }
            Surface(
                onClick = { showLyrics = true },
                color = PillDark,
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(0.85f).height(40.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("TESTO", color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                }
            }

            Surface(
                onClick = { showExport = true },
                color = PillDark,
                shape = RoundedCornerShape(10.dp),
                modifier = Modifier.weight(0.95f).height(40.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("ESPORTA", color = Color(0xFF3FB950), fontSize = 11.sp, fontWeight = FontWeight.Bold)
                }
            }
        }

        Spacer(modifier = Modifier.height(8.dp))

        // 3. Card Tempo & Pitch collegata a SoundTouch (player_set_tempo / player_set_pitch)
        Surface(
            modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 12.dp),
            shape = RoundedCornerShape(12.dp),
            color = CardDark
        ) {
            Column(modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        text = "Velocità: ${(tempoPct * 100).toInt()}%",
                        color = Color.White,
                        fontWeight = FontWeight.Bold,
                        fontSize = 12.sp,
                        modifier = Modifier.width(96.dp)
                    )
                    SmallRoundBtn("-5") {
                        tempoPct = (tempoPct - 0.05f).coerceIn(0.5f, 1.5f)
                        NativePlayer.setTempo(tempoPct * 100f)
                    }
                    Slider(
                        value = tempoPct,
                        onValueChange = {
                            tempoPct = it
                            NativePlayer.setTempo(it * 100f)
                        },
                        valueRange = 0.5f..1.5f,
                        colors = SliderDefaults.colors(
                            thumbColor = Color(0xFF58A6FF),
                            activeTrackColor = Color(0xFF58A6FF),
                            inactiveTrackColor = PillDark
                        ),
                        track = { sliderState ->
                            SliderDefaults.Track(
                                sliderState = sliderState,
                                modifier = Modifier.height(4.dp),
                                colors = SliderDefaults.colors(
                                    activeTrackColor = Color(0xFF58A6FF),
                                    inactiveTrackColor = PillDark
                                )
                            )
                        },
                        modifier = Modifier.weight(1f).padding(horizontal = 8.dp).height(20.dp)
                    )
                    SmallRoundBtn("+5") {
                        tempoPct = (tempoPct + 0.05f).coerceIn(0.5f, 1.5f)
                        NativePlayer.setTempo(tempoPct * 100f)
                    }
                }
                Spacer(modifier = Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        text = "Pitch: ${if (pitchSemi > 0) "+" else ""}${pitchSemi.toInt()} st",
                        color = Color(0xFFC9D1D9),
                        fontWeight = FontWeight.Bold,
                        fontSize = 12.sp,
                        modifier = Modifier.width(96.dp)
                    )
                    SmallRoundBtn("-1") {
                        pitchSemi = (pitchSemi - 1f).coerceIn(-12f, 12f)
                        NativePlayer.setPitch(pitchSemi)
                    }
                    Slider(
                        value = pitchSemi,
                        onValueChange = {
                            pitchSemi = it
                            NativePlayer.setPitch(it)
                        },
                        valueRange = -12f..12f,
                        colors = SliderDefaults.colors(
                            thumbColor = Color(0xFFA371F7),
                            activeTrackColor = Color(0xFFA371F7),
                            inactiveTrackColor = PillDark
                        ),
                        track = { sliderState ->
                            SliderDefaults.Track(
                                sliderState = sliderState,
                                modifier = Modifier.height(4.dp),
                                colors = SliderDefaults.colors(
                                    activeTrackColor = Color(0xFFA371F7),
                                    inactiveTrackColor = PillDark
                                )
                            )
                        },
                        modifier = Modifier.weight(1f).padding(horizontal = 8.dp).height(20.dp)
                    )
                    SmallRoundBtn("+1") {
                        pitchSemi = (pitchSemi + 1f).coerceIn(-12f, 12f)
                        NativePlayer.setPitch(pitchSemi)
                    }
                }
                Spacer(modifier = Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        text = "Master: ${(masterVol * 100).toInt()}%",
                        color = Color(0xFFC9D1D9),
                        fontWeight = FontWeight.Bold,
                        fontSize = 12.sp,
                        modifier = Modifier.width(86.dp)
                    )
                    Slider(
                        value = masterVol,
                        onValueChange = {
                            masterVol = it
                            NativePlayer.setMasterGain(it)
                        },
                        valueRange = 0f..1.5f,
                        colors = SliderDefaults.colors(
                            thumbColor = PlayGreen,
                            activeTrackColor = PlayGreen,
                            inactiveTrackColor = PillDark
                        ),
                        track = { sliderState ->
                            SliderDefaults.Track(
                                sliderState = sliderState,
                                modifier = Modifier.height(4.dp),
                                colors = SliderDefaults.colors(
                                    activeTrackColor = PlayGreen,
                                    inactiveTrackColor = PillDark
                                )
                            )
                        },
                        modifier = Modifier.weight(0.60f).height(20.dp)
                    )
                    Spacer(modifier = Modifier.width(12.dp))
                    val numLeds = 12
                    val scaledMaster = if (masterPeak > 0.001f) kotlin.math.sqrt(masterPeak.coerceIn(0f, 1f)) else 0f
                    val activeLeds = (scaledMaster * numLeds * 1.15f).toInt().coerceIn(0, numLeds)
                    Row(
                        horizontalArrangement = Arrangement.spacedBy(3.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        modifier = Modifier.weight(0.40f)
                    ) {
                        for (led in 0 until numLeds) {
                            val lit = led < activeLeds
                            val ledColor = when {
                                !lit -> Color(0xFF21262D)
                                led >= 10 -> Color(0xFFF85149)
                                led >= 7 -> Color(0xFFD29922)
                                else -> PlayGreen
                            }
                            Box(
                                modifier = Modifier
                                    .weight(1f)
                                    .height(8.dp)
                                    .background(ledColor, RoundedCornerShape(2.dp))
                            )
                        }
                    }
                }
            }
        }
        Spacer(modifier = Modifier.height(6.dp))
        // 4. Lista Tracce Stems collegata a player_set_mute / player_set_solo / player_set_gain
        LazyColumn(modifier = Modifier.weight(1f)) {
            itemsIndexed(stems) { listIdx, stem ->
                StemCard(
                    name = stem.name,
                    enabled = stem.enabled,
                    solo = stem.solo,
                    volume = stem.volume,
                    peakLevel = stemPeaks[stem.index] ?: 0f,
                    accentColor = StemPalette[stem.name] ?: Color(0xFF58A6FF),
                    hasScore = stem.hasScore,
                    waveBins = stemWaves[stem.index] ?: FloatArray(0),
                    progress = progress,
                    onSeek = { frac -> NativePlayer.seek(frac); progress = frac },
                    onToggleEnabled = { isEnabled ->
                        stems[listIdx] = stem.copy(enabled = isEnabled)
                        NativePlayer.setMute(stem.index, !isEnabled)
                    },
                    onToggleSolo = {
                        val newSolo = !stem.solo
                        stems[listIdx] = stem.copy(solo = newSolo)
                        NativePlayer.setSolo(stem.index, newSolo)
                    },
                    onOpenScore = { scoreStem = stem },
                    onVolumeChange = { newVol ->
                        stems[listIdx] = stem.copy(volume = newVol)
                        NativePlayer.setGain(stem.index, newVol)
                    }
                )
            }
        }
    }
}
@Composable
private fun SmallRoundBtn(label: String, onClick: () -> Unit) {
    Surface(
        onClick = onClick,
        shape = CircleShape,
        color = PillDark,
        modifier = Modifier.size(32.dp)
    ) {
        Box(contentAlignment = Alignment.Center) {
            Text(label, color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.Bold)
        }
    }
}
