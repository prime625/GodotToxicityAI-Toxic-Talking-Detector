#ifndef TOXIC_DETECTOR_H
#define TOXIC_DETECTOR_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {

class ToxicDetector : public RefCounted {
    GDCLASS(ToxicDetector, RefCounted)

protected:
    static void _bind_methods();

private:
    bool model_loaded = false;
    String model_path;

public:
    Error load_model(const String &p_model_path);
    void unload_model();
    bool is_model_loaded() const;
    Dictionary analyze(const String &p_text) const;
};

} // namespace godot

#endif
