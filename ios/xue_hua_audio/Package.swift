// swift-tools-version: 5.9
// iOS implementation of the xue_hua_audio plugin.
// xue_hua_audio 插件的 iOS 原生实现。

import PackageDescription

let package = Package(
    name: "xue_hua_audio",
    platforms: [
        .iOS("13.0")
    ],
    products: [
        .library(name: "xue-hua-audio", targets: ["xue_hua_audio"])
    ],
    dependencies: [
        .package(name: "FlutterFramework", path: "../FlutterFramework")
    ],
    targets: [
        .target(
            name: "xue_hua_audio",
            dependencies: [
                .product(name: "FlutterFramework", package: "FlutterFramework")
            ],
            resources: [
                .process("PrivacyInfo.xcprivacy")
            ]
        )
    ]
)
