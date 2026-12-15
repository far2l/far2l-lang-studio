#pragma once

#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <algorithm>

namespace Far2lLng {

struct LanguageDef {
    int id = 0;
    std::string fileName;
    std::string name;
    std::string description;
    std::string code;
};

struct TranslationValue {
    std::string text;
    bool isUpd = false;
    bool isEmpty = true;
    std::optional<char> hotkey;
    std::string rawLine;
};

struct KeyBlock {
    std::string id;
    std::string key;
    std::vector<std::string> labels;
    std::vector<TranslationValue> translations;
    std::vector<std::string> commentsBefore;
    size_t lineIndex = 0;
    std::string prefixGroup;

    [[nodiscard]] bool hasIncomplete() const {
        return updCount() > 0 || emptyCount() > 0;
    }

    [[nodiscard]] size_t updCount() const {
        return std::count_if(translations.begin(), translations.end(), [](const auto& t) {
            return t.isUpd;
        });
    }

    [[nodiscard]] size_t emptyCount() const {
        return std::count_if(translations.begin(), translations.end(), [](const auto& t) {
            return t.isEmpty;
        });
    }
};

struct FarLngFile {
    std::vector<std::string> headerLines;
    std::vector<LanguageDef> languages;
    std::string hppFileName = "lang.inc";
    std::string enumName = "LangMsg";
    std::vector<KeyBlock> blocks;
    std::vector<std::string> trailingDirectives;
    std::string filePath;
};

enum class SortMode {
    FileOrder,
    KeyNameAsc,
    IncompleteFirst,
    UpdFirst
};

enum class FilterStatus {
    All,
    Incomplete,
    UpdOnly,
    EmptyOnly,
    Complete
};

} // namespace Far2lLng
