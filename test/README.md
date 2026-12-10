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
