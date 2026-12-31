package com.ptagliav.stemsplit

import android.content.Context
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.net.Uri
import java.io.File
import java.io.FileOutputStream
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder

object AudioDecoder {
    fun decodeUriToWav44k(context: Context, uri: Uri, outWavFile: File, onStatus: (String) -> Unit): Boolean {
        onStatus("Decodifica audio in corso...")
        val extractor = MediaExtractor()
        extractor.setDataSource(context, uri, null)

        var trackIndex = -1
        var format: MediaFormat? = null
        for (i in 0 until extractor.trackCount) {
            val f = extractor.getTrackFormat(i)
            val mime = f.getString(MediaFormat.KEY_MIME) ?: ""
            if (mime.startsWith("audio/")) {
                trackIndex = i
                format = f
                break
            }
        }
        if (trackIndex < 0 || format == null) {
            extractor.release()
            return false
        }

        extractor.selectTrack(trackIndex)
        val mime = format.getString(MediaFormat.KEY_MIME)!!
        var sampleRate = format.getInteger(MediaFormat.KEY_SAMPLE_RATE)
        var channels = format.getInteger(MediaFormat.KEY_CHANNEL_COUNT)

        val codec = MediaCodec.createDecoderByType(mime)
        codec.configure(format, null, null, 0)
        codec.start()

        val fos = FileOutputStream(outWavFile)
        fos.write(ByteArray(44))

        val info = MediaCodec.BufferInfo()
        var sawInputEOS = false
        var sawOutputEOS = false
        var totalPcmBytes = 0L

        while (!sawOutputEOS) {
            if (!sawInputEOS) {
                val inIdx = codec.dequeueInputBuffer(10_000)
                if (inIdx >= 0) {
                    val inBuf = codec.getInputBuffer(inIdx)!!
                    val sampleSize = extractor.readSampleData(inBuf, 0)
                    if (sampleSize < 0) {
                        codec.queueInputBuffer(inIdx, 0, 0, 0L, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                        sawInputEOS = true
                    } else {
                        codec.queueInputBuffer(inIdx, 0, sampleSize, extractor.sampleTime, 0)
                        extractor.advance()
                    }
                }
            }

            val outIdx = codec.dequeueOutputBuffer(info, 10_000)
            if (outIdx >= 0) {
                val outBuf = codec.getOutputBuffer(outIdx)!!
                if (info.size > 0) {
                    val chunk = ByteArray(info.size)
                    outBuf.position(info.offset)
                    outBuf.get(chunk)
                    val stereo44 = resampleAndStereo(chunk, sampleRate, channels)
                    fos.write(stereo44)
                    totalPcmBytes += stereo44.size
                }
                codec.releaseOutputBuffer(outIdx, false)
                if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) {
                    sawOutputEOS = true
                }
            } else if (outIdx == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                val newFmt = codec.outputFormat
                sampleRate = newFmt.getInteger(MediaFormat.KEY_SAMPLE_RATE)
                channels = newFmt.getInteger(MediaFormat.KEY_CHANNEL_COUNT)
            }
        }

        fos.close()
        codec.stop()
        codec.release()
        extractor.release()

        writeWavHeader(outWavFile, totalPcmBytes, 44100, 2)
        return totalPcmBytes > 0
    }

    private fun resampleAndStereo(pcm16: ByteArray, srcRate: Int, srcCh: Int): ByteArray {
        val shorts = ShortArray(pcm16.size / 2)
        ByteBuffer.wrap(pcm16).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(shorts)
        val srcFrames = shorts.size / srcCh
        if (srcFrames == 0) return ByteArray(0)

        val dstFrames = if (srcRate == 44100) srcFrames else ((srcFrames.toLong() * 44100L) / srcRate).toInt()
        val outBuf = ByteBuffer.allocate(dstFrames * 4).order(ByteOrder.LITTLE_ENDIAN)

        for (i in 0 until dstFrames) {
            val pos = if (srcRate == 44100) i.toDouble() else (i.toDouble() * srcRate) / 44100.0
            val idx0 = pos.toInt().coerceIn(0, srcFrames - 1)
            val idx1 = (idx0 + 1).coerceIn(0, srcFrames - 1)
            val frac = (pos - idx0).toFloat()

            val l0 = shorts[idx0 * srcCh]
            val l1 = shorts[idx1 * srcCh]
            val l = (l0 + (l1 - l0) * frac).toInt().toShort()

            val r = if (srcCh >= 2) {
                val r0 = shorts[idx0 * srcCh + 1]
                val r1 = shorts[idx1 * srcCh + 1]
                (r0 + (r1 - r0) * frac).toInt().toShort()
            } else l

            outBuf.putShort(l)
            outBuf.putShort(r)
        }
        return outBuf.array()
    }

    private fun writeWavHeader(file: File, pcmDataLen: Long, sampleRate: Int, channels: Int) {
        val raf = RandomAccessFile(file, "rw")
        raf.seek(0)
        val header = ByteBuffer.allocate(44).order(ByteOrder.LITTLE_ENDIAN)
        val byteRate = sampleRate * channels * 2
        header.put("RIFF".toByteArray())
        header.putInt((36 + pcmDataLen).toInt())
        header.put("WAVE".toByteArray())
        header.put("fmt ".toByteArray())
        header.putInt(16)
        header.putShort(1)
        header.putShort(channels.toShort())
        header.putInt(sampleRate)
        header.putInt(byteRate)
        header.putShort((channels * 2).toShort())
        header.putShort(16)
        header.put("data".toByteArray())
        header.putInt(pcmDataLen.toInt())
        raf.write(header.array())
        raf.close()
    }
}
