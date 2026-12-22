#ifndef TOXIC_DETECTOR_H
#define TOXIC_DETECTOR_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <memory>
#include <unordered_map>
#include <vector>

#ifdef TOXIC_DETECTOR_WITH_ONNXRUNTIME
#include <onnxruntime_cxx_api.h>
#endif

namespace godot {

class ToxicDetector : public RefCounted {
    GDCLASS(ToxicDetector, RefCounted)

protected:
    static void _bind_methods();

private:
    bool model_loaded = false;
    bool fail_closed = false;
    float toxicity_threshold = 0.90f;
    float severe_toxicity_threshold = 0.65f;
    float obscene_threshold = 0.85f;
    float threat_threshold = 0.70f;
    float insult_threshold = 0.80f;
    float identity_attack_threshold = 0.70f;
    float sexual_explicit_threshold = 0.85f;
    std::unordered_map<std::string, int64_t> vocab;
    std::vector<String> model_labels;

#ifdef TOXIC_DETECTOR_WITH_ONNXRUNTIME
    std::unique_ptr<Ort::Env> ort_env;
    std::unique_ptr<Ort::Session> session;
    std::unique_ptr<Ort::SessionOptions> session_options;
#endif

    std::vector<int64_t> tokenize_to_ids(const String &text, std::vector<int64_t> &attention_mask) const;
    Dictionary rule_result(const String &text) const;

public:
    Error load_model(const String &model_path, const String &vocab_path = String(), const String &label_order_path = String());
    void unload_model();
    bool is_model_loaded() const;
    void set_fail_closed(bool enabled);
    bool is_fail_closed() const;
    Dictionary debug_tokenize(const String &text) const;
    Dictionary analyze(const String &text) const;
    void set_thresholds(const Dictionary &thresholds);
    Dictionary get_thresholds() const;
};

} // namespace godot
#endif
