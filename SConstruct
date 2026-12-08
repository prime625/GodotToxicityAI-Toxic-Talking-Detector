#!/usr/bin/env python
import os
from pathlib import Path

platform = ARGUMENTS.get("platform", "linux")
target = ARGUMENTS.get("target", "template_debug")
arch = ARGUMENTS.get("arch", "x86_64")
ort_dir = Path(ARGUMENTS.get("onnxruntime_dir", "thirdparty/onnxruntime"))

if not Path("godot-cpp/SConstruct").exists():
    print("ERROR: godot-cpp submodule missing. Run git submodule update --init --recursive")
    Exit(1)

# First build/import the matching godot-cpp environment.
env = SConscript("godot-cpp/SConstruct")
env.Append(CPPPATH=["src"], CXXFLAGS=["-std=c++17"])

if ARGUMENTS.get("with_onnxruntime", "1") == "1":
    if platform == "android":
        ort_lib = ort_dir / "android" / "arm64-v8a"
        ort_include = ort_dir / "include"
    elif platform == "linux":
        ort_lib = ort_dir / "linux-x64" / "lib"
        ort_include = ort_dir / "include"
    else:
        print("ONNX Runtime packaging is not configured for platform: " + platform)
        Exit(1)
    if not (ort_include / "onnxruntime_cxx_api.h").exists():
        print("ONNX Runtime headers not found under " + str(ort_include))
        Exit(1)
    if not (ort_lib / "libonnxruntime.so").exists():
        print("ONNX Runtime shared library not found under " + str(ort_lib))
        Exit(1)
    env.Append(CPPPATH=[str(ort_include)], LIBPATH=[str(ort_lib)])
    env.Append(CPPDEFINES=["TOXIC_DETECTOR_WITH_ONNXRUNTIME"])
    env.Append(LIBS=["onnxruntime"])
    if platform == "linux":
        env.Append(LINKFLAGS=["-Wl,-rpath,$ORIGIN"])
else:
    print("Building without ONNX Runtime: rule-only fallback")

if platform == "windows": prefix, suffix = "", ".dll"
elif platform == "macos": prefix, suffix = "lib", ".dylib"
else: prefix, suffix = "lib", ".so"

out_dir = Path("bin") / platform
out_dir.mkdir(parents=True, exist_ok=True)
name = f"{prefix}toxic_detector.{platform}.{arch}{suffix}"
env.SharedLibrary(target=str(out_dir / name), source=["src/register_types.cpp", "src/toxic_detector.cpp"])
