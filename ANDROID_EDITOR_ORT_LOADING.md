# Android Editor ONNX Runtime loading fix

The Android Editor loads a project GDExtension from an internal temporary cache. A
`[dependencies]` entry in a `.gdextension` manifest is export metadata; it does not
guarantee that a separate project-side `libonnxruntime.so` is preloaded into the
Android Editor process. The previous extension had a direct ELF dependency on
`libonnxruntime.so`, so Android's linker stopped at load time with:

```text
cannot locate symbol \"OrtGetApiBase\" referenced by libtoxic_detector.android.arm64.so
```

This revision changes Android linking as follows:

- The Android extension is compiled without a `DT_NEEDED` dependency on ORT.
- The extension provides a local `OrtGetApiBase` forwarding shim.
- Before creating `Ort::Env` or `Ort::SessionOptions`, it tries `dlopen(\"libonnxruntime.so\")`.
- If the runtime is not in the Android app's native-library namespace (the Android
  Editor case), it copies the matching ABI library from `res://addons/toxic_detector/bin/android/<abi>/`
  to `user://`, marks the copied library read-only for Android 14+ dynamic-code-loading
  rules, and loads it from app-private storage.
- The `.gdextension` Android `[dependencies]` entries remain so exported Android
  builds continue to package the native runtime library.

The Android CI job now checks that the built extension has no unresolved
`OrtGetApiBase` symbol and no direct `DT_NEEDED` entry for `libonnxruntime.so`.

After updating the repository, rerun GitHub Actions and install the newly generated
`toxic-detector-addon-complete` artifact. Do not reuse the previous compiled addon
binaries; they still contain the old direct ELF dependency. Restart the Godot Android
Editor after replacing the addon so its cached native library is refreshed.

This fix addresses the specific dynamic-loader failure. Runtime inference still needs
to be validated on the target Android device after the new CI artifact is installed.

When the fallback succeeds, the Godot log should contain:

```text
ToxicDetector: Android ONNX Runtime loaded successfully.
```
