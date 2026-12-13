package com.xuehua.xue_hua_audio_android.recorder

import android.Manifest
import android.annotation.SuppressLint
import android.content.Context
import android.content.pm.PackageManager
import android.media.AudioDeviceInfo
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioRecord
import android.media.MediaRecorder
import android.os.Handler
import android.os.Looper
import com.xuehua.xue_hua_audio_android.EncoderMessage
import com.xuehua.xue_hua_audio_android.FlutterError
import com.xuehua.xue_hua_audio_android.RecordConfigMessage
import com.xuehua.xue_hua_audio_android.bridge.EventStream
import com.xuehua.xue_hua_audio_android.recorder.writer.AacWriter
import com.xuehua.xue_hua_audio_android.recorder.writer.PcmFileWriter
import com.xuehua.xue_hua_audio_android.recorder.writer.WavWriter
import io.flutter.plugin.common.BinaryMessenger
import java.io.File
import kotlin.math.abs
import kotlin.math.log10
import kotlin.math.max

/**
 * One microphone recording instance backed by [AudioRecord].
 *
 * A background thread reads PCM, computes the peak amplitude (dBFS) and
 * feeds the active [PcmFileWriter]; amplitude and state events are pushed
 * to Dart through `xue_hua_audio/recorder_events_<id>`.
 *
 * 基于 [AudioRecord] 的单个麦克风录音实例。
 *
 * 后台线程读取 PCM、计算峰值振幅（dBFS）并交给 [PcmFileWriter] 写盘；
 * 振幅与状态事件经 `xue_hua_audio/recorder_events_<id>` 推送给 Dart。
 */
