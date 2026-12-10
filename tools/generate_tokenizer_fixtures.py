#!/usr/bin/env python3
"""Generate native-tokenizer parity fixtures from the model's official tokenizer."""
from pathlib import Path
import json
from transformers import AutoTokenizer

ROOT = Path(__file__).resolve().parents[1]
MODEL_DIR = ROOT / "demo" / "models"
OUTPUT = ROOT / "demo" / "tests" / "tokenizer_fixtures.json"
MAX_LENGTH = 128

TEXTS = [
    "I respectfully disagree with your interpretation.",
    "YOU are completely useless!!!",
    "This lesson discusses violence in a historical context.",
    "Café naïve résumé — déjà vu.",
    "你好，世界！",
    "مرحبا بالعالم",
    "",
    "word " * 180,
]

def main() -> None:
    tokenizer = AutoTokenizer.from_pretrained(str(MODEL_DIR), use_fast=True)
    records = []
    for text in TEXTS:
        encoded = tokenizer(
            text,
            return_tensors=None,
            padding="max_length",
            truncation=True,
            max_length=MAX_LENGTH,
        )
        records.append({
            "text": text,
            "input_ids": encoded["input_ids"],
            "attention_mask": encoded["attention_mask"],
        })
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(json.dumps(records, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(records)} tokenizer fixtures to {OUTPUT}")

if __name__ == "__main__":
    main()
