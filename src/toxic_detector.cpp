#include "toxic_detector.h"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <sstream>
#include <utility>
#include <string>

#if defined(TOXIC_DETECTOR_ANDROID_DYNAMIC_ORT)
#include <dlfcn.h>
#include <mutex>
#include <sys/stat.h>
#endif


#if defined(TOXIC_DETECTOR_ANDROID_DYNAMIC_ORT)
// Android's Godot Editor loads a GDExtension from its private dynamic-library
// cache. Its .gdextension [dependencies] entries are export metadata, not a
// guarantee that a sibling .so is preloaded in the editor process. Resolve
// OrtGetApiBase through an explicitly dlopen'ed ONNX Runtime library instead.
namespace {
using OrtGetApiBaseFunction = const OrtApiBase *(ORT_API_CALL *)(void);
void *g_ort_runtime_handle = nullptr;
OrtGetApiBaseFunction g_real_ort_get_api_base = nullptr;
std::mutex g_ort_runtime_mutex;
}

extern "C" ORT_EXPORT const OrtApiBase *ORT_API_CALL OrtGetApiBase(void) {
    return g_real_ort_get_api_base ? g_real_ort_get_api_base() : nullptr;
}
#endif

namespace godot {

static const int64_t MAX_TOKENS = 128;
static const char *EXPECTED_LABELS[7] = {
    "toxicity", "severe_toxicity", "obscene", "threat",
    "insult", "identity_attack", "sexual_explicit"
};

static std::string to_std(const String &s) {
    CharString c = s.utf8();
    return std::string(c.get_data(), static_cast<size_t>(c.length()));
}

static String from_std(const std::string &s) {
    return String::utf8(s.c_str());
}


#if defined(TOXIC_DETECTOR_ANDROID_DYNAMIC_ORT)
static String get_android_ort_resource_path() {
#if defined(__aarch64__)
    return "res://addons/toxic_detector/bin/android/arm64-v8a/libonnxruntime.so";
#elif defined(__arm__)
    return "res://addons/toxic_detector/bin/android/armeabi-v7a/libonnxruntime.so";
#elif defined(__x86_64__)
    return "res://addons/toxic_detector/bin/android/x86_64/libonnxruntime.so";
#elif defined(__i386__)
    return "res://addons/toxic_detector/bin/android/x86/libonnxruntime.so";
#else
    return String();
#endif
}

static bool ensure_android_onnxruntime_loaded() {
    std::lock_guard<std::mutex> lock(g_ort_runtime_mutex);
    if (g_real_ort_get_api_base != nullptr) {
        return true;
    }

    // In an exported Android APK the runtime may already be discoverable in
    // the app's native-library namespace. Try that first.
    if (g_ort_runtime_handle == nullptr) {
        g_ort_runtime_handle = dlopen("libonnxruntime.so", RTLD_NOW | RTLD_LOCAL);
    }

    // The Android Editor runs projects from shared storage and copies the
    // extension itself into its private cache. Copy the ORT .so from res:// to
    // user:// as well, then load it from app-private storage (shared storage
    // may be mounted noexec on Android).
    if (g_ort_runtime_handle == nullptr) {
        const String resource_path = get_android_ort_resource_path();
        if (resource_path.is_empty()) {
            UtilityFunctions::push_error("ToxicDetector: unsupported Android ABI for ONNX Runtime.");
            return false;
        }

        Ref<FileAccess> source = FileAccess::open(resource_path, FileAccess::READ);
        if (source.is_null()) {
            UtilityFunctions::push_error("ToxicDetector: cannot open Android ONNX Runtime library: ", resource_path);
            return false;
        }
        PackedByteArray library_bytes = source->get_buffer(source->get_length());
        if (library_bytes.is_empty()) {
            UtilityFunctions::push_error("ToxicDetector: Android ONNX Runtime library is empty: ", resource_path);
            return false;
        }

        const String cache_path = "user://toxic_detector_onnxruntime.so";
        const String absolute_path = ProjectSettings::get_singleton()->globalize_path(cache_path);
        const CharString absolute_utf8 = absolute_path.utf8();

        // Android 14+ can reject dynamically loaded code if the file remains
        // writable. Make an existing cached copy writable before replacing it.
        chmod(absolute_utf8.get_data(), 0600);

        Ref<FileAccess> destination = FileAccess::open(cache_path, FileAccess::WRITE);
        if (destination.is_null()) {
            UtilityFunctions::push_error("ToxicDetector: cannot create private ONNX Runtime cache file: ", cache_path);
            return false;
        }
        destination->store_buffer(library_bytes);
        destination->flush();
        destination->close();

        // Mark the completed library read-only before dlopen, as required by
        // Android's newer dynamic-code-loading restrictions.
        if (chmod(absolute_utf8.get_data(), 0444) != 0) {
            UtilityFunctions::push_error("ToxicDetector: cannot mark cached ONNX Runtime library read-only: ", absolute_path);
            return false;
        }

        g_ort_runtime_handle = dlopen(absolute_utf8.get_data(), RTLD_NOW | RTLD_LOCAL);
    }

    if (g_ort_runtime_handle == nullptr) {
        const char *error = dlerror();
        UtilityFunctions::push_error(
            "ToxicDetector: dlopen failed for Android ONNX Runtime: ",
            error ? String::utf8(error) : String("unknown dynamic-loader error")
        );
        return false;
    }

    dlerror(); // Clear any previous loader error before resolving the entry point.
    void *symbol = dlsym(g_ort_runtime_handle, "OrtGetApiBase");
    const char *symbol_error = dlerror();
    if (symbol == nullptr || symbol_error != nullptr) {
        UtilityFunctions::push_error(
            "ToxicDetector: Android ONNX Runtime does not export OrtGetApiBase: ",
            symbol_error ? String::utf8(symbol_error) : String("symbol not found")
        );
        return false;
    }

    g_real_ort_get_api_base = reinterpret_cast<OrtGetApiBaseFunction>(symbol);
    UtilityFunctions::print("ToxicDetector: Android ONNX Runtime loaded successfully.");
    return true;
}
#endif


template <typename TensorInfo>
static std::string describe_tensor(const TensorInfo &info) {
    std::ostringstream description;
    description << "element_type=" << static_cast<int>(info.GetElementType()) << ", shape=[";
    const auto shape = info.GetShape();
    for (size_t i = 0; i < shape.size(); ++i) {
        if (i) description << ", ";
        description << shape[i];
    }
    description << "]";
    return description.str();
}

static std::string lowercase_ascii(std::string s) {
    for (char &c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 128) c = static_cast<char>(std::tolower(u));
    }
    return s;
}

