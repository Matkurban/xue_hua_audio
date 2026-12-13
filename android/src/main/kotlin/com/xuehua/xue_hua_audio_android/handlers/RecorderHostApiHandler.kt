package com.xuehua.xue_hua_audio_android.handlers

import android.content.Context
import android.media.AudioManager
import com.xuehua.xue_hua_audio_android.AudioDeviceMessage
import com.xuehua.xue_hua_audio_android.AudioRecorderHostApi
import com.xuehua.xue_hua_audio_android.FlutterError
import com.xuehua.xue_hua_audio_android.RecordConfigMessage
import com.xuehua.xue_hua_audio_android.bridge.AudioDeviceCatalog
import com.xuehua.xue_hua_audio_android.bridge.CallbackAwaiter
import com.xuehua.xue_hua_audio_android.recorder.RecorderInstance
import io.flutter.plugin.common.BinaryMessenger

/**
 * Recording host API backed by [RecorderInstance]s (AudioRecord).
 * 基于 [RecorderInstance]（AudioRecord）的录音 Host API 实现。
 */
internal class RecorderHostApiHandler(
    private val context: Context,
    private val messenger: BinaryMessenger,
    private val deviceCatalog: AudioDeviceCatalog,
    private val requestPermission: ((Result<Boolean>) -> Unit) -> Unit,
) : AudioRecorderHostApi {

    private val recorders = mutableMapOf<Long, RecorderInstance>()
    private var nextRecorderId = 1L

    private fun recorderOf(id: Long): RecorderInstance =
        recorders[id]
            ?: throw FlutterError("instanceNotFound", "No recorder with id $id", null)

    override fun createRecorder(): Long {
        val id = nextRecorderId++
        recorders[id] = RecorderInstance(context, messenger, id)
        return id
    }

    override suspend fun hasPermission(): Boolean =
        CallbackAwaiter.awaitResult(requestPermission)

    override suspend fun listInputDevices(): List<AudioDeviceMessage> =
        deviceCatalog.listDevices(AudioManager.GET_DEVICES_INPUTS)

    override suspend fun getInputDevice(recorderId: Long): AudioDeviceMessage? {
        val deviceId = recorderOf(recorderId).inputDeviceId()
        return deviceId?.let { deviceCatalog.deviceById(AudioManager.GET_DEVICES_INPUTS, it) }
    }

    override suspend fun setInputDevice(recorderId: Long, deviceId: String?) {
        recorderOf(recorderId).setInputDevice(deviceId)
    }

    override suspend fun start(
        recorderId: Long,
        config: RecordConfigMessage,
        path: String,
    ) {
        val recorder = recorderOf(recorderId)
        CallbackAwaiter.awaitResult { callback -> recorder.start(config, path, callback) }
    }

    override fun pause(recorderId: Long) = recorderOf(recorderId).pause()

    override fun resume(recorderId: Long) = recorderOf(recorderId).resume()

    override suspend fun stop(recorderId: Long): String? {
        val recorder = recorderOf(recorderId)
        return CallbackAwaiter.awaitResult { callback -> recorder.stop(callback) }
    }

    override suspend fun cancel(recorderId: Long) {
        val recorder = recorderOf(recorderId)
        CallbackAwaiter.awaitResult { callback -> recorder.cancel(callback) }
    }

    override fun disposeRecorder(recorderId: Long) {
        recorders.remove(recorderId)?.dispose()
    }

    /** Releases all active recorder instances. / 释放全部活跃录音机实例。 */
    fun disposeAll() {
        recorders.values.forEach(RecorderInstance::dispose)
        recorders.clear()
    }
}
