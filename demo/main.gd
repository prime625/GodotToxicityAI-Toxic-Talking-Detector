extends Control

func _ready() -> void:
    var detector := ToxicDetector.new()
    var examples := [
        "I disagree with your interpretation.",
        "f**k you",
        "This is a difficult passage about violence."
    ]

    for message in examples:
        var result: Dictionary = detector.analyze(message)
        print(message, " -> ", result)
