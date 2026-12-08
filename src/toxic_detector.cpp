#include "toxic_detector.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace godot {

static std::string normalize_text(const String &input) {
    CharString utf8 = input.to_lower().utf8();
    std::string out;
    out.reserve(utf8.length());

    for (int i = 0; i < utf8.length(); ++i) {
        unsigned char c = static_cast<unsigned char>(utf8[i]);
        if (c >= 'a' && c <= 'z') {
            out.push_back(static_cast<char>(c));
        } else if (c >= '0' && c <= '9') {
            // Common leetspeak substitutions. This is intentionally simple;
            // more advanced Unicode/confusable handling needs dedicated tests.
            switch (c) {
                case '0': out.push_back('o'); break;
                case '1': out.push_back('i'); break;
                case '3': out.push_back('e'); break;
                case '4': out.push_back('a'); break;
                case '5': out.push_back('s'); break;
                case '7': out.push_back('t'); break;
                default: out.push_back(static_cast<char>(c)); break;
            }
        } else {
            // Ignore punctuation, whitespace and masking symbols so that
            // "f**k", "f.u.c.k" and "f u c k" normalize consistently.
        }
    }
    return out;
}

static bool contains_any(const std::string &text, const std::vector<std::string> &terms) {
    for (const std::string &term : terms) {
        if (!term.empty() && text.find(term) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void ToxicDetector::_bind_methods() {
    ClassDB::bind_method(D_METHOD("load_model", "model_path"), &ToxicDetector::load_model);
    ClassDB::bind_method(D_METHOD("unload_model"), &ToxicDetector::unload_model);
    ClassDB::bind_method(D_METHOD("is_model_loaded"), &ToxicDetector::is_model_loaded);
    ClassDB::bind_method(D_METHOD("analyze", "text"), &ToxicDetector::analyze);
}

Error ToxicDetector::load_model(const String &p_model_path) {
    model_path = p_model_path;
    model_loaded = false;

    // ONNX Runtime is not linked in this starter milestone. Returning a clear
    // error prevents callers from believing neural inference is active.
    UtilityFunctions::push_warning(
        "ToxicDetector: ONNX Runtime inference is not enabled in this build. "
        "Rule-based analyze() remains available.");
    return ERR_UNAVAILABLE;
}

void ToxicDetector::unload_model() {
    model_loaded = false;
    model_path = String();
}

bool ToxicDetector::is_model_loaded() const {
    return model_loaded;
}

Dictionary ToxicDetector::analyze(const String &p_text) const {
    Dictionary result;
    const std::string normalized = normalize_text(p_text);

    // Starter hard-block rules. This is a seed list, not a complete profanity
    // lexicon. Expand carefully and add regression tests before shipping.
    const std::vector<std::string> direct_profanity = {
        "fuck", "shit", "bitch", "asshole", "bastard", "motherfucker",
        "cunt", "dickhead"
    };
    const std::vector<std::string> abusive_phrases = {
        "fuckyou", "shutthefuckup", "go fuck yourself",
        "goawayanddie", "kill yourself"
    };

    bool blocked = contains_any(normalized, direct_profanity) ||
                   contains_any(normalized, abusive_phrases);

    String category = blocked ? String("profanity") : String("none");
    String reason = blocked
        ? String("Message contains a prohibited expression.")
        : String("No starter hard-block rule matched.");

    result["blocked"] = blocked;
    result["category"] = category;
    result["reason"] = reason;
    result["toxicity_score"] = blocked ? 1.0 : 0.0;
    result["model_used"] = false;
    result["model_loaded"] = model_loaded;
    return result;
}

} // namespace godot
