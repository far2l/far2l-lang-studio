#pragma once

#include "FarLngData.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace Far2lLng {

enum class AiProviderType {
    OpenAiCompatible = 0, // OpenAI, OpenRouter, Ollama, vLLM, LM Studio, DeepSeek, Groq, etc.
    GeminiRest = 1        // Google Gemini REST API (generativelanguage.googleapis.com)
};

struct AiConfig {
    AiProviderType provider = AiProviderType::OpenAiCompatible;
    std::string baseUrl = "https://api.openai.com/v1";
    std::string apiKey;
    std::string model = "gpt-4o-mini";
    int timeoutSeconds = 60;
    int batchSize = 10;
    bool rememberApiKey = false;

    static AiConfig LoadFromWxConfig();
    void SaveToWxConfig() const;

    static std::string DefaultBaseUrl(AiProviderType p);
    static std::string DefaultModel(AiProviderType p);
    static std::vector<std::string> PresetModels(AiProviderType p);
};

struct AiBatchItemInput {
    std::string key;
    std::string englishText;
    std::string russianText;
    std::vector<LanguageDef> targetLanguages;
};

struct AiBatchItemResult {
    std::string key;
    std::unordered_map<int, std::string> translations; // lang.id -> translated text
};

class AiTranslator {
public:
    // True when compiled with libcurl HTTPS support
    static bool IsHttpAvailable();
    static std::string BackendStatus();

    // Queries available models from the configured endpoint (<baseUrl>/models)
    static bool ListModels(
        const AiConfig& config,
        std::vector<std::string>& outModels,
        std::string& outError
    );

    // Translates a single Far2l key (providing both key name and English source text)
    static bool TranslateKey(
        const AiConfig& config,
        const std::string& key,
        const std::string& englishText,
        const std::string& russianText,
        const std::vector<LanguageDef>& targetLanguages,
        std::unordered_map<int, std::string>& outTranslations,
        std::string& outError
    );

    // Translates a batch of Far2l keys across multiple languages in a single API call
    static bool TranslateBatch(
        const AiConfig& config,
        const std::vector<AiBatchItemInput>& items,
        std::vector<AiBatchItemResult>& outResults,
        std::string& outError
    );

    // Returns API key from config, falling back to environment vars (OPENAI_API_KEY / GEMINI_API_KEY)
    static std::string ResolveApiKey(const AiConfig& config);
};

} // namespace Far2lLng
