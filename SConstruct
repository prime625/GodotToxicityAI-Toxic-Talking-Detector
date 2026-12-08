#!/usr/bin/env python
import os
import subprocess
from pathlib import Path

platform = ARGUMENTS.get("platform", "linux")
target = ARGUMENTS.get("target", "template_debug")
arch = ARGUMENTS.get("arch", "x86_64")
ort_dir = Path(ARGUMENTS.get("onnxruntime_dir", "thirdparty/onnxruntime"))
with_onnxruntime = ARGUMENTS.get("with_onnxruntime", "1") == "1"
# Consume this project-specific option before invoking godot-cpp SCons.
ARGUMENTS.pop("with_onnxruntime", None)

# Fetch the Godot 4.5 C++ bindings automatically when the folder is absent.
# This removes the need for users to manually initialize a Git submodule.
godot_cpp_dir = Path("godot-cpp")
godot_cpp_sconstruct = godot_cpp_dir / "SConstruct"
godot_cpp_ref = os.environ.get("GODOT_CPP_REF", "godot-4.5-stable")

if not godot_cpp_sconstruct.exists():
    if godot_cpp_dir.exists() and any(godot_cpp_dir.iterdir()):
        print("ERROR: godot-cpp/ exists but is incomplete.")
        print("Remove the incomplete godot-cpp directory and run SCons again.")
        Exit(1)

    print("godot-cpp is missing; downloading the Godot 4.5 bindings automatically...")
    clone_result = subprocess.run(
        [
            "git", "clone", "--depth", "1",
            "--branch", godot_cpp_ref,
            "https://github.com/godotengine/godot-cpp.git",
            str(godot_cpp_dir),
        ],
        check=False,
    )
    if clone_result.returncode != 0 or not godot_cpp_sconstruct.exists():
        print("ERROR: automatic godot-cpp download failed.")
        print("Check your internet connection and Git installation, then rerun SCons.")
        Exit(1)

# Ask godot-cpp to generate bindings for the Godot 4.5 GDExtension API.
env = SConscript(
    str(godot_cpp_sconstruct),
    {"api_version": "4.5"},
)
env.Append(CPPPATH=["src"], CXXFLAGS=["-std=c++17"])

if with_onnxruntime:
    if platform == "android":
        android_abi = {
            "arm64": "arm64-v8a",
            "arm32": "armeabi-v7a",
            "x86_64": "x86_64",
            "x86_32": "x86",
        }.get(arch)
        if not android_abi:
            print("Unsupported Android architecture: " + arch)
            Exit(1)
        ort_lib = ort_dir / "android" / android_abi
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
    ort_library = "libonnxruntime.dylib" if platform == "macos" else "libonnxruntime.so"
    if not (ort_lib / ort_library).exists():
        print("ONNX Runtime library not found: " + str(ort_lib / ort_library))
        Exit(1)

    env.Append(CPPPATH=[str(ort_include)], LIBPATH=[str(ort_lib)])
    env.Append(CPPDEFINES=["TOXIC_DETECTOR_WITH_ONNXRUNTIME"])
    env.Append(LIBS=["onnxruntime"])
    if platform == "linux":
        env.Append(LINKFLAGS=["-Wl,-rpath,$ORIGIN"])
else:
    print("Building without ONNX Runtime: rule-only fallback")

if platform == "windows":
    prefix, suffix = "", ".dll"
elif platform == "macos":
    prefix, suffix = "lib", ".dylib"
elif platform == "ios":
    prefix, suffix = "lib", ".a"
else:
    prefix, suffix = "lib", ".so"

out_dir = Path("bin") / platform
out_dir.mkdir(parents=True, exist_ok=True)
name = f"{prefix}toxic_detector.{platform}.{arch}{suffix}"
sources = ["src/register_types.cpp", "src/toxic_detector.cpp"]
if platform == "ios":
    # Godot iOS extensions are packaged as static archives. ONNX Runtime is
    # deliberately disabled in this first iOS build; the archive validates
    # the GDExtension code and will be linked with the iOS ORT framework later.
    env.StaticLibrary(target=str(out_dir / name), source=sources)
else:
    env.SharedLibrary(target=str(out_dir / name), source=sources)
