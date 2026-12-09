#!/usr/bin/env python3
"""Download the published model assets into Godot's res://models directory."""
from pathlib import Path
from urllib.request import urlopen

REPO = "https://huggingface.co/bsgcasa/toxic-talking-detector/resolve/main/"
FILES = ("model_int8.onnx", "vocab.txt", "tokenizer.json", "tokenizer_config.json", "special_tokens_map.json", "label_order.json")
DEST = Path(__file__).resolve().parents[1] / "demo" / "models"
DEST.mkdir(parents=True, exist_ok=True)
for name in FILES:
    target = DEST / name
    print(f"Downloading {name} ...")
    with urlopen(REPO + name, timeout=90) as response, target.open("wb") as out:
        while True:
            chunk = response.read(1024 * 1024)
            if not chunk: break
            out.write(chunk)
    print(f"  saved {target} ({target.stat().st_size:,} bytes)")
print("Model files downloaded. Review model licensing and pin a repository revision before production release.")
