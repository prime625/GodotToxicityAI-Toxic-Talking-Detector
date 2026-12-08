extends Control

func _ready() -> void:
    var detector := ToxicDetector.new()
    var model_path := "res://models/model_int8.onnx"
    var vocab_path := "res://models/vocab.txt"

    var load_error: int = detector.load_model(model_path, vocab_path)
    if load_error != OK:
        push_warning("ONNX model did not load (error %s). Rule-only moderation remains active." % load_error)

    var examples := [
        "I disagree with your interpretation.",
        "f**k you",
        "This passage discusses violence in an educational context."
    ]
    for message in examples:
        print(message, " -> ", detector.analyze(message))
