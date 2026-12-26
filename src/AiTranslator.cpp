#include "AiTranslator.h"
#include <wx/config.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <mutex>
#include <sstream>

#ifdef HAVE_CURL
#include <curl/curl.h>
#endif

namespace Far2lLng {

namespace {

// ---------------------------------------------------------------------------
// Minimal self-contained JSON writer & parser (zero extra dependencies)
// ---------------------------------------------------------------------------

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    static const char hex[] = "0123456789abcdef";
                    out += "\\u00";
                    out.push_back(hex[(c >> 4) & 0x0F]);
                    out.push_back(hex[c & 0x0F]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

std::string JsonQuote(const std::string& s) {
    return "\"" + JsonEscape(s) + "\"";
}

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolVal = false;
    double numVal = 0.0;
    std::string strVal;
    std::vector<JsonValue> arrVal;
    std::map<std::string, JsonValue> objVal;

    const JsonValue* Get(const std::string& k) const {
        if (type != Type::Object) return nullptr;
        auto it = objVal.find(k);
        return (it != objVal.end()) ? &it->second : nullptr;
    }

    bool IsString() const { return type == Type::String; }
    bool IsArray() const { return type == Type::Array; }
    bool IsObject() const { return type == Type::Object; }
    bool IsNumber() const { return type == Type::Number; }
};

void AppendUtf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

class JsonParser {
public:
    explicit JsonParser(const std::string& src) : m_src(src) {}

    bool Parse(JsonValue& out, std::string& err) {
        SkipWs();
        if (!ParseValue(out, err, 0)) {
            return false;
        }
        SkipWs();
        return true;
    }

private:
    static constexpr int kMaxDepth = 64;
    const std::string& m_src;
    size_t m_pos = 0;

    void SkipWs() {
        while (m_pos < m_src.size()) {
            unsigned char c = static_cast<unsigned char>(m_src[m_pos]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++m_pos;
            } else {
                break;
            }
        }
    }

    bool ParseHex4(uint32_t& out) {
        if (m_pos + 4 > m_src.size()) return false;
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = m_src[m_pos + i];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<uint32_t>(c - 'A' + 10);
            else return false;
        }
        m_pos += 4;
        out = val;
        return true;
    }

    bool ParseString(std::string& out, std::string& err) {
        if (m_pos >= m_src.size() || m_src[m_pos] != '"') {
            err = "Expected '\"' in JSON string";
            return false;
        }
        ++m_pos;
        out.clear();
        while (m_pos < m_src.size()) {
            char c = m_src[m_pos++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (m_pos >= m_src.size()) {
                    err = "Unterminated escape in JSON string";
                    return false;
                }
                char esc = m_src[m_pos++];
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!ParseHex4(cp)) {
                            err = "Invalid \\u escape in JSON string";
                            return false;
                        }
                        if (cp >= 0xD800 && cp <= 0xDBFF &&
                            m_pos + 2 <= m_src.size() &&
                            m_src[m_pos] == '\\' && m_src[m_pos + 1] == 'u') {
                            size_t saved = m_pos;
                            m_pos += 2;
                            uint32_t low = 0;
                            if (ParseHex4(low) && low >= 0xDC00 && low <= 0xDFFF) {
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                            } else {
                                m_pos = saved;
                            }
                        }
                        AppendUtf8(out, cp);
                        break;
                    }
                    default:
                        out.push_back(esc);
                        break;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated JSON string";
        return false;
    }

