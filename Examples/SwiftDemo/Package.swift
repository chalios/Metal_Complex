// swift-tools-version:5.7
import PackageDescription

let package = Package(
    name: "MetalComplexDemo",
    platforms: [.macOS(.v11)],
    targets: [
        .executableTarget(
            name: "MetalComplexDemo",
            path: "Sources/MetalComplexDemo",
            // The shaders are shipped as plain text and compiled at runtime
            // (see GPU.loadShaderSource in main.swift), so they are copied
            // as-is instead of being compiled by the build system.
            resources: [.copy("Shaders")]
        )
    ]
)
