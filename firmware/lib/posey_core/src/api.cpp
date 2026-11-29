#include "api.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdlib>
#include <map>
#include <utility>

namespace posey {
namespace {

enum class ValueType { Boolean, Number, String, Null };

struct Value {
    ValueType type{ValueType::Null};
    bool boolean{false};
    int64_t integer{0};
    bool is_integer{false};
};

enum class ParseStatus { Ok, NotObject, Invalid };

class Parser {
public:
    explicit Parser(const std::string &input) : input_(input) {}

    ParseStatus object(std::map<std::string, Value> &values) {
        whitespace();
        if (peek() == '[') {
            return ParseStatus::NotObject;
        }
        if (!consume('{')) {
            return ParseStatus::Invalid;
        }
        whitespace();
        if (consume('}')) {
            return finish() ? ParseStatus::Ok : ParseStatus::Invalid;
        }
        while (position_ < input_.size()) {
            std::string key;
            if (!string(key)) {
                return ParseStatus::Invalid;
            }
            whitespace();
            if (!consume(':')) {
                return ParseStatus::Invalid;
            }
            whitespace();
            Value value;
            if (!scalar(value) || values.find(key) != values.end()) {
                return ParseStatus::Invalid;
            }
            values.emplace(std::move(key), value);
            whitespace();
            if (consume('}')) {
                return finish() ? ParseStatus::Ok : ParseStatus::Invalid;
            }
            if (!consume(',')) {
                return ParseStatus::Invalid;
            }
            whitespace();
        }
        return ParseStatus::Invalid;
    }

private:
    char peek() const {
        return position_ < input_.size() ? input_[position_] : '\0';
    }

    bool consume(char expected) {
        if (peek() != expected) {
            return false;
        }
        ++position_;
        return true;
    }

    void whitespace() {
        while (position_ < input_.size() &&
               std::isspace(static_cast<unsigned char>(input_[position_]))) {
            ++position_;
        }
    }

    bool finish() {
        whitespace();
        return position_ == input_.size();
    }

    bool string(std::string &result) {
        if (!consume('"')) {
            return false;
        }
        result.clear();
        while (position_ < input_.size()) {
            const unsigned char c = input_[position_++];
            if (c == '"') {
                return true;
            }
            if (c < 0x20) {
                return false;
            }
            if (c != '\\') {
                result.push_back(static_cast<char>(c));
                continue;
            }
            if (position_ >= input_.size()) {
                return false;
            }
            const char escaped = input_[position_++];
            switch (escaped) {
                case '"': result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case '/': result.push_back('/'); break;
                case 'b': result.push_back('\b'); break;
                case 'f': result.push_back('\f'); break;
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                case 'u':
                    if (position_ + 4 > input_.size()) {
                        return false;
                    }
                    for (size_t i = 0; i < 4; ++i) {
                        if (!std::isxdigit(
                                static_cast<unsigned char>(input_[position_ + i]))) {
                            return false;
                        }
                    }
                    position_ += 4;
                    result.push_back('?');
                    break;
                default: return false;
            }
        }
        return false;
    }

    bool literal(const char *text) {
        const std::string value(text);
        if (input_.compare(position_, value.size(), value) != 0) {
            return false;
        }
        position_ += value.size();
        return true;
    }

    bool number(Value &value) {
        const size_t start = position_;
        consume('-');
        if (consume('0')) {
            if (std::isdigit(static_cast<unsigned char>(peek()))) {
                return false;
            }
        } else {
            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                return false;
            }
            while (std::isdigit(static_cast<unsigned char>(peek()))) {
                ++position_;
            }
        }
        bool integer = true;
        if (consume('.')) {
            integer = false;
            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                return false;
            }
            while (std::isdigit(static_cast<unsigned char>(peek()))) {
                ++position_;
            }
        }
        if (peek() == 'e' || peek() == 'E') {
            integer = false;
            ++position_;
            if (peek() == '+' || peek() == '-') {
                ++position_;
            }
            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                return false;
            }
            while (std::isdigit(static_cast<unsigned char>(peek()))) {
                ++position_;
            }
        }
        value.type = ValueType::Number;
        value.is_integer = integer;
        if (integer) {
            const std::string digits = input_.substr(start, position_ - start);
            const auto converted = std::from_chars(
                digits.data(), digits.data() + digits.size(), value.integer);
            if (converted.ec != std::errc{}) {
                return false;
            }
        }
        return true;
    }

    bool scalar(Value &value) {
        if (peek() == '"') {
            std::string ignored;
            if (!string(ignored)) {
                return false;
            }
            value.type = ValueType::String;
            return true;
        }
        if (literal("true")) {
            value.type = ValueType::Boolean;
            value.boolean = true;
            return true;
        }
        if (literal("false")) {
            value.type = ValueType::Boolean;
            value.boolean = false;
            return true;
        }
        if (literal("null")) {
            value.type = ValueType::Null;
            return true;
        }
        return number(value);
    }

    const std::string &input_;
    size_t position_{0};
};

