#pragma once
#include <string>
#include <vector>
#include <map>
#include <variant>
#include <optional>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <iterator>

// ============================================================
//  JsonValue  -  단순 JSON 값 타입 (null / bool / int / double / string / array / object)
// ============================================================
class JsonValue {
public:
    using Object = std::map<std::string, JsonValue>;
    using Array  = std::vector<JsonValue>;

private:
    using Variant = std::variant<
        std::nullptr_t,  // 0: null
        bool,            // 1: bool
        int64_t,         // 2: integer
        double,          // 3: floating-point
        std::string,     // 4: string
        Array,           // 5: array
        Object           // 6: object
    >;
    Variant m_val;

public:
    JsonValue()               : m_val(nullptr) {}
    JsonValue(std::nullptr_t) : m_val(nullptr) {}
    JsonValue(bool v)         : m_val(v) {}
    JsonValue(int v)          : m_val(int64_t(v)) {}
    JsonValue(int64_t v)      : m_val(v) {}
    JsonValue(double v)       : m_val(v) {}
    JsonValue(const char* v)  : m_val(std::string(v)) {}
    JsonValue(std::string v)  : m_val(std::move(v)) {}
    JsonValue(Array v)        : m_val(std::move(v)) {}
    JsonValue(Object v)       : m_val(std::move(v)) {}

    // 타입 체크
    bool isNull()   const { return std::holds_alternative<std::nullptr_t>(m_val); }
    bool isBool()   const { return std::holds_alternative<bool>(m_val); }
    bool isInt()    const { return std::holds_alternative<int64_t>(m_val); }
    bool isDouble() const { return std::holds_alternative<double>(m_val); }
    bool isString() const { return std::holds_alternative<std::string>(m_val); }
    bool isArray()  const { return std::holds_alternative<Array>(m_val); }
    bool isObject() const { return std::holds_alternative<Object>(m_val); }
    bool isNumber() const { return isInt() || isDouble(); }

    // 값 접근자
    bool               getBool()   const { return std::get<bool>(m_val); }
    int64_t            getInt()    const { return std::get<int64_t>(m_val); }
    const std::string& getString() const { return std::get<std::string>(m_val); }
    const Array&       getArray()  const { return std::get<Array>(m_val); }
    Array&             getArray()        { return std::get<Array>(m_val); }
    const Object&      getObject() const { return std::get<Object>(m_val); }
    Object&            getObject()       { return std::get<Object>(m_val); }

    double getDouble() const {
        if (isDouble()) return std::get<double>(m_val);
        if (isInt())    return double(std::get<int64_t>(m_val));
        throw std::runtime_error("JsonValue: double 타입이 아닙니다");
    }

    // Object 키 접근
    const JsonValue& operator[](const std::string& key) const {
        return std::get<Object>(m_val).at(key);
    }
    JsonValue& operator[](const std::string& key) {
        return std::get<Object>(m_val)[key];
    }
    bool has(const std::string& key) const {
        return isObject() && std::get<Object>(m_val).count(key) > 0;
    }
    std::optional<JsonValue> tryGet(const std::string& key) const {
        if (!isObject()) return std::nullopt;
        const auto& obj = std::get<Object>(m_val);
        auto it = obj.find(key);
        return (it != obj.end()) ? std::optional<JsonValue>{it->second} : std::nullopt;
    }
};


// ============================================================
//  내부 파서
// ============================================================
namespace detail {

struct Parser {
    const std::string& src;
    size_t pos = 0;

    explicit Parser(const std::string& s) : src(s) {}

    void skipWs() {
        while (pos < src.size() && (unsigned char)src[pos] <= ' ') ++pos;
    }
    char peek() {
        skipWs();
        if (pos >= src.size()) throw std::runtime_error("JSON: 예상치 못한 끝");
        return src[pos];
    }
    char advance() {
        skipWs();
        if (pos >= src.size()) throw std::runtime_error("JSON: 예상치 못한 끝");
        return src[pos++];
    }
    void expect(char c) {
        char got = advance();
        if (got != c)
            throw std::runtime_error(std::string("JSON: '") + c + "' 예상, '" + got + "' 수신");
    }

    // 문자열 파싱 (UTF-8 그대로 통과, \uXXXX 이스케이프 지원)
    std::string parseString() {
        expect('"');
        std::string result;
        while (pos < src.size()) {
            char c = src[pos++];
            if (c == '"') return result;
            if (c != '\\') { result += c; continue; }

            if (pos >= src.size()) throw std::runtime_error("JSON: 끊어진 이스케이프");
            char e = src[pos++];
            switch (e) {
            case '"':  result += '"';  break;
            case '\\': result += '\\'; break;
            case '/':  result += '/';  break;
            case 'b':  result += '\b'; break;
            case 'f':  result += '\f'; break;
            case 'n':  result += '\n'; break;
            case 'r':  result += '\r'; break;
            case 't':  result += '\t'; break;
            case 'u': {
                if (pos + 4 > src.size()) throw std::runtime_error("JSON: 잘못된 \\u 이스케이프");
                unsigned cp = std::stoul(src.substr(pos, 4), nullptr, 16);
                pos += 4;
                // UTF-8 인코딩
                if (cp < 0x80)        { result += char(cp); }
                else if (cp < 0x800)  { result += char(0xC0|(cp>>6)); result += char(0x80|(cp&0x3F)); }
                else                  { result += char(0xE0|(cp>>12)); result += char(0x80|((cp>>6)&0x3F)); result += char(0x80|(cp&0x3F)); }
                break;
            }
            default:
                throw std::runtime_error(std::string("JSON: 알 수 없는 이스케이프 \\") + e);
            }
        }
        throw std::runtime_error("JSON: 문자열이 닫히지 않음");
    }