    bool ParseNumber(double& out, std::string& err) {
        size_t start = m_pos;
        if (m_pos < m_src.size() && m_src[m_pos] == '-') ++m_pos;
        while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) ++m_pos;
        if (m_pos < m_src.size() && m_src[m_pos] == '.') {
            ++m_pos;
            while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) ++m_pos;
        }
        if (m_pos < m_src.size() && (m_src[m_pos] == 'e' || m_src[m_pos] == 'E')) {
            ++m_pos;
            if (m_pos < m_src.size() && (m_src[m_pos] == '+' || m_src[m_pos] == '-')) ++m_pos;
            while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos]))) ++m_pos;
        }
        if (m_pos == start) {
            err = "Invalid JSON number";
            return false;
        }
        try {
            out = std::stod(m_src.substr(start, m_pos - start));
            return true;
        } catch (...) {
            err = "JSON number out of range";
            return false;
        }
    }

    bool ParseValue(JsonValue& out, std::string& err, int depth) {
        if (depth > kMaxDepth) {
            err = "JSON nesting too deep";
            return false;
        }
        SkipWs();
        if (m_pos >= m_src.size()) {
            err = "Unexpected end of JSON";
            return false;
        }
        char c = m_src[m_pos];
        if (c == '{') {
            out.type = JsonValue::Type::Object;
            ++m_pos;
            SkipWs();
            if (m_pos < m_src.size() && m_src[m_pos] == '}') {
                ++m_pos;
                return true;
            }
            while (true) {
                SkipWs();
                std::string key;
                if (!ParseString(key, err)) return false;
                SkipWs();
                if (m_pos >= m_src.size() || m_src[m_pos] != ':') {
                    err = "Expected ':' in JSON object";
                    return false;
                }
                ++m_pos;
                JsonValue val;
                if (!ParseValue(val, err, depth + 1)) return false;
                out.objVal[std::move(key)] = std::move(val);
                SkipWs();
                if (m_pos >= m_src.size()) {
                    err = "Unterminated JSON object";
                    return false;
                }
                if (m_src[m_pos] == '}') {
                    ++m_pos;
                    return true;
                }
                if (m_src[m_pos] != ',') {
                    err = "Expected ',' or '}' in JSON object";
                    return false;
                }
                ++m_pos;
            }
        }
        if (c == '[') {
            out.type = JsonValue::Type::Array;
            ++m_pos;
            SkipWs();
            if (m_pos < m_src.size() && m_src[m_pos] == ']') {
                ++m_pos;
                return true;
            }
            while (true) {
                JsonValue elem;
                if (!ParseValue(elem, err, depth + 1)) return false;
                out.arrVal.push_back(std::move(elem));
                SkipWs();
                if (m_pos >= m_src.size()) {
                    err = "Unterminated JSON array";
                    return false;
                }
                if (m_src[m_pos] == ']') {
                    ++m_pos;
                    return true;
                }
                if (m_src[m_pos] != ',') {
                    err = "Expected ',' or ']' in JSON array";
                    return false;
                }
                ++m_pos;
            }
        }
        if (c == '"') {
            out.type = JsonValue::Type::String;
            return ParseString(out.strVal, err);
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            out.type = JsonValue::Type::Number;
            return ParseNumber(out.numVal, err);
        }
        if (m_src.compare(m_pos, 4, "true") == 0) {
            out.type = JsonValue::Type::Bool;
            out.boolVal = true;
            m_pos += 4;
            return true;
        }
        if (m_src.compare(m_pos, 5, "false") == 0) {
            out.type = JsonValue::Type::Bool;
            out.boolVal = false;
            m_pos += 5;
            return true;
        }
        if (m_src.compare(m_pos, 4, "null") == 0) {
            out.type = JsonValue::Type::Null;
            m_pos += 4;
            return true;
        }
        err = "Unexpected token in JSON";
        return false;
    }
};

std::string TrimCopy(const std::string& s) {
    auto start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string StripTrailingSlash(std::string url) {
    url = TrimCopy(url);
    while (!url.empty() && url.back() == '/') {
        url.pop_back();
    }
    return url;
}

// Extracts raw JSON object substring even if the model wraps it in ```json ... ``` fences
std::string ExtractJsonPayload(const std::string& rawText) {
    std::string s = TrimCopy(rawText);
    if (s.rfind("```", 0) == 0) {
        size_t nl = s.find('\n');
        if (nl != std::string::npos) {
            s = s.substr(nl + 1);
        }
        size_t fence = s.rfind("```");
        if (fence != std::string::npos) {
            s = s.substr(0, fence);
        }
        s = TrimCopy(s);
    }
    size_t firstBrace = s.find('{');
    size_t lastBrace = s.rfind('}');
    if (firstBrace != std::string::npos && lastBrace != std::string::npos && lastBrace > firstBrace) {
        return s.substr(firstBrace, lastBrace - firstBrace + 1);
    }
    return s;
}

// ---------------------------------------------------------------------------
// HTTP helper via libcurl
// ---------------------------------------------------------------------------

#ifdef HAVE_CURL
size_t CurlWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* buf = static_cast<std::string*>(userp);
    buf->append(static_cast<const char*>(contents), total);
    return total;
}

