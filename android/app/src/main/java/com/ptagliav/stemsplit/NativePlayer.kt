package com.ptagliav.stemsplit

fun interface ProgressCallback {
    fun onProgress(done: Long, total: Long)
}

object NativePlayer {
    init {
        System.loadLibrary("stemsplit")
    }

    external fun init()
    external fun setModelsDir(dirPath: String)
    external fun loadDir(dirPath: String): Boolean
    external fun unload()
    external fun play()
    external fun pause()
    external fun stop()
    external fun rewind()
    external fun skip(seconds: Double)
    external fun setGain(stem: Int, gain: Float)
    external fun setMute(stem: Int, mute: Boolean)
    external fun setSolo(stem: Int, solo: Boolean)
    external fun setMasterGain(gain: Float)
    external fun setLoop(enable: Boolean)
    external fun setLoopBounds(startFrac: Double, endFrac: Double)
    external fun setTempo(tempoPct: Float)
    external fun setPitch(pitchSemi: Float)
    external fun getPeak(stem: Int): Float
    external fun getProgress(): Double
    external fun seek(fraction: Double)
    external fun getDuration(): Double
    external fun getChord(): String
    external fun getWaveBins(stem: Int): FloatArray
    external fun hasStem(stem: Int): Boolean
    external fun separateWav(modelPath: String, wavPath: String, outDir: String, callback: ProgressCallback?): Int

    // Spartiti, Testo Karaoke, Info & Export
    external fun analyzeScore(stem: Int)
    external fun isScoreAnalyzing(stem: Int): Boolean
    external fun getCurrentSixteenth(): Int
    external fun getScoreData(stem: Int, rhythmMode: Boolean): IntArray
    external fun getScoreChord(stem: Int, halfBarIdx: Int): String
    external fun loadLyricsText(): String
    external fun getLyricLineSec(idx: Int): Double
    external fun getLyricLineText(idx: Int): String
    external fun nudgeLyricsOffset(deltaSec: Double)
    external fun getSongInfo(): String
    external fun getActiveFolder(): String
    external fun getTotalBeats(): Int
    external fun getCurrentBeatIndex(): Int
    external fun getBeatChord(beatIdx: Int): String
    external fun exportScorePdf(stem: Int, outPath: String, rhythmMode: Boolean): Boolean
    external fun exportScoreMxml(stem: Int, outPath: String, rhythmMode: Boolean): Boolean
    external fun renderMixWav(outWavPath: String, stemMask: Int): Boolean
    external fun renderMixFormatted(outPath: String, stemMask: Int, formatCode: Int): Boolean
}
