# iOS ONNX Runtime build status

This milestone adds Microsoft's ONNX Runtime v1.32.0 static iOS XCFramework
to CI and compiles the Godot extension with ONNX Runtime enabled for:

- iOS device arm64
- iOS Simulator arm64 + x86_64

The official ONNX Runtime build script creates the static framework from the
v1.32.0 source release.

Important: this milestone validates the framework build and compiles the
extension against its C++ API. The extension archive and ONNX Runtime static
framework remain separate artifacts. A subsequent packaging milestone must
link/merge the runtime into the final iOS application and verify real model
inference before iOS runtime support is considered complete.

Official build guide: https://onnxruntime.ai/docs/build/ios.html


## Packaging status

The current CI proves that the ONNX Runtime XCFramework can be built and that the
GDExtension source compiles against its headers. The extension XCFramework is
currently assembled from the GDExtension static archives alone. The ONNX Runtime
XCFramework is not merged into that archive and must be linked by the final Godot
iOS application/export template. Therefore a green CI build is not yet proof that
an exported iOS app can load the extension or execute inference.
