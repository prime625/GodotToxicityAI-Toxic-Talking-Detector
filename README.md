# Godot Toxic Talking Detector

A reusable Godot 4.5 GDExtension scaffold for **offline text moderation** on mobile.
The first milestone includes a native GDExtension API and deterministic profanity /
abuse rules. ONNX Runtime integration is deliberately isolated behind a build flag;
the actual model, tokenizer, labels and their exact tensor contract must be verified
before enabling inference.

> This repository does not ship model weights or ONNX Runtime binaries. Obtain them
> from their respective official sources and follow their licenses.

## Current status

- [x] Godot 4.5 GDExtension class (`ToxicDetector`)
- [x] `load_model()`, `analyze()`, `unload_model()`, `is_model_loaded()`
- [x] Offline deterministic rule checks for direct profanity / abusive phrases
- [x] Basic obfuscation normalization (e.g. `f**k`, `f.u.c.k`, common leetspeak)
- [x] SCons build script and GDExtension manifest
- [x] GitHub Actions Linux build
- [x] Android build matrix for `arm64-v8a`, `armeabi-v7a`, `x86_64`, and `x86`
- [x] iOS device ARM64 + universal simulator (ARM64/x86_64) XCFramework builds
- [x] Read and validate the model-provided seven-label output order\n- [ ] Verified ONNX Runtime inference and tokenizer/model I/O contract
- [ ] iOS ONNX Runtime linking, simulator slice, XCFramework, and device validation
- [ ] Android/iOS runtime packaging and device tests
- [ ] Full tokenizer implementation and multilingual support

The initial `load_model()` returns `ERR_UNAVAILABLE` when ONNX Runtime support
has not been compiled in. Rule-based moderation remains available without a model.

## Repository layout

```text
.
├── .github/workflows/build.yml
├── demo/
│   ├── project.godot
│   ├── main.tscn
│   └── main.gd
├── godot/
│   └── addons/toxic_detector/
│       ├── toxic_detector.gdextension
│       └── toxic_detector.gd
├── src/
│   ├── register_types.cpp
│   ├── register_types.h
│   ├── toxic_detector.cpp
│   └── toxic_detector.h
├── SConstruct
├── README.md
└── .gitmodules
```

## Requirements

- Godot 4.5
- Python 3
- SCons (`python -m pip install scons`)
- A C++17 compiler
- `godot-cpp` as a Git submodule
- For Android builds: Android SDK/NDK and the matching Godot Android toolchain setup

## Setup

Initialize the Godot C++ bindings:

```bash
git submodule add https://github.com/godotengine/godot-cpp.git godot-cpp
git submodule update --init --recursive
```

If you already committed `.gitmodules`, simply run:

```bash
git submodule update --init --recursive
```

Build a Linux editor/debug library:

```bash
scons platform=linux target=template_debug arch=x86_64
```

Build a Linux release library:

```bash
scons platform=linux target=template_release arch=x86_64
```

Build Android (run in an environment with Android SDK/NDK configured). Supported architecture values are `arm64`, `arm32`, `x86_64`, and `x86_32`:

```bash
scons platform=android target=template_release arch=arm64
scons platform=android target=template_release arch=arm32
scons platform=android target=template_release arch=x86_64
scons platform=android target=template_release arch=x86_32
```

The Android workflow downloads the matching ONNX Runtime library from the official Android AAR for each ABI. The iOS workflow builds debug/release XCFrameworks for device ARM64 and simulator ARM64/x86_64. iOS ONNX Runtime inference is still pending; see [`ios/README.md`](ios/README.md).

Artifacts are written to `bin/`. The `.gdextension` manifest expects these names.

## Godot usage

Copy `godot/addons/toxic_detector/` into your Godot project's `res://addons/`.
Copy the matching native library from `bin/` into the paths declared in
`toxic_detector.gdextension`, or update the manifest to match your packaging layout.

```gdscript
extends Node

var detector := ToxicDetector.new()

func _ready() -> void:
    # Rules work without ONNX Runtime.
    var result: Dictionary = detector.analyze("f**k you")
    print(result)
```

The extension returns a dictionary:

```gdscript
{
    "blocked": true,
    "category": "profanity",
    "reason": "Message contains a prohibited expression.",
    "toxicity_score": 1.0,
    "model_used": false
}
```

`toxicity_score` is a rule signal in this initial build, not an ONNX model probability.
Do not present it as a calibrated confidence score.

## Moderation policy

Initial hard-block examples include direct profanity, vulgar insults, threats and
targeted abusive phrases. This starter list is intentionally conservative and must
be reviewed against the app's community policy before release.

The normalizer handles common masking and punctuation tricks, but no text filter can
reliably catch every spelling variation. Add regression tests for every bypass found.

Context matters: biblical quotations, educational discussion, testimonies and
discussion of difficult subjects should not be blocked merely because they mention
violence, abuse or other sensitive topics. The current rule layer is phrase-based and
does not yet perform reliable quotation/context understanding. Review flagged text
where context is important.

## ONNX Runtime integration

The project is structured to add ONNX Runtime, but does not claim model inference is
already implemented. Before enabling it:

1. Verify the exact model repository, license and immutable revision.
2. Inspect ONNX input/output names, dimensions, data types and label ordering.
3. Confirm tokenizer files, casing, truncation and special-token behavior.
4. Add the matching ONNX Runtime headers and per-platform libraries.
5. Implement inference and test against known reference examples.
6. Package the model and tokenizer with the app, respecting their licenses.

Never assume that a model's filename or model-card description is enough to infer its
tensor contract.

## License

The source scaffold is provided under the MIT License. Third-party dependencies and
model assets retain their own licenses.
