# iOS build status

The `ios-device` GitHub Actions job produces a Godot 4.5-compatible ARM64
static archive at `bin/ios/libtoxic_detector.ios.arm64.a`.

This is the first iOS compilation milestone, not yet a distributable iOS
runtime package. The archive is currently built with
`with_onnxruntime=0`, so it contains the native GDExtension and deterministic
rule fallback only. ONNX Runtime for iOS must be supplied as an iOS-compatible
static library/XCFramework and linked into the final archive before model
inference can be enabled on iOS.

The next iOS packaging step is to build device and simulator slices, combine
them into an XCFramework, and validate loading through the Godot 4.5 iOS export
pipeline. Android uses the separate four-ABI workflow and ONNX Runtime AAR.
