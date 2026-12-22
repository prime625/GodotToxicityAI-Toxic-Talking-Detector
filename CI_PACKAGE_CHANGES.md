# CI packaging changes

- iOS framework and extension jobs use `macos-15-intel`.
- The GDExtension manifest declares ONNX Runtime shared-library dependencies for Linux and Android ABIs.
- A final `package-addon` job downloads the platform build artifacts, assembles one Godot addon tree, downloads the model/tokenizer assets, and uploads `toxic-detector-addon-complete.zip`.
- The single ZIP includes `addons/toxic_detector/`, `models/`, install notes, project README, and license.

The unified ZIP is produced by GitHub Actions after all required build jobs pass. The source archive itself cannot contain compiled binaries that have not yet been built by the workflow.