    JsonValue parseNumber() {
        size_t start = pos;
        if (pos < src.size() && src[pos] == '-') ++pos;
        while (pos < src.size() && std::isdigit((unsigned char)src[pos])) ++pos;
        bool isFloat = false;
        if (pos < src.size() && src[pos] == '.') { isFloat = true; ++pos; while (pos < src.size() && std::isdigit((unsigned char)src[pos])) ++pos; }
        if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
            isFloat = true; ++pos;
            if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) ++pos;
            while (pos < src.size() && std::isdigit((unsigned char)src[pos])) ++pos;
        }
        std::string tok = src.substr(start, pos - start);
        return isFloat ? JsonValue(std::stod(tok)) : JsonValue(int64_t(std::stoll(tok)));
    }

    JsonValue parseValue() {
        char c = peek();
        if (c == '"') return JsonValue(parseString());
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        if (c == 't') { if (src.substr(pos,4)!="true")  throw std::runtime_error("JSON: 'true' 파싱 실패");  pos+=4; return JsonValue(true); }
        if (c == 'f') { if (src.substr(pos,5)!="false") throw std::runtime_error("JSON: 'false' 파싱 실패"); pos+=5; return JsonValue(false); }
        if (c == 'n') { if (src.substr(pos,4)!="null")  throw std::runtime_error("JSON: 'null' 파싱 실패");  pos+=4; return JsonValue(nullptr); }
        if (c == '-' || std::isdigit((unsigned char)c)) return parseNumber();
        throw std::runtime_error(std::string("JSON: 예상치 못한 문자 '") + c + "'");
    }

    JsonValue parseObject() {
        expect('{');
        JsonValue::Object obj;
        if (peek() == '}') { advance(); return JsonValue(std::move(obj)); }
        while (true) {
            std::string key = parseString();
            expect(':');
            obj[std::move(key)] = parseValue();
            char nx = peek();
            if (nx == '}') { advance(); break; }
            if (nx == ',') { advance(); continue; }
            throw std::runtime_error("JSON: ',' 또는 '}' 예상");
        }
        return JsonValue(std::move(obj));
    }

    JsonValue parseArray() {
        expect('[');
        JsonValue::Array arr;
        if (peek() == ']') { advance(); return JsonValue(std::move(arr)); }
        while (true) {
            arr.push_back(parseValue());
            char nx = peek();
            if (nx == ']') { advance(); break; }
            if (nx == ',') { advance(); continue; }
            throw std::runtime_error("JSON: ',' 또는 ']' 예상");
        }
        return JsonValue(std::move(arr));
    }
};

} // namespace detail


// ============================================================
//  공개 API: parseJson / toJsonString
// ============================================================

inline JsonValue parseJson(const std::string& text) {
    detail::Parser p(text);
    return p.parseValue();
}

inline JsonValue parseJsonFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) return JsonValue(JsonValue::Array{});   // 파일 없으면 빈 배열 반환
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (text.empty()) return JsonValue(JsonValue::Array{});
    return parseJson(text);
}

namespace detail {

inline std::string escapeString(const std::string& s) {
    std::string r;
    r += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"':  r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\b': r += "\\b";  break;
        case '\f': r += "\\f";  break;
        case '\n': r += "\\n";  break;
        case '\r': r += "\\r";  break;
        case '\t': r += "\\t";  break;
        default:   r += char(c);break;
        }
    }
    r += '"';
    return r;
}

inline std::string serializeImpl(const JsonValue& val, int depth) {
    const std::string ind(depth * 2, ' ');
    const std::string cInd((depth + 1) * 2, ' ');

    if (val.isNull())   return "null";
    if (val.isBool())   return val.getBool() ? "true" : "false";
    if (val.isInt())    return std::to_string(val.getInt());
    if (val.isDouble()) {
        std::ostringstream oss;
        oss << std::setprecision(10) << val.getDouble();
        std::string s = oss.str();
        // 소수점이 없으면 .0 추가 (float 임을 명시)
        if (s.find('.') == std::string::npos && s.find('e') == std::string::npos)
            s += ".0";
        return s;
    }
    if (val.isString()) return escapeString(val.getString());
    if (val.isArray()) {
        const auto& arr = val.getArray();
        if (arr.empty()) return "[]";
        std::string s = "[\n";
        for (size_t i = 0; i < arr.size(); ++i) {
            s += cInd + serializeImpl(arr[i], depth + 1);
            if (i + 1 < arr.size()) s += ',';
            s += '\n';
        }
        return s + ind + ']';
    }
    if (val.isObject()) {
        const auto& obj = val.getObject();
        if (obj.empty()) return "{}";
        std::string s = "{\n";
        size_t i = 0;
        for (const auto& [k, v] : obj) {
            s += cInd + escapeString(k) + ": " + serializeImpl(v, depth + 1);
            if (i + 1 < obj.size()) s += ',';
            s += '\n';
            ++i;
        }
        return s + ind + '}';
    }
    return "null";
}

} // namespace detail

inline std::string toJsonString(const JsonValue& val) {
    return detail::serializeImpl(val, 0);
}
