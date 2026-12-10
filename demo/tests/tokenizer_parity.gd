extends SceneTree

const MODEL_PATH := "res://models/model_int8.onnx"
const VOCAB_PATH := "res://models/vocab.txt"
const LABELS_PATH := "res://models/label_order.json"
const FIXTURE_PATH := "res://tests/tokenizer_fixtures.json"

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var extension_path := "res://addons/toxic_detector/toxic_detector.gdextension"
    var extension_status: int = GDExtensionManager.load_extension(extension_path)
    if extension_status != OK:
        _fail("Could not load GDExtension %s (Error %d)" % [extension_path, extension_status])
        return

    var fixture_file := FileAccess.open(FIXTURE_PATH, FileAccess.READ)
    if fixture_file == null:
        _fail("Cannot open tokenizer fixtures: " + FIXTURE_PATH)
        return

    var parsed: Variant = JSON.parse_string(fixture_file.get_as_text())
    if not parsed is Array:
        _fail("Tokenizer fixture file must contain a JSON array.")
        return

    # Resolve the GDExtension class dynamically: GDScript parses this script
    # before the runtime extension class is available to the static analyzer.
    var detector: Object = ClassDB.instantiate("ToxicDetector")
    if detector == null:
        _fail("ToxicDetector class is not registered after loading the GDExtension.")
        return
    var load_error: int = detector.load_model(MODEL_PATH, VOCAB_PATH, LABELS_PATH)
    if load_error != OK:
        _fail("load_model failed with Error code %d" % load_error)
        return

    for index in range(parsed.size()):
        var fixture: Dictionary = parsed[index]
        var actual: Dictionary = detector.debug_tokenize(str(fixture["text"]))
        if not actual.has("input_ids") or not actual.has("attention_mask"):
            _fail("Native tokenizer returned an incomplete result at fixture %d." % index)
            return
        if not bool(actual.get("tokenizer_ready", false)):
            _fail("Native tokenizer is not ready.")
            return
        if actual["input_ids"] != fixture["input_ids"]:
            _fail("input_ids mismatch at fixture %d: %s" % [index, str(fixture["text"])])
            return
        if actual["attention_mask"] != fixture["attention_mask"]:
            _fail("attention_mask mismatch at fixture %d: %s" % [index, str(fixture["text"])])
            return

    print("PASS: native tokenizer matches all %d reference fixtures." % parsed.size())
    print("This validates token IDs and attention masks only; it does not validate ONNX score parity.")
    quit(0)

func _fail(message: String) -> void:
    push_error("TOKENIZER PARITY FAILED: " + message)
    quit(1)
