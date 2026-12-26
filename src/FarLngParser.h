#pragma once

#include "FarLngData.h"
#include <string>
#include <string_view>
#include <vector>
#include <optional>

namespace Far2lLng {

class FarLngParser {
public:
    static bool LoadFromFile(const std::string& filePath, FarLngFile& outLng, std::string& errorMsg);
    static bool ParseFromString(std::string_view content, FarLngFile& outLng, std::string& errorMsg);

    static bool SaveToFile(const std::string& filePath, const FarLngFile& lng, std::string& errorMsg);
    static std::string SerializeToString(const FarLngFile& lng);

    static TranslationValue ParseTranslationLine(std::string_view rawLine);
    static std::string FormatTranslationLine(const TranslationValue& val);

    static std::string DetectPrefixGroup(std::string_view key);
    static std::string DetectLanguageCode(std::string_view langName);
    static std::optional<char> ExtractHotkey(std::string_view text);
    static std::string StripHotkeys(std::string_view text);
    static std::string UrlEncode(std::string_view value);
    static std::string BuildGoogleTranslateUrl(
        std::string_view sourceText,
        std::string_view targetLangCode,
        std::string_view sourceLangCode = "en"
    );

    static std::string Trim(std::string_view s);
    static std::string UnescapeQuotes(std::string_view s);
    static std::string EscapeQuotes(std::string_view s);

    enum class BulkDelimiterMode {
        Auto,
        Colon,
        Tab,
        Csv
    };

    struct BulkKeyEntry {
        size_t lineNumber = 0;
        std::string key;
        std::string baseText;
        bool valid = false;
        std::string skipReason;
    };

    static std::vector<BulkKeyEntry> ParseBulkKeys(
        std::string_view input,
        BulkDelimiterMode mode,
        const std::vector<KeyBlock>& existingBlocks
    );
};

} // namespace Far2lLng