bool PerformHttpRequest(
    const std::string& url,
    const std::string& method,
    const std::vector<std::string>& headers,
    const std::string& body,
    int timeoutSeconds,
    long& outHttpCode,
    std::string& outResponse,
    std::string& outError
) {
    outResponse.clear();
    outHttpCode = 0;

    static std::once_flag s_curlInitFlag;
    std::call_once(s_curlInitFlag, []() {
        curl_global_init(CURL_GLOBAL_DEFAULT);
    });

    CURL* curl = curl_easy_init();
    if (!curl) {
        outError = "Failed to initialize libcurl.";
        return false;
    }

    struct curl_slist* headerList = nullptr;
    for (const auto& h : headers) {
        headerList = curl_slist_append(headerList, h.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headerList);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &outResponse);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(std::max(5, timeoutSeconds)));
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "far2l-lng-editor/1.0");

    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &outHttpCode);

    curl_slist_free_all(headerList);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        outError = std::string("HTTP request failed: ") + curl_easy_strerror(res);
        return false;
    }
    if (outHttpCode < 200 || outHttpCode >= 300) {
        std::string snippet = outResponse.size() > 400 ? outResponse.substr(0, 400) + "..." : outResponse;
        outError = "API returned HTTP " + std::to_string(outHttpCode) +
                   (snippet.empty() ? "" : (": " + snippet));
        return false;
    }
    return true;
}
#endif

// ---------------------------------------------------------------------------
// Provider request/response builders
// ---------------------------------------------------------------------------

bool CallLlmForJson(
    const AiConfig& config,
    const std::string& prompt,
    std::string& outModelText,
    std::string& outError
) {
#ifdef HAVE_CURL
    const std::string base = StripTrailingSlash(config.baseUrl);
    if (base.empty()) {
        outError = "AI API Base URL is empty. Configure it in Translation / AI -> Configure AI Provider.";
        return false;
    }
    if (TrimCopy(config.model).empty()) {
        outError = "AI model name is empty. Configure it in Translation / AI -> Configure AI Provider.";
        return false;
    }

    const std::string apiKey = AiTranslator::ResolveApiKey(config);
    std::string url;
    std::vector<std::string> headers = { "Content-Type: application/json" };
    std::string requestBody;

    if (config.provider == AiProviderType::GeminiRest) {
        if (apiKey.empty()) {
            outError = "Gemini API key is missing. Set it in AI Settings or export GEMINI_API_KEY.";
            return false;
        }
        url = base + "/models/" + config.model + ":generateContent";
        headers.push_back("x-goog-api-key: " + apiKey);
        requestBody =
            "{"
            "\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":" + JsonQuote(prompt) + "}]}],"
            "\"generationConfig\":{\"responseMimeType\":\"application/json\",\"temperature\":0.2}"
            "}";
    } else {
        url = base + "/chat/completions";
        if (!apiKey.empty()) {
            headers.push_back("Authorization: Bearer " + apiKey);
        }
        requestBody =
            "{"
            "\"model\":" + JsonQuote(config.model) + ","
            "\"temperature\":0.2,"
            "\"messages\":["
                "{\"role\":\"system\",\"content\":\"You are a precise software localization assistant. Always respond with valid JSON only, no markdown fences or extra commentary.\"},"
                "{\"role\":\"user\",\"content\":" + JsonQuote(prompt) + "}"
            "]"
            "}";
    }

    long httpCode = 0;
    std::string rawResp;
    if (!PerformHttpRequest(url, "POST", headers, requestBody, config.timeoutSeconds, httpCode, rawResp, outError)) {
        return false;
    }

    JsonValue root;
    JsonParser parser(rawResp);
    if (!parser.Parse(root, outError)) {
        outError = "Failed to parse API JSON response: " + outError;
        return false;
    }

    if (config.provider == AiProviderType::GeminiRest) {
        const auto* candidates = root.Get("candidates");
        if (!candidates || !candidates->IsArray() || candidates->arrVal.empty()) {
            outError = "Gemini API returned no candidates.";
            return false;
        }
        const auto* content = candidates->arrVal[0].Get("content");
        const auto* parts = content ? content->Get("parts") : nullptr;
        if (!parts || !parts->IsArray() || parts->arrVal.empty()) {
            outError = "Gemini API returned no content parts.";
            return false;
        }
        const auto* textNode = parts->arrVal[0].Get("text");
        if (!textNode || !textNode->IsString()) {
            outError = "Gemini API candidate is missing text field.";
            return false;
        }
        outModelText = textNode->strVal;
        return true;
    }

    // OpenAI-compatible response: choices[0].message.content
    const auto* choices = root.Get("choices");
    if (!choices || !choices->IsArray() || choices->arrVal.empty()) {
        outError = "API response returned no choices.";
        return false;
    }
    const auto* message = choices->arrVal[0].Get("message");
    const auto* content = message ? message->Get("content") : nullptr;
    if (!content || !content->IsString()) {
        outError = "API response is missing message.content.";
        return false;
    }
    outModelText = content->strVal;
    return true;
