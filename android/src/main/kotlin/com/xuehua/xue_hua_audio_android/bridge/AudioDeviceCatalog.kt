package com.xuehua.xue_hua_audio_android.bridge

import android.content.Context
import android.media.AudioDeviceInfo
import android.media.AudioManager
import com.xuehua.xue_hua_audio_android.AudioDeviceMessage

/**
 * Enumerates Android audio input/output devices and resolves devices by id.
 * 枚举 Android 音频输入/输出设备并按 id 查找设备。
 */
internal class AudioDeviceCatalog(private val context: Context) {

    /** Human-readable name of an [AudioDeviceInfo]. / 设备的可读名称。 */
    fun deviceLabel(device: AudioDeviceInfo): String {
        val typeName =
            when (device.type) {
                AudioDeviceInfo.TYPE_BUILTIN_SPEAKER -> "Speaker"
                AudioDeviceInfo.TYPE_BUILTIN_EARPIECE -> "Earpiece"
                AudioDeviceInfo.TYPE_BUILTIN_MIC -> "Built-in mic"
                AudioDeviceInfo.TYPE_WIRED_HEADSET -> "Wired headset"
                AudioDeviceInfo.TYPE_WIRED_HEADPHONES -> "Wired headphones"
                AudioDeviceInfo.TYPE_BLUETOOTH_A2DP -> "Bluetooth"
                AudioDeviceInfo.TYPE_BLUETOOTH_SCO -> "Bluetooth (call)"
                AudioDeviceInfo.TYPE_USB_DEVICE -> "USB"
                AudioDeviceInfo.TYPE_USB_HEADSET -> "USB headset"
                else -> null
            }
        val product = device.productName?.toString().orEmpty().ifEmpty { "Device ${device.id}" }
        return if (typeName == null) product else "$product ($typeName)"
    }

    /** Enumerates devices of the given [flow] as Pigeon messages. / 按 [flow] 枚举设备并转换为 Pigeon 消息。 */
    fun listDevices(flow: Int): List<AudioDeviceMessage> {
        val audioManager = context.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        return audioManager
            .getDevices(flow)
            .filter { it.type != AudioDeviceInfo.TYPE_TELEPHONY }
            .map { AudioDeviceMessage(id = it.id.toString(), label = deviceLabel(it)) }
    }

    /** Looks up one device message by id. / 按 id 查找单个设备消息。 */
    fun deviceById(flow: Int, deviceId: String): AudioDeviceMessage? =
        listDevices(flow).firstOrNull { it.id == deviceId }
}
