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