#else
    (void)config;
    (void)prompt;
    (void)outModelText;
    outError = "HTTP/HTTPS client support (libcurl) is not compiled in this build. "
               "Install libcurl4-openssl-dev (Debian/Ubuntu) or libcurl-devel (Fedora) and rebuild.";
    return false;
#endif
}

std::string BuildLangListLine(const std::vector<LanguageDef>& langs) {
    std::ostringstream ss;
    for (const auto& l : langs) {
        ss << "- id " << l.id << ": " << l.name << " (" << l.code << ")\n";
    }
    return ss.str();
}

void ParseTranslationsArray(const JsonValue* arr, std::unordered_map<int, std::string>& outMap) {
    if (!arr || !arr->IsArray()) return;
    for (const auto& item : arr->arrVal) {
        const auto* idNode = item.Get("id");
        const auto* textNode = item.Get("text");
        if (idNode && idNode->IsNumber() && textNode && textNode->IsString()) {
            outMap[static_cast<int>(idNode->numVal)] = textNode->strVal;
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// AiConfig
// ---------------------------------------------------------------------------

std::string AiConfig::DefaultBaseUrl(AiProviderType p) {
    if (p == AiProviderType::GeminiRest) {
        return "https://generativelanguage.googleapis.com/v1beta";
    }
    return "https://api.openai.com/v1";
}

std::string AiConfig::DefaultModel(AiProviderType p) {
    if (p == AiProviderType::GeminiRest) {
        return "gemini-2.5-flash";
    }
    return "gpt-4o-mini";
}

std::vector<std::string> AiConfig::PresetModels(AiProviderType p) {
    if (p == AiProviderType::GeminiRest) {
        return {
            "gemini-2.5-flash",
            "gemini-2.5-pro",
            "gemini-2.0-flash"
        };
    }
    return {
        "gpt-4o-mini",
        "gpt-4o",
        "gpt-4.1-mini",
        "llama3.1",
        "qwen2.5"
    };
}

AiConfig AiConfig::LoadFromWxConfig() {
    AiConfig cfg;
    wxConfig wxCfg("far2l_lng_editor");
    long providerVal = wxCfg.ReadLong("/ai/provider", static_cast<long>(AiProviderType::OpenAiCompatible));
    cfg.provider = (providerVal == 1) ? AiProviderType::GeminiRest : AiProviderType::OpenAiCompatible;

    wxString url = wxCfg.Read("/ai/baseUrl", wxString::FromUTF8(DefaultBaseUrl(cfg.provider)));
    auto urlUtf8 = url.ToUTF8();
    cfg.baseUrl.assign(urlUtf8.data() ? urlUtf8.data() : "", urlUtf8.length());

    wxString model = wxCfg.Read("/ai/model", wxString::FromUTF8(DefaultModel(cfg.provider)));
    auto modelUtf8 = model.ToUTF8();
    cfg.model.assign(modelUtf8.data() ? modelUtf8.data() : "", modelUtf8.length());

    cfg.timeoutSeconds = static_cast<int>(wxCfg.ReadLong("/ai/timeoutSeconds", 60));
    cfg.batchSize = static_cast<int>(wxCfg.ReadLong("/ai/batchSize", 10));
    cfg.rememberApiKey = wxCfg.ReadBool("/ai/rememberApiKey", false);

    if (cfg.rememberApiKey) {
        wxString key = wxCfg.Read("/ai/apiKey", "");
        auto keyUtf8 = key.ToUTF8();
        cfg.apiKey.assign(keyUtf8.data() ? keyUtf8.data() : "", keyUtf8.length());
    }
    return cfg;
}

void AiConfig::SaveToWxConfig() const {
    wxConfig wxCfg("far2l_lng_editor");
    wxCfg.Write("/ai/provider", static_cast<long>(provider));
    wxCfg.Write("/ai/baseUrl", wxString::FromUTF8(baseUrl));
    wxCfg.Write("/ai/model", wxString::FromUTF8(model));
    wxCfg.Write("/ai/timeoutSeconds", static_cast<long>(timeoutSeconds));
    wxCfg.Write("/ai/batchSize", static_cast<long>(batchSize));
    wxCfg.Write("/ai/rememberApiKey", rememberApiKey);
    if (rememberApiKey) {
        wxCfg.Write("/ai/apiKey", wxString::FromUTF8(apiKey));
    } else {
        wxCfg.DeleteEntry("/ai/apiKey");
    }
    wxCfg.Flush();
}

// ---------------------------------------------------------------------------
// AiTranslator
// ---------------------------------------------------------------------------

bool AiTranslator::IsHttpAvailable() {
#ifdef HAVE_CURL
    return true;
#else
    return false;
#endif
}

std::string AiTranslator::BackendStatus() {
#ifdef HAVE_CURL
    return "libcurl HTTPS enabled";
#else
    return "Unavailable (install libcurl4-openssl-dev and rebuild with CMake)";
#endif
}

std::string AiTranslator::ResolveApiKey(const AiConfig& config) {
    std::string trimmed = TrimCopy(config.apiKey);
    if (!trimmed.empty()) return trimmed;

    const char* envName = (config.provider == AiProviderType::GeminiRest)
        ? "GEMINI_API_KEY"
        : "OPENAI_API_KEY";
    const char* envVal = std::getenv(envName);
    if (envVal && envVal[0] != '\0') {
        return std::string(envVal);
    }
    return "";
}

bool AiTranslator::ListModels(
    const AiConfig& config,
    std::vector<std::string>& outModels,
    std::string& outError
) {
    outModels.clear();
#ifdef HAVE_CURL
    const std::string base = StripTrailingSlash(config.baseUrl);
    if (base.empty()) {
        outError = "API Base URL is empty.";
        return false;
    }

    const std::string apiKey = ResolveApiKey(config);
    std::string url = base + "/models";
    std::vector<std::string> headers;

    if (config.provider == AiProviderType::GeminiRest) {
        if (apiKey.empty()) {
            outError = "Gemini API key is required to list models.";
            return false;
        }
        headers.push_back("x-goog-api-key: " + apiKey);
    } else if (!apiKey.empty()) {
        headers.push_back("Authorization: Bearer " + apiKey);
    }

    long httpCode = 0;
    std::string rawResp;
    if (!PerformHttpRequest(url, "GET", headers, "", config.timeoutSeconds, httpCode, rawResp, outError)) {
        return false;
    }

    JsonValue root;
    JsonParser parser(rawResp);
    if (!parser.Parse(root, outError)) {
        outError = "Failed to parse models list JSON: " + outError;
        return false;
    }

    if (config.provider == AiProviderType::GeminiRest) {
        const auto* models = root.Get("models");
        if (models && models->IsArray()) {
            for (const auto& m : models->arrVal) {
                const auto* methods = m.Get("supportedGenerationMethods");
                bool canGenerate = (methods == nullptr);
                if (methods && methods->IsArray()) {
                    for (const auto& method : methods->arrVal) {
                        if (method.IsString() && method.strVal == "generateContent") {
                            canGenerate = true;
                            break;
                        }
                    }
                }
                if (!canGenerate) continue;
                const auto* nameNode = m.Get("name");
                if (nameNode && nameNode->IsString()) {
                    std::string id = nameNode->strVal;
                    if (id.rfind("models/", 0) == 0) id = id.substr(7);
                    outModels.push_back(std::move(id));
                }
            }
        }
    } else {
        const auto* data = root.Get("data");
        if (data && data->IsArray()) {
            for (const auto& m : data->arrVal) {
                const auto* idNode = m.Get("id");
                if (idNode && idNode->IsString()) {
                    outModels.push_back(idNode->strVal);
                }
            }
        }
    }

    std::sort(outModels.begin(), outModels.end());
    outModels.erase(std::unique(outModels.begin(), outModels.end()), outModels.end());

    if (outModels.empty()) {
        outError = "Endpoint returned an empty model list.";
        return false;
    }
    return true;
#else
    (void)config;
    outError = "HTTP/HTTPS client support (libcurl) is not compiled in this build.";
    return false;
#endif
}

bool AiTranslator::TranslateKey(
    const AiConfig& config,
    const std::string& key,
    const std::string& englishText,
    const std::string& russianText,
    const std::vector<LanguageDef>& targetLanguages,
    std::unordered_map<int, std::string>& outTranslations,
    std::string& outError
) {
    outTranslations.clear();
    if (targetLanguages.empty()) {
        outError = "No target languages specified.";
        return false;
    }

    std::ostringstream prompt;
    prompt << "You are a professional software localization specialist for Far2l "
              "(a Linux orthodox file manager ported from Far Manager).\n"
           << "Translate this UI message for Far2l key \"" << key << "\".\n"
           << "English text: " << JsonQuote(englishText) << "\n";
    if (!russianText.empty()) {
        prompt << "Russian reference: " << JsonQuote(russianText) << "\n";
    }
    prompt << "\nTarget languages:\n" << BuildLangListLine(targetLanguages)
           << "\nRules:\n"
           << "1. Preserve UI hotkey accelerator ampersands (e.g. \"&Yes\" -> German \"&Ja\").\n"
           << "2. Preserve printf format specifiers (%s, %d, %lld, etc.) verbatim.\n"
           << "3. Use concise, authentic file-manager UI terminology.\n"
           << "4. Do NOT wrap translated strings in extra quotes.\n"
           << "5. Respond ONLY with JSON in this exact format:\n"
           << "{\"translations\":[{\"id\":0,\"text\":\"...\"}]}\n";

    std::string modelText;
    if (!CallLlmForJson(config, prompt.str(), modelText, outError)) {
        return false;
    }

    const std::string jsonStr = ExtractJsonPayload(modelText);
    JsonValue parsed;
    JsonParser parser(jsonStr);
    if (!parser.Parse(parsed, outError)) {
        outError = "Model did not return valid JSON: " + outError;
        return false;
    }

    ParseTranslationsArray(parsed.Get("translations"), outTranslations);
    if (outTranslations.empty()) {
        outError = "Model JSON contained no translations.";
        return false;
    }
    return true;
}

bool AiTranslator::TranslateBatch(
    const AiConfig& config,
    const std::vector<AiBatchItemInput>& items,
    std::vector<AiBatchItemResult>& outResults,
    std::string& outError
) {
    outResults.clear();
    if (items.empty()) {
        outError = "No items provided for batch translation.";
        return false;
    }

    std::ostringstream prompt;
    prompt << "You are a professional software localization specialist for Far2l "
              "(a Linux orthodox file manager ported from Far Manager).\n"
           << "Translate each UI key below using its key name and English text as context:\n\n";

    for (size_t i = 0; i < items.size(); ++i) {
        const auto& item = items[i];
        prompt << "Item " << (i + 1) << ":\n"
               << "  Key: " << JsonQuote(item.key) << "\n"
               << "  English: " << JsonQuote(item.englishText) << "\n";
        if (!item.russianText.empty()) {
            prompt << "  Russian: " << JsonQuote(item.russianText) << "\n";
        }
        prompt << "  Target language IDs: [";
        for (size_t j = 0; j < item.targetLanguages.size(); ++j) {
            if (j > 0) prompt << ", ";
            const auto& l = item.targetLanguages[j];
            prompt << "{\"id\":" << l.id << ",\"name\":" << JsonQuote(l.name)
                   << ",\"code\":" << JsonQuote(l.code) << "}";
        }
        prompt << "]\n\n";
    }

    prompt << "Rules:\n"
           << "1. Preserve UI hotkey accelerator ampersands (&).\n"
           << "2. Preserve printf format specifiers (%s, %d, %lld, etc.) verbatim.\n"
           << "3. Keep translations concise and authentic for file-manager UI.\n"
           << "4. Respond ONLY with JSON in this exact format:\n"
           << "{\"results\":[{\"key\":\"KeyName\",\"translations\":[{\"id\":0,\"text\":\"...\"}]}]}\n";

    std::string modelText;
    if (!CallLlmForJson(config, prompt.str(), modelText, outError)) {
        return false;
    }

    const std::string jsonStr = ExtractJsonPayload(modelText);
    JsonValue parsed;
    JsonParser parser(jsonStr);
    if (!parser.Parse(parsed, outError)) {
        outError = "Model did not return valid JSON for batch: " + outError;
        return false;
    }

    const auto* resultsArr = parsed.Get("results");
    if (!resultsArr || !resultsArr->IsArray()) {
        outError = "Batch JSON response is missing 'results' array.";
        return false;
    }

    for (const auto& entry : resultsArr->arrVal) {
        const auto* keyNode = entry.Get("key");
        if (!keyNode || !keyNode->IsString()) continue;
        AiBatchItemResult res;
        res.key = keyNode->strVal;
        ParseTranslationsArray(entry.Get("translations"), res.translations);
        if (!res.translations.empty()) {
            outResults.push_back(std::move(res));
        }
    }

    if (outResults.empty()) {
        outError = "Batch response contained no usable key translations.";
        return false;
    }
    return true;
}

} // namespace Far2lLng
