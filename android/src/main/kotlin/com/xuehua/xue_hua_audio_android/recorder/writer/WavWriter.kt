package com.xuehua.xue_hua_audio_android.recorder.writer

import java.io.File
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Minimal streaming WAV writer: reserves a 44-byte header and patches the
 * chunk sizes on [finish].
 * 极简流式 WAV 写入器：预留 44 字节头部，在 [finish] 时回填数据长度。
 */
internal class WavWriter(path: String, sampleRate: Int, channels: Int) : PcmFileWriter {
    private val file: RandomAccessFile
    private var dataBytes = 0L
    private var finished = false

    init {
        var opened: RandomAccessFile? = null
        try {
            opened = RandomAccessFile(path, "rw")
            opened.setLength(0)
            val header = ByteBuffer.allocate(44).order(ByteOrder.LITTLE_ENDIAN)
            val byteRate = sampleRate * channels * 2
            header.put("RIFF".toByteArray())
            header.putInt(0) // patched in finish() / 在 finish() 中回填
            header.put("WAVE".toByteArray())
            header.put("fmt ".toByteArray())
            header.putInt(16)
            header.putShort(1) // PCM
            header.putShort(channels.toShort())
            header.putInt(sampleRate)
            header.putInt(byteRate)
            header.putShort((channels * 2).toShort())
            header.putShort(16)
            header.put("data".toByteArray())
            header.putInt(0) // patched in finish() / 在 finish() 中回填
            opened.write(header.array())
            file = opened
        } catch (e: Exception) {
            try {
                opened?.close()
            } catch (_: Exception) {
            }
            File(path).delete()
            throw e
        }
    }

    override fun write(buffer: ByteArray, count: Int) {
        file.write(buffer, 0, count)
        dataBytes += count
    }

    override fun finish() {
        if (finished) return
        finished = true
        try {
            file.seek(4)
            file.writeInt(Integer.reverseBytes((36 + dataBytes).toInt()))
            file.seek(40)
            file.writeInt(Integer.reverseBytes(dataBytes.toInt()))
        } finally {
            file.close()
        }
    }
}
