#include "simple_json.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace fract::common {

namespace {

class Parser {
public:
    explicit Parser(const std::string& src) : src_(src) {}

    JsonValue parse_root() {
        skip_ws();
        JsonValue val = parse_value();
        skip_ws();
        if (pos_ != src_.size()) {
            throw std::runtime_error("Trailing characters in JSON");
        }
        return val;
    }

private:
    void skip_ws() {
        while (pos_ < src_.size() &&
               std::isspace(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) {
            throw std::runtime_error("Unexpected end of JSON");
        }
        return src_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    JsonValue parse_value() {
        skip_ws();
        char c = peek();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return JsonValue(parse_string());
        if (c == 't') return parse_literal("true", JsonValue(true));
        if (c == 'f') return parse_literal("false", JsonValue(false));
        if (c == 'n') return parse_literal("null", JsonValue(nullptr));
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parse_number();
        }
        throw std::runtime_error(std::string("Unexpected JSON token: ") + c);
    }

    JsonValue parse_literal(const char* lit, JsonValue val) {
        for (const char* p = lit; *p != '\0'; ++p) {
            if (get() != *p) {
                throw std::runtime_error(std::string("Invalid JSON literal: ") + lit);
            }
        }
        return val;
    }

    std::string parse_string() {
        if (get() != '"') {
            throw std::runtime_error("Expected '\"'");
        }
        std::string out;
        while (true) {
            char c = get();
            if (c == '"') break;
            if (c == '\\') {
                char esc = get();
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    JsonValue parse_number() {
        size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        while (pos_ < src_.size() &&
               (std::isdigit(static_cast<unsigned char>(src_[pos_])) ||
                src_[pos_] == '.' || src_[pos_] == 'e' || src_[pos_] == 'E' ||
                src_[pos_] == '+' || src_[pos_] == '-')) {
            if ((src_[pos_] == '+' || src_[pos_] == '-') &&
                pos_ > start && src_[pos_ - 1] != 'e' && src_[pos_ - 1] != 'E') {
                break;
            }
            ++pos_;
        }
        double val = std::stod(src_.substr(start, pos_ - start));
        return JsonValue(val);
    }

    JsonValue parse_array() {
        get();  // '['
        JsonValue::Array arr;
        skip_ws();
        if (peek() == ']') {
            get();
            return JsonValue(std::move(arr));
        }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = get();
            if (c == ']') break;
            if (c != ',') throw std::runtime_error("Expected ',' or ']' in array");
        }
        return JsonValue(std::move(arr));
    }

    JsonValue parse_object() {
        get();  // '{'
        JsonValue::Object obj;
        skip_ws();
        if (peek() == '}') {
            get();
            return JsonValue(std::move(obj));
        }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            if (get() != ':') {
                throw std::runtime_error("Expected ':' after object key");
            }
            obj[key] = parse_value();
            skip_ws();
            char c = get();
            if (c == '}') break;
            if (c != ',') throw std::runtime_error("Expected ',' or '}' in object");
        }
        return JsonValue(std::move(obj));
    }

    const std::string& src_;
    size_t pos_ = 0;
};

std::string escape_json(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    out.push_back('"');
    return out;
}

void dump_impl(const JsonValue& v, std::ostringstream& oss, int indent, int depth) {
    auto pad = [&](int d) {
        if (indent > 0) oss << std::string(static_cast<size_t>(d * indent), ' ');
    };
    const std::string nl = indent > 0 ? "\n" : "";

    switch (v.type()) {
        case JsonValue::Type::Null:
            oss << "null";
            break;
        case JsonValue::Type::Bool:
            oss << (v.as_bool() ? "true" : "false");
            break;
        case JsonValue::Type::Number:
            oss << v.as_number();
            break;
        case JsonValue::Type::String:
            oss << escape_json(v.as_string());
            break;
        case JsonValue::Type::Array: {
            const auto& arr = v.as_array();
            if (arr.empty()) {
                oss << "[]";
                break;
            }
            oss << "[" << nl;
            for (size_t i = 0; i < arr.size(); ++i) {
                pad(depth + 1);
                dump_impl(arr[i], oss, indent, depth + 1);
                if (i + 1 < arr.size()) oss << ",";
                oss << nl;
            }
            pad(depth);
            oss << "]";
            break;
        }
        case JsonValue::Type::Object: {
            const auto& obj = v.as_object();
            if (obj.empty()) {
                oss << "{}";
                break;
            }
            oss << "{" << nl;
            size_t idx = 0;
            for (const auto& [k, val] : obj) {
                pad(depth + 1);
                oss << escape_json(k) << (indent > 0 ? ": " : ":");
                dump_impl(val, oss, indent, depth + 1);
                if (++idx < obj.size()) oss << ",";
                oss << nl;
            }
            pad(depth);
            oss << "}";
            break;
        }
    }
}

}  // namespace

bool JsonValue::as_bool() const {
    if (!is_bool()) throw std::runtime_error("JSON value is not bool");
    return bool_val_;
}

double JsonValue::as_number() const {
    if (!is_number()) throw std::runtime_error("JSON value is not number");
    return num_val_;
}

int JsonValue::as_int() const {
    return static_cast<int>(as_number());
}

const std::string& JsonValue::as_string() const {
    if (!is_string()) throw std::runtime_error("JSON value is not string");
    return str_val_;
}

const JsonValue::Array& JsonValue::as_array() const {
    if (!is_array()) throw std::runtime_error("JSON value is not array");
    return arr_val_;
}

const JsonValue::Object& JsonValue::as_object() const {
    if (!is_object()) throw std::runtime_error("JSON value is not object");
    return obj_val_;
}

bool JsonValue::contains(const std::string& key) const {
    return is_object() && obj_val_.find(key) != obj_val_.end();
}

const JsonValue& JsonValue::at(const std::string& key) const {
    if (!is_object()) throw std::runtime_error("JSON value is not object");
    auto it = obj_val_.find(key);
    if (it == obj_val_.end()) {
        throw std::runtime_error("Missing JSON key: " + key);
    }
    return it->second;
}

std::string JsonValue::dump(int indent) const {
    std::ostringstream oss;
    dump_impl(*this, oss, indent, 0);
    return oss.str();
}

JsonValue JsonValue::parse(const std::string& text) {
    Parser p(text);
    return p.parse_root();
}

JsonValue JsonValue::parse_file(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) {
        throw std::runtime_error("Failed to open JSON file: " + path);
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return parse(oss.str());
}

}  // namespace fract::common
