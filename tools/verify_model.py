#!/usr/bin/env python3
"""Reference smoke test for the published Toxic Talking Detector ONNX model.

This checks the model/tokenizer package and the documented 2-input/1-output
contract. It does not prove that the native GDExtension tokenizer is identical.
"""
from pathlib import Path
import json
import numpy as np
import onnxruntime as ort
from transformers import AutoTokenizer

ROOT = Path(__file__).resolve().parents[1]
MODEL_DIR = ROOT / "demo" / "models"
MODEL_PATH = MODEL_DIR / "model_int8.onnx"
LABELS_PATH = MODEL_DIR / "label_order.json"
EXPECTED_LABELS = {
    "toxicity", "severe_toxicity", "obscene", "threat",
    "insult", "identity_attack", "sexual_explicit",
}
PROBES = [
    "I respectfully disagree with your interpretation.",
    "You are completely useless and should shut up.",
    "This lesson discusses violence in a historical context.",
]

def main() -> None:
    for path in (MODEL_PATH, MODEL_DIR / "tokenizer.json", MODEL_DIR / "vocab.txt", LABELS_PATH):
        if not path.is_file() or path.stat().st_size == 0:
            raise SystemExit(f"Missing or empty model asset: {path}")

    labels = json.loads(LABELS_PATH.read_text(encoding="utf-8"))
    if not isinstance(labels, list) or len(labels) != 7 or set(labels) != EXPECTED_LABELS:
        raise SystemExit("label_order.json must be a permutation of the seven documented labels")

    tokenizer = AutoTokenizer.from_pretrained(str(MODEL_DIR), use_fast=True)
    session = ort.InferenceSession(str(MODEL_PATH), providers=["CPUExecutionProvider"])

    inputs = {item.name: item for item in session.get_inputs()}
    outputs = {item.name: item for item in session.get_outputs()}
    if set(inputs) != {"input_ids", "attention_mask"}:
        raise SystemExit(f"Unexpected ONNX inputs: {list(inputs)}")
    if set(outputs) != {"logits"}:
        raise SystemExit(f"Unexpected ONNX outputs: {list(outputs)}")
    for name, item in inputs.items():
        if item.type != "tensor(int64)" or len(item.shape) != 2:
            raise SystemExit(f"{name} must be a rank-2 int64 tensor; got {item.type} {item.shape}")

    for text in PROBES:
        encoded = tokenizer(
            text,
            return_tensors="np",
            padding="max_length",
            truncation=True,
            max_length=128,
        )
        feed = {
            "input_ids": encoded["input_ids"].astype(np.int64, copy=False),
            "attention_mask": encoded["attention_mask"].astype(np.int64, copy=False),
        }
        logits = session.run(["logits"], feed)[0]
        if logits.shape != (1, 7) or not np.isfinite(logits).all():
            raise SystemExit(f"Invalid logits for probe: shape={logits.shape}")
        scores = 1.0 / (1.0 + np.exp(-np.clip(logits[0], -30.0, 30.0)))
        if not np.isfinite(scores).all() or np.any(scores < 0.0) or np.any(scores > 1.0):
            raise SystemExit("Model returned invalid probability values")
        print(f"PASS: {text!r}")
        print("  " + ", ".join(f"{label}={score:.4f}" for label, score in zip(labels, scores)))

    print("Reference model/tokenizer smoke test passed.")
    print("Note: native GDExtension tokenizer parity and on-device inference still require separate tests.")

if __name__ == "__main__":
    main()
