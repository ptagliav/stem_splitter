package com.ptagliav.stemsplit

object NativePlayer {
    init {
        System.loadLibrary("stemsplit")
    }

    external fun init()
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
}