// The normalizer preserves spaces between words while removing common masking
// punctuation. It also folds common leetspeak. It is intentionally not a claim
// of complete Unicode-confusable or adversarial-text coverage.
static std::string normalize_for_rules(const String &input) {
    std::string s = lowercase_ascii(to_std(input));
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isspace(u)) {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            continue;
        }
        if (u >= '0' && u <= '9') {
            switch (c) {
                case '0': c='o'; break; case '1': c='i'; break;
                case '3': c='e'; break; case '4': c='a'; break;
                case '5': c='s'; break; case '7': c='t'; break;
                default: break;
            }
            out.push_back(c);
        } else if ((u >= 'a' && u <= 'z')) {
            out.push_back(c);
        } else if (c == '*' || c == '.' || c == '_' || c == '-' || c == '\\' || c == '/') {
            // Treat masking/punctuation inside a word as separators of zero width.
            continue;
        } else {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
        }
    }
    // Common masked spelling f**k -> fk: restore the well-known form.
    // This exact compact pattern is intentionally narrow to avoid guessing missing letters.
    size_t pos = 0;
    while ((pos = out.find("fk", pos)) != std::string::npos) {
        out.replace(pos, 2, "fuck");
        pos += 4;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

static bool has_word_or_phrase(const std::string &text, const std::string &phrase) {
    const std::string padded = " " + text + " ";
    return padded.find(" " + phrase + " ") != std::string::npos;
}

static bool has_any(const std::string &text, const std::vector<std::string> &terms) {
    for (const auto &term : terms) if (has_word_or_phrase(text, term)) return true;
    return false;
}

void ToxicDetector::_bind_methods() {
    ClassDB::bind_method(
        D_METHOD("load_model", "model_path", "vocab_path", "label_order_path"),
        &ToxicDetector::load_model,
        DEFVAL(String()),
        DEFVAL(String())
    );
    ClassDB::bind_method(D_METHOD("unload_model"), &ToxicDetector::unload_model);
    ClassDB::bind_method(D_METHOD("is_model_loaded"), &ToxicDetector::is_model_loaded);
    ClassDB::bind_method(D_METHOD("analyze", "text"), &ToxicDetector::analyze);
    ClassDB::bind_method(D_METHOD("set_thresholds", "thresholds"), &ToxicDetector::set_thresholds);
    ClassDB::bind_method(D_METHOD("get_thresholds"), &ToxicDetector::get_thresholds);
    ClassDB::bind_method(D_METHOD("set_fail_closed", "enabled"), &ToxicDetector::set_fail_closed);
    ClassDB::bind_method(D_METHOD("is_fail_closed"), &ToxicDetector::is_fail_closed);
    ClassDB::bind_method(D_METHOD("debug_tokenize", "text"), &ToxicDetector::debug_tokenize);
}

std::vector<int64_t> ToxicDetector::tokenize_to_ids(const String &text, std::vector<int64_t> &mask) const {
    std::vector<int64_t> ids(static_cast<size_t>(MAX_TOKENS), 0);
    mask.assign(static_cast<size_t>(MAX_TOKENS), 0);
    if (vocab.empty()) return ids;

    auto lookup = [this](const std::string &token) -> int64_t {
        auto it = vocab.find(token);
        if (it == vocab.end()) {
            auto unk = vocab.find("[UNK]");
            return unk == vocab.end() ? 100 : unk->second;
        }
        return it->second;
    };

    const int64_t cls_id = lookup("[CLS]");
    const int64_t sep_id = lookup("[SEP]");
    const int64_t unk_id = lookup("[UNK]");
    size_t cursor = 0;
    ids[cursor] = cls_id; mask[cursor++] = 1;

    std::string raw = lowercase_ascii(to_std(text));
    std::vector<std::string> words;
    std::string current;
    for (unsigned char c : raw) {
        if (std::isalnum(c)) current.push_back(static_cast<char>(c));
        else if (c >= 128) { if (!current.empty()) { words.push_back(current); current.clear(); } }
        else {
            if (!current.empty()) { words.push_back(current); current.clear(); }
            if (std::ispunct(c)) words.emplace_back(1, static_cast<char>(c));
        }
    }
    if (!current.empty()) words.push_back(current);

    for (const std::string &word : words) {
        if (cursor >= static_cast<size_t>(MAX_TOKENS - 1)) break;
        if (vocab.find(word) != vocab.end()) {
            ids[cursor] = lookup(word); mask[cursor++] = 1;
            continue;
        }
        // BERT WordPiece greedy longest-match-first; continuation pieces use ##.
        size_t start = 0;
        std::vector<int64_t> pieces;
        bool failed = false;
        while (start < word.size()) {
            size_t end = word.size();
            int64_t found_id = -1;
            while (end > start) {
                std::string piece = word.substr(start, end - start);
                if (start > 0) piece = "##" + piece;
                auto it = vocab.find(piece);
                if (it != vocab.end()) { found_id = it->second; break; }
                --end;
            }
            if (found_id < 0) { failed = true; break; }
            pieces.push_back(found_id);
            start = end;
        }
        if (failed) pieces.assign(1, unk_id);
        for (int64_t piece_id : pieces) {
            if (cursor >= static_cast<size_t>(MAX_TOKENS - 1)) break;
            ids[cursor] = piece_id; mask[cursor++] = 1;
        }
    }
    if (cursor < static_cast<size_t>(MAX_TOKENS)) { ids[cursor] = sep_id; mask[cursor] = 1; }
    return ids;
}

Dictionary ToxicDetector::rule_result(const String &text) const {
    const std::string normalized = normalize_for_rules(text);
    const std::vector<std::string> profanity = {
        "fuck", "shit", "bitch", "asshole", "bastard", "motherfucker",
        "cunt", "dickhead", "dick", "piss off"
    };
    const std::vector<std::string> abusive = {
        "fuck you", "shut the fuck up", "go fuck yourself", "kill yourself",
        "you are worthless", "you are disgusting"
    };
    const bool profanity_hit = has_any(normalized, profanity) || has_any(normalized, abusive);
    Dictionary result;
    result["blocked"] = profanity_hit;
    result["category"] = profanity_hit ? String("profanity_or_abuse") : String("none");
    result["reason"] = profanity_hit ? String("Message contains a prohibited expression.") : String("No hard-block rule matched.");
    result["toxicity_score"] = profanity_hit ? 1.0 : 0.0;
    result["model_used"] = false;
    result["model_loaded"] = model_loaded;
    result["fail_closed"] = fail_closed;
    result["scores"] = Dictionary();
    return result;
}

Error ToxicDetector::load_model(const String &model_path, const String &vocab_path, const String &label_order_path) {
    unload_model();
#ifndef TOXIC_DETECTOR_WITH_ONNXRUNTIME
    (void)model_path; (void)vocab_path;
    UtilityFunctions::push_error("ToxicDetector was built without ONNX Runtime. Rebuild with ONNXRUNTIME_DIR configured.");
    return ERR_UNAVAILABLE;
#else
    String actual_vocab_path = vocab_path;
    if (actual_vocab_path.is_empty()) actual_vocab_path = "res://models/vocab.txt";
    Ref<FileAccess> vocab_file = FileAccess::open(actual_vocab_path, FileAccess::READ);
    if (vocab_file.is_null()) {
        UtilityFunctions::push_error("ToxicDetector: cannot open vocab file: ", actual_vocab_path);
        return ERR_FILE_NOT_FOUND;
    }
    const String vocab_text = vocab_file->get_as_text();
    PackedStringArray lines = vocab_text.split("\n", false);
    vocab.clear();
    for (int64_t i = 0; i < lines.size(); ++i) {
        std::string token = to_std(lines[i]);
        if (!token.empty() && token.back() == '\r') token.pop_back();
        vocab[token] = i;
    }
    if (vocab.find("[CLS]") == vocab.end() || vocab.find("[SEP]") == vocab.end() || vocab.find("[UNK]") == vocab.end()) {
        vocab.clear();
        UtilityFunctions::push_error("ToxicDetector: vocab.txt is not a compatible BERT WordPiece vocabulary.");
        return ERR_INVALID_DATA;
    }

    // Never assume the ONNX output indices match a hard-coded label order.
    // Hugging Face publishes label_order.json alongside this model.
    String actual_label_path = label_order_path;
    if (actual_label_path.is_empty()) actual_label_path = "res://models/label_order.json";
    Ref<FileAccess> labels_file = FileAccess::open(actual_label_path, FileAccess::READ);
    if (labels_file.is_null()) {
        UtilityFunctions::push_error("ToxicDetector: cannot open label order file: ", actual_label_path);
        vocab.clear();
        return ERR_FILE_NOT_FOUND;
    }
    const Variant parsed_labels = JSON::parse_string(labels_file->get_as_text());
    if (parsed_labels.get_type() != Variant::ARRAY) {
        UtilityFunctions::push_error("ToxicDetector: label_order.json must contain a JSON array.");
        vocab.clear();
        return ERR_INVALID_DATA;
    }
    const Array labels_array = parsed_labels;
    if (labels_array.size() != 7) {
        UtilityFunctions::push_error("ToxicDetector: expected exactly seven model labels.");
        vocab.clear();
        return ERR_INVALID_DATA;
    }
    model_labels.clear();
    std::unordered_map<std::string, bool> seen_labels;
    for (int64_t i = 0; i < labels_array.size(); ++i) {
        if (labels_array[i].get_type() != Variant::STRING) {
            model_labels.clear();
            vocab.clear();
            UtilityFunctions::push_error("ToxicDetector: every model label must be a string.");
            return ERR_INVALID_DATA;
        }
        const String label = labels_array[i];
        const std::string label_utf8 = to_std(label);
        bool known = false;
        for (const char *expected : EXPECTED_LABELS) {
            if (label_utf8 == expected) { known = true; break; }
        }
        if (!known || seen_labels[label_utf8]) {
            model_labels.clear();
            vocab.clear();
            UtilityFunctions::push_error("ToxicDetector: label_order.json contains an unknown or duplicate label: ", label);
            return ERR_INVALID_DATA;
        }
        seen_labels[label_utf8] = true;
        model_labels.push_back(label);
    }

    Ref<FileAccess> model_file = FileAccess::open(model_path, FileAccess::READ);
    if (model_file.is_null()) {
        UtilityFunctions::push_error("ToxicDetector: cannot open ONNX model: ", model_path);
        vocab.clear();
        return ERR_FILE_NOT_FOUND;
    }
    PackedByteArray model_bytes = model_file->get_buffer(model_file->get_length());
    if (model_bytes.is_empty()) {
        vocab.clear();
        model_labels.clear();
        return ERR_INVALID_DATA;
    }

#if defined(TOXIC_DETECTOR_ANDROID_DYNAMIC_ORT)
    if (!ensure_android_onnxruntime_loaded()) {
        session.reset();
        session_options.reset();
        ort_env.reset();
        vocab.clear();
        model_labels.clear();
        return ERR_CANT_OPEN;
    }
#endif

    try {
        ort_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "GodotToxicDetector");
        session_options = std::make_unique<Ort::SessionOptions>();
        session_options->SetIntraOpNumThreads(2);
        session_options->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        session = std::make_unique<Ort::Session>(*ort_env, model_bytes.ptr(), static_cast<size_t>(model_bytes.size()), *session_options);

        // Print the real ONNX tensor contract before validation. This makes
        // model/export mismatches diagnosable without weakening runtime checks.
        Ort::AllocatorWithDefaultOptions name_allocator;
        const size_t input_count = session->GetInputCount();
        const size_t output_count = session->GetOutputCount();

        for (size_t i = 0; i < input_count; ++i) {
            auto input_name = session->GetInputNameAllocated(i, name_allocator);
            const auto info = session->GetInputTypeInfo(i).GetTensorTypeAndShapeInfo();
            const std::string message = "ToxicDetector model input[" + std::to_string(i) +
                "] name='" + input_name.get() + "', " + describe_tensor(info);
            UtilityFunctions::print(String::utf8(message.c_str()));
        }
        for (size_t i = 0; i < output_count; ++i) {
            auto output_name = session->GetOutputNameAllocated(i, name_allocator);
            const auto info = session->GetOutputTypeInfo(i).GetTensorTypeAndShapeInfo();
            const std::string message = "ToxicDetector model output[" + std::to_string(i) +
                "] name='" + output_name.get() + "', " + describe_tensor(info);
            UtilityFunctions::print(String::utf8(message.c_str()));
        }

        if (input_count != 2 || output_count != 1) {
            UtilityFunctions::push_error(
                "ToxicDetector: unsupported ONNX tensor count (inputs=",
                static_cast<int64_t>(input_count), ", outputs=",
                static_cast<int64_t>(output_count),
                "); expected two inputs and one output. See metadata above.");
            session.reset(); session_options.reset(); ort_env.reset(); vocab.clear(); model_labels.clear();
            return ERR_INVALID_DATA;
        }

        bool found_input_ids = false;
        bool found_attention_mask = false;
        for (size_t i = 0; i < input_count; ++i) {
            auto input_name = session->GetInputNameAllocated(i, name_allocator);
            const std::string name = input_name.get();
            found_input_ids = found_input_ids || name == "input_ids";
            found_attention_mask = found_attention_mask || name == "attention_mask";

            const auto info = session->GetInputTypeInfo(i).GetTensorTypeAndShapeInfo();
            const auto shape = info.GetShape();
            if ((name != "input_ids" && name != "attention_mask") ||
                info.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64 ||
                shape.size() != 2 ||
                (shape[0] > 0 && shape[0] != 1) ||
                (shape[1] > 0 && shape[1] != MAX_TOKENS)) {
                UtilityFunctions::push_error(
                    "ToxicDetector: incompatible ONNX input at index ",
                    static_cast<int64_t>(i),
                    ". Actual name/type/shape are printed above; expected int64 [1, 128] "
                    "or dynamic batch/sequence for input_ids and attention_mask.");
                session.reset(); session_options.reset(); ort_env.reset(); vocab.clear(); model_labels.clear();
                return ERR_INVALID_DATA;
            }
        }

        auto output_name = session->GetOutputNameAllocated(0, name_allocator);
        const std::string output_name_string = output_name.get();
        const auto output_info = session->GetOutputTypeInfo(0).GetTensorTypeAndShapeInfo();
        const auto output_shape = output_info.GetShape();
        if (!found_input_ids || !found_attention_mask ||
            output_name_string != "logits" ||
            output_info.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT ||
            output_shape.size() != 2 ||
            (output_shape[0] > 0 && output_shape[0] != 1) ||
            output_shape[1] != 7) {
            UtilityFunctions::push_error(
                "ToxicDetector: incompatible ONNX output. Actual metadata is printed above; "
                "expected float32 logits [1, 7] and the two documented inputs.");
            session.reset(); session_options.reset(); ort_env.reset(); vocab.clear(); model_labels.clear();
            return ERR_INVALID_DATA;
        }

        model_loaded = true;
        return OK;
    } catch (const Ort::Exception &e) {
        UtilityFunctions::push_error("ToxicDetector ONNX load failed: ", e.what());
        session.reset(); session_options.reset(); ort_env.reset(); vocab.clear();
        return ERR_CANT_OPEN;
    }
#endif
}

