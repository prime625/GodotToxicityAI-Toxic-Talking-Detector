# iOS build status

The iOS workflow builds Godot 4.5 GDExtension static libraries for:

- Physical iPhone/iPad devices: ARM64.
- iOS Simulator: universal ARM64 + x86_64.

Both `template_debug` and `template_release` are assembled into XCFrameworks:

- `libtoxic_detector.ios.template_debug.xcframework`
- `libtoxic_detector.ios.template_release.xcframework`

The `.gdextension` manifest contains matching `ios.debug` and `ios.release`
entries. Copy the generated XCFrameworks into
`res://addons/toxic_detector/bin/` in the consuming Godot project.

## Current inference status

This iOS milestone builds and packages the native GDExtension and its existing
rule-based moderation fallback. ONNX Runtime is intentionally disabled for iOS
in this build. The iOS ONNX Runtime package and final link integration are a
separate next step; do not treat `load_model()` as available on iOS yet.

The XCFramework build uses Godot's supported `ios_simulator=yes` SCons option.
The simulator slice is universal (ARM64 + x86_64); the device slice is ARM64.
