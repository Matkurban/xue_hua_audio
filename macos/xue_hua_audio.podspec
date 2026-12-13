#
# macOS implementation of the xue_hua_audio plugin.
# xue_hua_audio 插件的 macOS 原生实现。
#
Pod::Spec.new do |s|
  s.name             = 'xue_hua_audio'
  s.version          = '3.1.0'
  s.summary          = 'macOS implementation of the xue_hua_audio plugin.'
  s.description      = <<-DESC
AVFoundation-based audio playback and microphone recording for the
xue_hua_audio Flutter plugin on macOS.
                       DESC
  s.homepage         = 'https://github.com/Matkurban/xue_hua_audio'
  s.license          = { :file => '../LICENSE' }
  s.author           = { 'Matkurban' => 'matkurban@example.com' }
  s.source           = { :path => '.' }
  s.source_files     = 'xue_hua_audio/Sources/xue_hua_audio/**/*.swift'

  s.platform         = :osx, '10.15'
  s.dependency 'FlutterMacOS'

  s.pod_target_xcconfig = { 'DEFINES_MODULE' => 'YES' }
  s.swift_version = '5.9'
  s.resource_bundles = {
    'xue_hua_audio_privacy' => [
      'xue_hua_audio/Sources/xue_hua_audio/PrivacyInfo.xcprivacy'
    ]
  }
end
