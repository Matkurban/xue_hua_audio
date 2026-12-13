package com.xuehua.xue_hua_audio_android.recorder.writer

import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.media.MediaMuxer
import java.io.File

private const val MAX_EOS_DEQUEUE_ATTEMPTS = 20
private const val MAX_EOS_DRAIN_IDLE_ATTEMPTS = 200
private const val EOS_DRAIN_TIMEOUT_MS = 2_000L

/**
 * AAC-LC writer: encodes PCM with [MediaCodec] and muxes into an `.m4a`
 * (MPEG-4) file with [MediaMuxer].
 * AAC-LC 写入器：用 [MediaCodec] 编码 PCM，并用 [MediaMuxer] 封装为
 * `.m4a`（MPEG-4）文件。
 */
internal class AacWriter(
    path: String,
    sampleRate: Int,
    channels: Int,
    bitRate: Int,
) : PcmFileWriter {
    private val codec: MediaCodec
    private val muxer: MediaMuxer
    private var trackIndex = -1
    private var muxerStarted = false
    private var presentationTimeUs = 0L
    private var hasQueuedFrames = false
    private var finished = false
    private val bytesPerSecond = sampleRate * channels * 2

    init {
        var createdCodec: MediaCodec? = null
        var createdMuxer: MediaMuxer? = null
        try {
            val format =
                MediaFormat.createAudioFormat(
                    MediaFormat.MIMETYPE_AUDIO_AAC, sampleRate, channels
                )
            format.setInteger(
                MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC
            )
            format.setInteger(MediaFormat.KEY_BIT_RATE, bitRate)
            createdCodec = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_AUDIO_AAC)
            createdCodec.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
            createdMuxer = MediaMuxer(path, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)
            createdCodec.start()
            codec = createdCodec
            muxer = createdMuxer
        } catch (e: Exception) {
            try {
                createdCodec?.release()
            } catch (_: Exception) {
            }
            try {
                createdMuxer?.release()
            } catch (_: Exception) {
            }
            File(path).delete()
            throw e
        }
    }

    override fun write(buffer: ByteArray, count: Int) {
        var offset = 0
        while (offset < count) {
            val inIndex = codec.dequeueInputBuffer(10_000)
            if (inIndex < 0) {
                drainOutput(untilEos = false)
                continue
            }
            val input = codec.getInputBuffer(inIndex) ?: continue
            val chunk = minOf(input.remaining(), count - offset)
            input.put(buffer, offset, chunk)
            codec.queueInputBuffer(inIndex, 0, chunk, presentationTimeUs, 0)
            hasQueuedFrames = true
            presentationTimeUs += chunk * 1_000_000L / bytesPerSecond
            offset += chunk
            drainOutput(untilEos = false)
        }
    }

    override fun finish() {
        if (finished) return
        finished = true
        try {
            if (hasQueuedFrames) {
                var eosQueued = false
                for (attempt in 0 until MAX_EOS_DEQUEUE_ATTEMPTS) {
                    val inIndex = codec.dequeueInputBuffer(10_000)
                    if (inIndex >= 0) {
                        codec.queueInputBuffer(
                            inIndex,
                            0,
                            0,
                            presentationTimeUs,
                            MediaCodec.BUFFER_FLAG_END_OF_STREAM
                        )
                        eosQueued = true
                        break
                    }
                    drainOutput(untilEos = false)
                }
                if (eosQueued) {
                    drainOutput(untilEos = true)
                }
            }
        } finally {
            try {
                codec.stop()
            } catch (_: Exception) {
            }
            try {
                codec.release()
            } catch (_: Exception) {
            }
            if (muxerStarted) {
                try {
                    muxer.stop()
                } catch (_: Exception) {
                }
            }
            try {
                muxer.release()
            } catch (_: Exception) {
            }
        }
    }

    private fun drainOutput(untilEos: Boolean) {
        val info = MediaCodec.BufferInfo()
        var idleAttempts = 0
        val startMs = System.currentTimeMillis()
        while (true) {
            val outIndex = codec.dequeueOutputBuffer(info, if (untilEos) 10_000 else 0)
            when {
                outIndex == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> {
                    idleAttempts = 0
                    trackIndex = muxer.addTrack(codec.outputFormat)
                    muxer.start()
                    muxerStarted = true
                }

                outIndex >= 0 -> {
                    idleAttempts = 0
                    val output = codec.getOutputBuffer(outIndex)
                    if (output != null &&
                        info.size > 0 &&
                        muxerStarted &&
                        (info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0
                    ) {
                        muxer.writeSampleData(trackIndex, output, info)
                    }
                    codec.releaseOutputBuffer(outIndex, false)
                    if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) {
                        return
                    }
                }

                else -> {
                    if (!untilEos) return
                    idleAttempts++
                    if (idleAttempts >= MAX_EOS_DRAIN_IDLE_ATTEMPTS ||
                        System.currentTimeMillis() - startMs >= EOS_DRAIN_TIMEOUT_MS
                    ) {
                        return
                    }
                }
            }
        }
    }
}
