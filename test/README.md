# Tests

The first CI milestone compiles the native extension. Runtime tests should be
added once the GDExtension can be loaded by a Godot 4.5 test runner.

Minimum moderation regression cases:

- `f**k you` -> blocked
- `f.u.c.k you` -> blocked
- `I disagree with this interpretation` -> allowed
- `This passage describes violence` -> allowed
- Educational / quoted use cases -> manually reviewed for context

Do not treat a single keyword hit as proof of user intent in context-sensitive
categories. Keep deterministic profanity rules separate from model scores.


## Native tokenizer parity (0.4.2)

1. Download the model assets with `python tools/download_model.py`.
2. Generate fixtures with `python tools/generate_tokenizer_fixtures.py`.
3. Ensure the built GDExtension library is in the location declared by
   `godot/addons/toxic_detector/toxic_detector.gdextension`.
4. Run `godot --headless --path demo --script res://tests/tokenizer_parity.gd`.

The diagnostic compares the full 128-element input ID and attention-mask
arrays. It is expected that this test may expose differences in Unicode
normalization or token splitting; fix those differences before claiming parity.


## 0.4.5 — Automated native tokenizer parity audit

The manually dispatched workflow `.github/workflows/tokenizer-parity.yml`
downloads the model/tokenizer assets, generates reference fixtures with the
official Hugging Face tokenizer, builds the Linux GDExtension, and runs the
Godot test headlessly. It compares the complete 128-element `input_ids` and
`attention_mask` arrays for each fixture.

Run it from GitHub Actions using **Native Tokenizer Parity Audit → Run workflow**.
This audit is intentionally separate from the cross-platform build workflow:
it is a correctness test, not another platform compilation job.

A failure means native tokenization differs from the reference and must be
investigated; do not weaken or skip the comparison merely to obtain a green
build. A pass establishes parity only for the included fixture corpus, not for
all possible Unicode or adversarial inputs, and does not establish inference
score parity or on-device runtime behavior.
