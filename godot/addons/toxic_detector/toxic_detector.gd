@tool
extends RefCounted
class_name ToxicDetectorFacade

## Thin GDScript helper. The native ToxicDetector class is registered by the
## GDExtension and can also be instantiated directly.
static func create_detector() -> ToxicDetector:
    return ToxicDetector.new()
