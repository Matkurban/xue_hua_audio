package com.xuehua.xue_hua_audio_android.handlers

import android.content.Context
import android.media.AudioManager
import com.xuehua.xue_hua_audio_android.AudioDeviceMessage
import com.xuehua.xue_hua_audio_android.AudioPlayerHostApi
import com.xuehua.xue_hua_audio_android.AudioSourceMessage
import com.xuehua.xue_hua_audio_android.FlutterError
import com.xuehua.xue_hua_audio_android.bridge.AudioDeviceCatalog
import com.xuehua.xue_hua_audio_android.bridge.CallbackAwaiter
import com.xuehua.xue_hua_audio_android.player.PlayerInstance
import io.flutter.embedding.engine.plugins.FlutterPlugin
import io.flutter.plugin.common.BinaryMessenger

/**
 * Playback host API backed by [PlayerInstance]s (Media3 ExoPlayer).
 * 基于 [PlayerInstance]（Media3 ExoPlayer）的播放 Host API 实现。
 */
internal class PlayerHostApiHandler(
    private val context: Context,
    private val messenger: BinaryMessenger,
    private val flutterAssets: FlutterPlugin.FlutterAssets,
    private val deviceCatalog: AudioDeviceCatalog,
) : AudioPlayerHostApi {

    private val players = mutableMapOf<Long, PlayerInstance>()
    private var nextPlayerId = 1L

    private fun playerOf(id: Long): PlayerInstance =
        players[id] ?: throw FlutterError("instanceNotFound", "No player with id $id", null)

    override fun createPlayer(): Long {
        val id = nextPlayerId++
        players[id] = PlayerInstance(context, messenger, flutterAssets, id)
        return id
    }

    override suspend fun setSource(playerId: Long, source: AudioSourceMessage): Long? {
        val player = playerOf(playerId)
        return CallbackAwaiter.awaitResult { callback ->
            player.setSource(source.type, source.uri, source.headers, callback)
        }
    }

    override fun play(playerId: Long) = playerOf(playerId).play()

    override fun pause(playerId: Long) = playerOf(playerId).pause()

    override fun stop(playerId: Long) = playerOf(playerId).stop()

    override suspend fun seekTo(playerId: Long, positionMs: Long) {
        val player = playerOf(playerId)
        CallbackAwaiter.awaitResult { callback -> player.seekTo(positionMs, callback) }
    }

    override fun setVolume(playerId: Long, volume: Double) =
        playerOf(playerId).setVolume(volume)

    override fun setSpeed(playerId: Long, speed: Double) =
        playerOf(playerId).setSpeed(speed)

    override fun setLooping(playerId: Long, looping: Boolean) =
        playerOf(playerId).setLooping(looping)

    override fun getPosition(playerId: Long): Long = playerOf(playerId).position()

    override fun getDuration(playerId: Long): Long? = playerOf(playerId).duration()

    override suspend fun listOutputDevices(): List<AudioDeviceMessage> =
        deviceCatalog.listDevices(AudioManager.GET_DEVICES_OUTPUTS)

    override suspend fun getOutputDevice(playerId: Long): AudioDeviceMessage? {
        val deviceId = playerOf(playerId).outputDeviceId()
        return deviceId?.let { deviceCatalog.deviceById(AudioManager.GET_DEVICES_OUTPUTS, it) }
    }

    override suspend fun setOutputDevice(playerId: Long, deviceId: String?) {
        playerOf(playerId).setOutputDevice(deviceId)
    }

    override fun disposePlayer(playerId: Long) {
        players.remove(playerId)?.dispose()
    }

    /** Releases all active player instances. / 释放全部活跃播放器实例。 */
    fun disposeAll() {
        players.values.forEach(PlayerInstance::dispose)
        players.clear()
    }
}
