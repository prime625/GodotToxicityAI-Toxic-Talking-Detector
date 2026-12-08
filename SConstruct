#!/usr/bin/env python
import os
from pathlib import Path

platform = ARGUMENTS.get("platform", "linux")
target = ARGUMENTS.get("target", "template_debug")
arch = ARGUMENTS.get("arch", "x86_64")

godot_cpp_path = Path(ARGUMENTS.get("godot_cpp", "godot-cpp"))
if not (godot_cpp_path / "SConstruct").exists():
    print("ERROR: godot-cpp not found. Run: git submodule update --init --recursive")
    Exit(1)

# godot-cpp's SConstruct configures the compiler, platform flags and bindings.
env = SConscript(
    str(godot_cpp_path / "SConstruct"),
    platform=platform,
    target=target,
    arch=arch,
)

env.Append(CPPPATH=["src"])
env.Append(CXXFLAGS=["-std=c++17"])
env.Append(CPPDEFINES=["TOXIC_DETECTOR_GDEXTENSION"])

if platform == "windows":
    suffix, prefix = ".dll", ""
elif platform == "macos":
    suffix, prefix = ".dylib", "lib"
else:
    suffix, prefix = ".so", "lib"

out_dir = Path("bin") / platform
out_dir.mkdir(parents=True, exist_ok=True)
library_name = f"{prefix}toxic_detector.{platform}.{arch}{suffix}"

env.SharedLibrary(
    target=str(out_dir / library_name),
    source=[
        "src/register_types.cpp",
        "src/toxic_detector.cpp",
    ],
)
