package com.xuehua.xue_hua_audio_android

import android.Manifest
import android.app.Activity
import android.content.Context
import android.content.pm.PackageManager
import com.xuehua.xue_hua_audio_android.bridge.AudioDeviceCatalog
import com.xuehua.xue_hua_audio_android.handlers.PlayerHostApiHandler
import com.xuehua.xue_hua_audio_android.handlers.RecorderHostApiHandler
import io.flutter.embedding.engine.plugins.FlutterPlugin
import io.flutter.embedding.engine.plugins.activity.ActivityAware
import io.flutter.embedding.engine.plugins.activity.ActivityPluginBinding
import io.flutter.plugin.common.PluginRegistry

private const val PERMISSION_REQUEST_CODE = 0x58AD

/**
 * Entry point of the Android implementation: registers the Pigeon host
 * APIs and manages the microphone permission flow.
 *
 * Android 实现入口：注册 Pigeon Host API，并管理麦克风权限申请流程。
 */
class XueHuaAudioAndroidPlugin :
    FlutterPlugin, ActivityAware, PluginRegistry.RequestPermissionsResultListener {

    private lateinit var context: Context
    private var activityBinding: ActivityPluginBinding? = null
    private val pendingPermissionCallbacks = mutableListOf<(Result<Boolean>) -> Unit>()

    private var playerHandler: PlayerHostApiHandler? = null
    private var recorderHandler: RecorderHostApiHandler? = null

    // -- FlutterPlugin ------------------------------------------------------

    override fun onAttachedToEngine(binding: FlutterPlugin.FlutterPluginBinding) {
        context = binding.applicationContext
        val deviceCatalog = AudioDeviceCatalog(context)
        val playerApi =
            PlayerHostApiHandler(
                context = context,
                messenger = binding.binaryMessenger,
                flutterAssets = binding.flutterAssets,
                deviceCatalog = deviceCatalog,
            )
        val recorderApi =
            RecorderHostApiHandler(
                context = context,
                messenger = binding.binaryMessenger,
                deviceCatalog = deviceCatalog,
                requestPermission = ::requestRecordPermission,
            )
        playerHandler = playerApi
        recorderHandler = recorderApi
        AudioPlayerHostApi.setUp(binding.binaryMessenger, playerApi)
        AudioRecorderHostApi.setUp(binding.binaryMessenger, recorderApi)
    }

    override fun onDetachedFromEngine(binding: FlutterPlugin.FlutterPluginBinding) {
        AudioPlayerHostApi.setUp(binding.binaryMessenger, null)
        AudioRecorderHostApi.setUp(binding.binaryMessenger, null)
        cancelPendingPermissions()
        playerHandler?.disposeAll()
        playerHandler = null
        recorderHandler?.disposeAll()
        recorderHandler = null
    }

    // -- ActivityAware (needed for the permission dialog / 权限弹窗所需) -----

    override fun onAttachedToActivity(binding: ActivityPluginBinding) {
        activityBinding = binding
        binding.addRequestPermissionsResultListener(this)
    }

    private fun detachActivityBinding() {
        activityBinding?.removeRequestPermissionsResultListener(this)
        activityBinding = null
    }

    private fun cancelPendingPermissions() {
        if (pendingPermissionCallbacks.isEmpty()) return
        val pending = pendingPermissionCallbacks.toList()
        pendingPermissionCallbacks.clear()
        val granted =
            context.checkSelfPermission(Manifest.permission.RECORD_AUDIO) ==
                PackageManager.PERMISSION_GRANTED
        pending.forEach { it(Result.success(granted)) }
    }

    private fun requestRecordPermission(callback: (Result<Boolean>) -> Unit) {
        if (context.checkSelfPermission(Manifest.permission.RECORD_AUDIO) ==
            PackageManager.PERMISSION_GRANTED
        ) {
            callback(Result.success(true))
            return
        }
        val activity: Activity? = activityBinding?.activity
        if (activity == null) {
            callback(Result.success(false))
            return
        }
        pendingPermissionCallbacks.add(callback)
        if (pendingPermissionCallbacks.size == 1) {
            activity.requestPermissions(
                arrayOf(Manifest.permission.RECORD_AUDIO), PERMISSION_REQUEST_CODE
            )
        }
    }

    override fun onDetachedFromActivityForConfigChanges() = detachActivityBinding()

    override fun onReattachedToActivityForConfigChanges(binding: ActivityPluginBinding) =
        onAttachedToActivity(binding)

    override fun onDetachedFromActivity() {
        detachActivityBinding()
        cancelPendingPermissions()
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray,
    ): Boolean {
        if (requestCode != PERMISSION_REQUEST_CODE) return false
        val granted =
            grantResults.isNotEmpty() && grantResults[0] == PackageManager.PERMISSION_GRANTED
        val pending = pendingPermissionCallbacks.toList()
        pendingPermissionCallbacks.clear()
        pending.forEach { it(Result.success(granted)) }
        return true
    }
}