void ToxicDetector::unload_model() {
#ifdef TOXIC_DETECTOR_WITH_ONNXRUNTIME
    session.reset();
    session_options.reset();
    ort_env.reset();
#endif
    vocab.clear();
    model_labels.clear();
    model_loaded = false;
}

bool ToxicDetector::is_model_loaded() const { return model_loaded; }

void ToxicDetector::set_fail_closed(bool enabled) {
    fail_closed = enabled;
}

bool ToxicDetector::is_fail_closed() const {
    return fail_closed;
}


// Diagnostic API for tokenizer parity tests. This does not run ONNX inference.
Dictionary ToxicDetector::debug_tokenize(const String &text) const {
    Dictionary result;
    result["tokenizer_ready"] = !vocab.empty();
    Array ids_array;
    Array mask_array;
    if (vocab.empty()) {
        result["input_ids"] = ids_array;
        result["attention_mask"] = mask_array;
        return result;
    }
    std::vector<int64_t> mask;
    const std::vector<int64_t> ids = tokenize_to_ids(text, mask);
    for (int64_t value : ids) ids_array.append(value);
    for (int64_t value : mask) mask_array.append(value);
    result["input_ids"] = ids_array;
    result["attention_mask"] = mask_array;
    return result;
}

void ToxicDetector::set_thresholds(const Dictionary &t) {
    auto set = [&t](const char *key, float &value) {
        if (t.has(key)) value = std::clamp(static_cast<float>(t[key]), 0.0f, 1.0f);
    };
    set("toxicity", toxicity_threshold); set("severe_toxicity", severe_toxicity_threshold);
    set("obscene", obscene_threshold); set("threat", threat_threshold);
    set("insult", insult_threshold); set("identity_attack", identity_attack_threshold);
    set("sexual_explicit", sexual_explicit_threshold);
}

