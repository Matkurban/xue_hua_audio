package com.xuehua.xue_hua_audio_android.recorder.writer

/**
 * Writes PCM chunks captured by [android.media.AudioRecord] into an audio file.
 * 将 [android.media.AudioRecord] 采集到的 PCM 数据块写入音频文件。
 */
internal interface PcmFileWriter {
    /** Appends [count] bytes from [buffer]. / 追加 [buffer] 中的前 [count] 字节。 */
    fun write(buffer: ByteArray, count: Int)

    /** Finalizes the file (headers, muxer). / 完成文件写入（补齐头部、结束封装）。 */
    fun finish()
}