ParseStatus parse(const std::string &body,
                  std::map<std::string, Value> &values) {
    Parser parser(body);
    return parser.object(values);
}

bool parseError(ParseStatus status, std::string &error) {
    if (status == ParseStatus::NotObject) {
        error = "body must be a JSON object";
    } else {
        error = "invalid JSON body";
    }
    return false;
}

const Value *find(const std::map<std::string, Value> &values,
                  const char *key) {
    const auto found = values.find(key);
    return found == values.end() ? nullptr : &found->second;
}

}  // namespace

bool parsePinWrite(const std::string &body, PinWrite &write,
                   std::string &error) {
    std::map<std::string, Value> values;
    const auto status = parse(body, values);
    if (status != ParseStatus::Ok) {
        return parseError(status, error);
    }
    const Value *on = find(values, "on");
    const Value *pulse = find(values, "pulse_ms");
    const Value *enabled = find(values, "enabled");
    if (on != nullptr && pulse != nullptr) {
        error = "provide 'on' or 'pulse_ms', not both";
        return false;
    }
    if (enabled != nullptr && (on != nullptr || pulse != nullptr)) {
        error = "'enabled' must be sent alone";
        return false;
    }
    if (on == nullptr && pulse == nullptr && enabled == nullptr) {
        error = "body must contain 'on' (bool), 'pulse_ms' (int) or 'enabled' (bool)";
        return false;
    }
    if (on != nullptr) {
        if (on->type != ValueType::Boolean) {
            error = "'on' must be a boolean";
            return false;
        }
        write.kind = PinWriteKind::On;
        write.on = on->boolean;
        return true;
    }
    if (enabled != nullptr) {
        if (enabled->type != ValueType::Boolean) {
            error = "'enabled' must be a boolean";
            return false;
        }
        write.kind = PinWriteKind::Enabled;
        write.enabled = enabled->boolean;
        return true;
    }
    if (pulse->type != ValueType::Number || !pulse->is_integer) {
        error = "'pulse_ms' must be an integer";
        return false;
    }
    if (pulse->integer < 1 || pulse->integer > 10000) {
        error = "'pulse_ms' must be 1..10000";
        return false;
    }
    write.kind = PinWriteKind::Pulse;
    write.pulse_ms = static_cast<int32_t>(pulse->integer);
    return true;
}

bool parseToggleWrite(const std::string &body, ToggleWrite &write,
                      std::string &error) {
    std::map<std::string, Value> values;
    const auto status = parse(body, values);
    if (status != ParseStatus::Ok) {
        return parseError(status, error);
    }
    const Value *value = find(values, "value");
    const Value *flip = find(values, "flip");
    if ((value == nullptr) == (flip == nullptr)) {
        error = "provide exactly one of 'value' (bool) or 'flip' (true)";
        return false;
    }
    write = ToggleWrite{};
    if (value != nullptr) {
        if (value->type != ValueType::Boolean) {
            error = "'value' must be a boolean";
            return false;
        }
        write.has_value = true;
        write.value = value->boolean;
        return true;
    }
    if (flip->type != ValueType::Boolean || !flip->boolean) {
        error = "'flip' must be true";
        return false;
    }
    write.flip = true;
    return true;
}

bool constantTimeEquals(const std::string &left, const std::string &right) {
    const size_t length = std::max(left.size(), right.size());
    volatile unsigned char difference =
        static_cast<unsigned char>(left.size() ^ right.size());
    for (size_t i = 0; i < length; ++i) {
        const unsigned char a = i < left.size() ? left[i] : 0;
        const unsigned char b = i < right.size() ? right[i] : 0;
        difference |= static_cast<unsigned char>(a ^ b);
    }
    return difference == 0;
}

bool isAuthorized(const std::string &authorization,
                  const std::string &token) {
    constexpr const char *prefix = "Bearer ";
    if (token.empty() || authorization.rfind(prefix, 0) != 0) {
        return false;
    }
    std::string provided = authorization.substr(7);
    const auto first = provided.find_first_not_of(" \t\r\n");
    const auto last = provided.find_last_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return false;
    }
    provided = provided.substr(first, last - first + 1);
    return constantTimeEquals(provided, token);
}

}  // namespace posey