Dictionary ToxicDetector::get_thresholds() const {
    Dictionary d;
    d["toxicity"] = toxicity_threshold; d["severe_toxicity"] = severe_toxicity_threshold;
    d["obscene"] = obscene_threshold; d["threat"] = threat_threshold;
    d["insult"] = insult_threshold; d["identity_attack"] = identity_attack_threshold;
    d["sexual_explicit"] = sexual_explicit_threshold;
    return d;
}

Dictionary ToxicDetector::analyze(const String &text) const {
    Dictionary result = rule_result(text);
    if (bool(result["blocked"])) return result;
#ifndef TOXIC_DETECTOR_WITH_ONNXRUNTIME
    if (fail_closed) {
        result["blocked"] = true;
        result["category"] = String("model_unavailable");
        result["reason"] = String("Fail-closed mode: this build has no ONNX Runtime support.");
        result["model_used"] = false;
        result["model_loaded"] = false;
    }
    return result;
#else
    if (!model_loaded || !session) {
        if (fail_closed) {
            result["blocked"] = true;
            result["category"] = String("model_unavailable");
            result["reason"] = String("Fail-closed mode: the moderation model is not loaded.");
        }
        result["model_used"] = false;
        result["model_loaded"] = false;
        return result;
    }
    std::vector<int64_t> mask;
    std::vector<int64_t> ids = tokenize_to_ids(text, mask);
    const std::array<int64_t, 2> shape = {1, MAX_TOKENS};
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::Value input_ids = Ort::Value::CreateTensor<int64_t>(memory_info, ids.data(), ids.size(), shape.data(), shape.size());
    Ort::Value attention = Ort::Value::CreateTensor<int64_t>(memory_info, mask.data(), mask.size(), shape.data(), shape.size());
    const char *input_names[] = {"input_ids", "attention_mask"};
    const char *output_names[] = {"logits"};
    try {
        Ort::Value input_tensors[2] = {std::move(input_ids), std::move(attention)};
        auto outputs = session->Run(Ort::RunOptions{nullptr}, input_names, input_tensors, 2, output_names, 1);
        if (outputs.empty() || !outputs[0].IsTensor()) {
            result["inference_error"] = String("ONNX Runtime returned no tensor output.");
            if (fail_closed) {
                result["blocked"] = true;
                result["category"] = String("inference_error");
                result["reason"] = String("Fail-closed mode: ONNX inference did not return a tensor.");
            }
            return result;
        }
        auto info = outputs[0].GetTensorTypeAndShapeInfo();
        const auto output_shape = info.GetShape();
        if (info.GetElementCount() != 7 ||
            info.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT ||
            output_shape.size() != 2 ||
            output_shape[1] != 7) {
            result["inference_error"] = String("ONNX output shape/type does not match float32 [1, 7] logits.");
            if (fail_closed) {
                result["blocked"] = true;
                result["category"] = String("inference_error");
                result["reason"] = String("Fail-closed mode: ONNX output validation failed.");
            }
            return result;
        }
        const float *logits = outputs[0].GetTensorData<float>();
        if (model_labels.size() != 7) {
            result["inference_error"] = String("Model label metadata is not loaded.");
            if (fail_closed) {
                result["blocked"] = true;
                result["category"] = String("inference_error");
                result["reason"] = String("Fail-closed mode: model label metadata is unavailable.");
            }
            return result;
        }
        Dictionary scores;
        float values[7];
        bool blocked = false;
        int top = 0;
        int toxicity_index = -1;
        auto threshold_for = [this](const String &label) -> float {
            if (label == String("toxicity")) return toxicity_threshold;
            if (label == String("severe_toxicity")) return severe_toxicity_threshold;
            if (label == String("obscene")) return obscene_threshold;
            if (label == String("threat")) return threat_threshold;
            if (label == String("insult")) return insult_threshold;
            if (label == String("identity_attack")) return identity_attack_threshold;
            if (label == String("sexual_explicit")) return sexual_explicit_threshold;
            return 1.0f;
        };
        for (int i = 0; i < 7; ++i) {
            const float x = std::max(-30.0f, std::min(30.0f, logits[i]));
            values[i] = 1.0f / (1.0f + std::exp(-x));
            scores[model_labels[static_cast<size_t>(i)]] = values[i];
            if (model_labels[static_cast<size_t>(i)] == String("toxicity")) toxicity_index = i;
            if (values[i] >= threshold_for(model_labels[static_cast<size_t>(i)])) blocked = true;
            if (values[i] > values[top]) top = i;
        }
        result["blocked"] = blocked;
        result["category"] = model_labels[static_cast<size_t>(top)];
        result["reason"] = blocked ? String("ONNX moderation threshold exceeded.") : String("All model scores are below configured thresholds.");
        result["toxicity_score"] = toxicity_index >= 0 ? values[toxicity_index] : 0.0f;
        result["scores"] = scores;
        result["model_used"] = true;
        result["model_loaded"] = true;
        result["fail_closed"] = fail_closed;
        return result;
    } catch (const Ort::Exception &e) {
        UtilityFunctions::push_error("ToxicDetector inference failed: ", e.what());
        result["inference_error"] = String(e.what());
        if (fail_closed) {
            result["blocked"] = true;
            result["category"] = String("inference_error");
            result["reason"] = String("Fail-closed mode: ONNX inference raised an exception.");
        }
        return result;
    }
#endif
}

} // namespace godot
