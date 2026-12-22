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
- [x] Read and validate the model-provided seven-label output order\n- [x] Python reference smoke test for the published ONNX model/tokenizer contract
- [ ] Native GDExtension tokenizer parity and on-device inference verification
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

The Android workflow downloads the matching ONNX Runtime library from the official Android AAR for each ABI. The iOS workflow builds debug/release XCFrameworks for device ARM64 and simulator ARM64/x86_64. iOS runtime packaging and final application linking still need verification; see [`ios/README.md`](ios/README.md).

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

The native code now creates ONNX Runtime sessions and performs multi-label inference.
The model session validates its two int64 inputs and seven-logit output before use.
The Linux CI also runs a Python reference smoke test against the published model and
its official tokenizer. This does not yet prove that the native C++ tokenizer produces
identical token IDs or that inference works on physical Android/iOS devices. Remaining work:

1. Verify the exact model repository, license and immutable revision.
2. Inspect ONNX input/output names, dimensions, data types and label ordering.
3. Confirm tokenizer files, casing, truncation and special-token behavior.
4. Compare native C++ token IDs against the official tokenizer on a regression corpus.
5. Run the GDExtension itself in Godot and compare native scores against Python reference scores.
6. Package ONNX Runtime and model assets correctly for Android/iOS exports and test on devices.

Never assume that a model's filename or model-card description is enough to infer its
tensor contract.

## License

The source scaffold is provided under the MIT License. Third-party dependencies and
model assets retain their own licenses.


## 0.4.2 — Native tokenizer parity diagnostics

The native extension now exposes `debug_tokenize(text)` as a diagnostic API.
After `load_model()` succeeds, it returns the native `input_ids` and
`attention_mask` arrays without running ONNX inference. This makes it possible
to compare the C++ tokenizer directly with the official Hugging Face tokenizer.

Generate a reference corpus after downloading the model assets:

```bash
python tools/generate_tokenizer_fixtures.py
```

Copy/build the extension into the demo project, then run the Godot parity test:

```bash
godot --headless --path demo --script res://tests/tokenizer_parity.gd
```

The test reports the first mismatching text and exits with a failure code.
The corpus deliberately includes punctuation, mixed case, accented text,
non-Latin text, empty input, and truncation. A failure is useful evidence:
do not treat a successful native compile as proof of tokenizer parity.

`debug_tokenize()` is intended for development/testing. It exposes token IDs,
not user message content or model scores. Remove or restrict this diagnostic
surface before a production release if your application does not need it.

## One-click CI package

The `Build GDExtension` workflow now runs its iOS build jobs on `macos-15-intel` and
has a final `package-addon` job. Once all required platform jobs succeed, download
`toxic-detector-addon-complete.zip` from the workflow run's Artifacts section.
The ZIP contains the Godot `addons/toxic_detector` directory, the ONNX Runtime
libraries/frameworks produced by the jobs, and the model/tokenizer assets under
`models/`. Copy `addons/` and `models/` into the root of the Godot project.

The package job assembles CI outputs; it does not claim that every target has been
runtime-tested. In particular, test Android inference on the actual device and
complete the iOS static-library export integration before shipping.