internal class RecorderInstance(
    private val context: Context,
    messenger: BinaryMessenger,
    id: Long,
) {
    private val events = EventStream(messenger, "xue_hua_audio/recorder_events_$id")
    private val mainHandler = Handler(Looper.getMainLooper())

    private var record: AudioRecord? = null
    private var thread: Thread? = null
    @Volatile
    private var running = false
    @Volatile
    private var paused = false
    private var outputPath: String? = null
    private var maxDb = -160.0
    private var preferredInputDeviceId: String? = null

    /**
     * Starts capturing with [config] and writing to [path]; [callback]
     * resolves once capture is running.
     *
     * 按 [config] 开始采集并写入 [path]；采集启动后 [callback] 完成。
     */
    @SuppressLint("MissingPermission")
    fun start(config: RecordConfigMessage, path: String, callback: (Result<Unit>) -> Unit) {
        if (running) {
            callback(
                Result.failure(
                    FlutterError("invalidState", "Recorder is already recording", null)
                )
            )
            return
        }
        if (context.checkSelfPermission(Manifest.permission.RECORD_AUDIO) !=
            PackageManager.PERMISSION_GRANTED
        ) {
            callback(
                Result.failure(
                    FlutterError("permissionDenied", "RECORD_AUDIO permission not granted", null)
                )
            )
            return
        }

        if (path.isBlank()) {
            callback(
                Result.failure(
                    FlutterError("recordingFailed", "Output path cannot be empty", null)
                )
            )
            return
        }

        val sampleRate = config.sampleRate.toInt()
        val channels = config.numChannels.toInt().coerceIn(1, 2)
        val channelConfig =
            if (channels == 1) AudioFormat.CHANNEL_IN_MONO else AudioFormat.CHANNEL_IN_STEREO
        val minBuffer =
            AudioRecord.getMinBufferSize(sampleRate, channelConfig, AudioFormat.ENCODING_PCM_16BIT)
        if (minBuffer <= 0) {
            callback(
                Result.failure(
                    FlutterError("recordingFailed", "Unsupported sample rate: $sampleRate", null)
                )
            )
            return
        }

        val parentDir = File(path).parentFile
        if (parentDir != null && !parentDir.exists()) {
            try {
                if (!parentDir.mkdirs() && !parentDir.isDirectory) {
                    callback(
                        Result.failure(
                            FlutterError(
                                "recordingFailed",
                                "Cannot create output directory: ${parentDir.path}",
                                null
                            )
                        )
                    )
                    return
                }
            } catch (e: SecurityException) {
                callback(
                    Result.failure(
                        FlutterError(
                            "permissionDenied",
                            e.message ?: "Permission denied creating output directory",
                            null
                        )
                    )
                )
                return
            }
        }

        val writer: PcmFileWriter =
            try {
                when (config.encoder) {
                    EncoderMessage.WAV -> WavWriter(path, sampleRate, channels)
                    EncoderMessage.AAC_LC ->
                        AacWriter(path, sampleRate, channels, config.bitRate.toInt())

                    EncoderMessage.OPUS -> {
                        callback(
                            Result.failure(
                                FlutterError(
                                    "unsupportedEncoder", "Opus is not supported on Android", null
                                )
                            )
                        )
                        return
                    }
                }
            } catch (e: SecurityException) {
                callback(
                    Result.failure(
                        FlutterError(
                            "permissionDenied",
                            e.message ?: "Permission denied opening output",
                            null
                        )
                    )
                )
                return
            } catch (e: Exception) {
                callback(
                    Result.failure(
                        FlutterError("recordingFailed", "Cannot open output: ${e.message}", null)
                    )
                )
                return
            }

        val audioRecord =
            try {
                AudioRecord(
                    MediaRecorder.AudioSource.MIC,
                    sampleRate,
                    channelConfig,
                    AudioFormat.ENCODING_PCM_16BIT,
                    max(minBuffer * 2, 8192)
                )
            } catch (e: SecurityException) {
                try {
                    writer.finish()
                } catch (_: Exception) {
                }
                File(path).delete()
                callback(
                    Result.failure(
                        FlutterError(
                            "permissionDenied",
                            e.message ?: "RECORD_AUDIO permission denied",
                            null
                        )
                    )
                )
                return
            }
        if (audioRecord.state != AudioRecord.STATE_INITIALIZED) {
            audioRecord.release()
            try {
                writer.finish()
            } catch (_: Exception) {
            }
            File(path).delete()
            callback(
                Result.failure(FlutterError("recordingFailed", "AudioRecord init failed", null))
            )
            return
        }

        // The per-start config id wins over the instance-level preference.
        // start 时传入的设备 id 优先于实例级偏好。
        val wantedDeviceId = config.deviceId ?: preferredInputDeviceId
        if (wantedDeviceId != null) {
            findInputDevice(wantedDeviceId)?.let(audioRecord::setPreferredDevice)
        }

        try {
            audioRecord.startRecording()
        } catch (e: SecurityException) {
            audioRecord.release()
            try {
                writer.finish()
            } catch (_: Exception) {
            }
            File(path).delete()
            callback(
                Result.failure(
                    FlutterError(
                        "permissionDenied",
                        e.message ?: "RECORD_AUDIO permission denied",
                        null
                    )
                )
            )
            return
        }

        record = audioRecord
        outputPath = path
        running = true
        paused = false
        maxDb = -160.0

        val intervalMs = config.amplitudeIntervalMs
        thread =
            Thread({ captureLoop(audioRecord, writer, intervalMs) }, "xue_hua_audio_recorder")
                .also { it.start() }

        emitState("recording")
        callback(Result.success(Unit))
    }

    private fun captureLoop(audioRecord: AudioRecord, writer: PcmFileWriter, intervalMs: Long) {
        val buffer = ByteArray(4096)
        var lastEmit = 0L
        var intervalPeak = 0
        var failure: Exception? = null
        try {
            while (running) {
                val read = audioRecord.read(buffer, 0, buffer.size)
                if (read == 0) continue
                if (read < 0) {
                    if (running) {
                        failure = IllegalStateException("AudioRecord.read failed with code $read")
                    }
                    break
                }
                if (paused) continue
                writer.write(buffer, read)

                var peak = 0
                var i = 0
                while (i + 1 < read) {
                    val sample =
                        (buffer[i].toInt() and 0xFF or (buffer[i + 1].toInt() shl 8)).toShort()
                            .toInt()
                    peak = max(peak, abs(sample))
                    i += 2
                }
                intervalPeak = max(intervalPeak, peak)
                val now = System.currentTimeMillis()
                if (now - lastEmit >= intervalMs) {
                    lastEmit = now
                    val db =
                        if (intervalPeak == 0) -160.0 else 20.0 * log10(intervalPeak / 32767.0)
                    intervalPeak = 0
                    maxDb = max(maxDb, db)
                    val currentMax = maxDb
                    mainHandler.post {
                        events.send(
                            mapOf("type" to "amplitude", "current" to db, "max" to currentMax)
                        )
                    }
                }
            }
        } catch (e: Exception) {
            failure = e
        } finally {
            running = false
            try {
                audioRecord.stop()
            } catch (_: IllegalStateException) {
            }
            audioRecord.release()
            try {
                writer.finish()
            } catch (e: Exception) {
                if (failure == null) failure = e
            }
        }
        failure?.let { e ->
            mainHandler.post {
                events.send(
                    mapOf(
                        "type" to "error",
                        "code" to "recordingFailed",
                        "message" to (e.message ?: "Recording failed")
                    )
                )
                emitState("error")
            }
        }
    }

    private fun findInputDevice(deviceId: String): AudioDeviceInfo? {
        val audioManager = context.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        return audioManager
            .getDevices(AudioManager.GET_DEVICES_INPUTS)
            .firstOrNull { it.id.toString() == deviceId }
    }

    /**
     * Selects input device [deviceId] (`null` = system default). Applies
     * immediately when recording, otherwise at the next [start].
     *
     * 选择输入设备 [deviceId]（`null` 使用系统默认）；录音中立即生效，否则在下一次 [start] 时生效。
     */
    fun setInputDevice(deviceId: String?) {
        val device =
            deviceId?.let {
                findInputDevice(it)
                    ?: throw FlutterError(
                        "deviceNotFound", "No input device with id $it", null
                    )
            }
        preferredInputDeviceId = deviceId
        record?.preferredDevice = device
    }

    /**
     * The id of the input device in use: the routed device while recording,
     * otherwise the stored preference (`null` = system default).
     */
    fun inputDeviceId(): String? {
        record?.routedDevice?.let {
            return it.id.toString()
        }
        return preferredInputDeviceId
    }

    /** Pauses capture (data is discarded while paused). / 暂停采集（暂停期间不写入数据）。 */
    fun pause() {
        if (running && !paused) {
            paused = true
            emitState("paused")
        }
    }

    /** Resumes capture. / 恢复采集。 */
    fun resume() {
        if (running && paused) {
            paused = false
            emitState("recording")
        }
    }

    /**
     * Stops recording; [callback] resolves with the file path or null when
     * nothing was recorded.
     */
    fun stop(callback: (Result<String?>) -> Unit) {
        val path = outputPath
        outputPath = null
        stopInternal()
        if (path != null) emitState("stopped")
        callback(Result.success(path))
    }

    /** Stops recording and deletes the partial file if recording was active. */
    fun cancel(callback: (Result<Unit>) -> Unit) {
        val path = outputPath
        outputPath = null
        stopInternal()
        path?.let { File(it).delete() }
        emitState("stopped")
        callback(Result.success(Unit))
    }

    /** Releases everything; deletes any in-progress recording file. */
    fun dispose() {
        val activePath = if (running) outputPath else null
        outputPath = null
        stopInternal()
        activePath?.let { File(it).delete() }
        events.dispose()
    }

    private fun stopInternal() {
        if (running) {
            running = false
            try {
                record?.stop()
            } catch (_: IllegalStateException) {
            }
            thread?.join(2000)
        }
        thread = null
        record = null
    }

    private fun emitState(state: String) {
        events.send(mapOf("type" to "state", "state" to state))
    }
}
