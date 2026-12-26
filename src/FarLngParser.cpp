#include "FarLngParser.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace Far2lLng {

std::string FarLngParser::Trim(std::string_view s) {
    auto start = s.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) return "";
    auto end = s.find_last_not_of(" \t\r\n");
    return std::string(s.substr(start, end - start + 1));
}

std::optional<char> FarLngParser::ExtractHotkey(std::string_view text) {
    auto pos = text.find('&');
    if (pos != std::string_view::npos && pos + 1 < text.size()) {
        char c = text[pos + 1];
        if (std::isalnum(static_cast<unsigned char>(c))) {
            return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
    }
    return std::nullopt;
}

std::string FarLngParser::StripHotkeys(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '&') {
            if (i + 1 < text.size() && text[i + 1] == '&') {
                result.push_back('&');
                ++i;
            }
            continue;
        }
        result.push_back(text[i]);
    }
    return result;
}

std::string FarLngParser::UrlEncode(std::string_view value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex << std::uppercase;

    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << static_cast<char>(c);
        } else {
            escaped << '%' << std::setw(2) << static_cast<unsigned int>(c);
        }
    }

    return escaped.str();
}

std::string FarLngParser::DetectLanguageCode(std::string_view langName) {
    if (langName == "Russian") return "ru";
    if (langName == "English") return "en";
    if (langName == "Czech") return "cs";
    if (langName == "German") return "de";
    if (langName == "Hungarian") return "hu";
    if (langName == "Polish") return "pl";
    if (langName == "Spanish") return "es";
    if (langName == "Ukrainian") return "uk";
    if (langName == "Belarusian") return "be";
    if (langName == "French") return "fr";
    if (langName == "Italian") return "it";
    if (langName == "Slovak") return "sk";

    std::string code(langName.substr(0, 2));
    std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return code;
}

std::string FarLngParser::BuildGoogleTranslateUrl(
    std::string_view sourceText,
    std::string_view targetLangCode,
    std::string_view sourceLangCode
) {
    std::string cleanText = StripHotkeys(sourceText);
    return "https://translate.google.com/?sl=" + UrlEncode(sourceLangCode)
        + "&tl=" + UrlEncode(targetLangCode)
        + "&text=" + UrlEncode(cleanText)
        + "&op=translate";
}

std::string FarLngParser::UnescapeQuotes(std::string_view s) {
    std::string result;
    result.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '"') {
            result.push_back('"');
            ++i;
        } else {
            result.push_back(s[i]);
        }
    }
    return result;
}

std::string FarLngParser::EscapeQuotes(std::string_view s) {
    std::string result;
    result.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"') {
            result.push_back('\\');
            result.push_back('"');
        } else {
            result.push_back(c);
        }
    }
    return result;
}

TranslationValue FarLngParser::ParseTranslationLine(std::string_view rawLine) {
    std::string trimmed = Trim(rawLine);
    TranslationValue val;
    val.rawLine = trimmed;

    std::string_view content = trimmed;
    if (content.rfind("upd:", 0) == 0) {
        val.isUpd = true;
        content = content.substr(4);
        content = Trim(content);
    }

    if (content.size() >= 2 && content.front() == '"' && content.back() == '"') {
        content = content.substr(1, content.size() - 2);
        val.text = UnescapeQuotes(content);
    } else {
        val.text = std::string(content);
    }

    val.isEmpty = val.text.empty();
    val.hotkey = ExtractHotkey(val.text);
    return val;
}

std::string FarLngParser::FormatTranslationLine(const TranslationValue& val) {
    std::string escaped = EscapeQuotes(val.text);
    if (val.isUpd) {
        return "upd:\"" + escaped + "\"";
    }
    return "\"" + escaped + "\"";
}

std::string FarLngParser::DetectPrefixGroup(std::string_view key) {
    if (key.rfind("MMenu", 0) == 0) return "Menu (MMenu)";
    if (key.rfind("MDlg", 0) == 0) return "Dialogs (MDlg)";
    if (key.rfind("MFile", 0) == 0) return "File Operations (MFile)";
    if (key.rfind("MEdit", 0) == 0) return "Editor (MEdit)";
    if (key.rfind("MView", 0) == 0) return "Viewer (MView)";
    if (key.rfind("MError", 0) == 0 || key.rfind("MWarning", 0) == 0 || key.rfind("MConfirm", 0) == 0) return "Errors & Alerts (MError)";
    if (key.rfind("MTerminal", 0) == 0 || key.rfind("MConsole", 0) == 0) return "Terminal (MTerminal)";
    if (key.rfind("Panel", 0) == 0) return "Panels (Panel)";
    if (key.rfind("H", 0) == 0 && key.size() <= 8) return "Hotkey Buttons (H*)";
    if (key.rfind("M", 0) == 0) return "Far Messages (M*)";

    // Detect CamelCase prefix (e.g. PanelWindowArrange -> Panel)
    if (key.size() >= 3 && std::isupper(static_cast<unsigned char>(key[0]))) {
        for (size_t i = 1; i < key.size(); ++i) {
            if (std::isupper(static_cast<unsigned char>(key[i]))) {
                return std::string(key.substr(0, i));
            }
        }
    }

    return "General / Other";
}

bool FarLngParser::LoadFromFile(const std::string& filePath, FarLngFile& outLng, std::string& errorMsg) {
    std::ifstream file(filePath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        errorMsg = "Failed to open file: " + filePath;
        return false;
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    outLng.filePath = filePath;
    return ParseFromString(ss.str(), outLng, errorMsg);
}

bool FarLngParser::ParseFromString(std::string_view content, FarLngFile& outLng, std::string& /*errorMsg*/) {
    outLng.headerLines.clear();
    outLng.languages.clear();
    outLng.blocks.clear();
    outLng.trailingDirectives.clear();

    std::vector<std::string> lines;
    {
        std::string currentLine;
        for (char c : content) {
            if (c == '\r') continue;
            if (c == '\n') {
                lines.push_back(currentLine);
                currentLine.clear();
            } else {
                currentLine.push_back(c);
            }
        }
        if (!currentLine.empty()) lines.push_back(currentLine);
    }

    bool inHeader = true;
    size_t enumLineIdx = 0;

    // Default language fallback
    const std::vector<LanguageDef> defaultLanguages = {
        {0, "FarRus.lng", "Russian", "Russian (Русский)", "ru"},
        {1, "FarEng.lng", "English", "English", "en"},
        {2, "FarCze.lng", "Czech", "Czech (Čeština)", "cs"},
        {3, "FarGer.lng", "German", "German (Deutsch)", "de"},
        {4, "FarHun.lng", "Hungarian", "Hungarian (Magyar)", "hu"},
        {5, "FarPol.lng", "Polish", "Polish (Polski)", "pl"},
        {6, "FarSpa.lng", "Spanish", "Spanish (Español)", "es"},
        {7, "FarUkr.lng", "Ukrainian", "Ukrainian (Український)", "uk"},
        {8, "FarBel.lng", "Belarusian", "Belarusian (Беларуская)", "be"}
    };

    // Parse header and languages
    for (size_t i = 0; i < lines.size() && inHeader; ++i) {
        const std::string& line = lines[i];
        std::string trimmed = Trim(line);
        outLng.headerLines.push_back(line);

        if (trimmed.rfind("#id:", 0) == 0 && i + 1 < lines.size()) {
            std::string nextLine = Trim(lines[i + 1]);
            std::istringstream lss(nextLine);
            std::string fileName, langName;
            lss >> fileName >> langName;

            std::string desc = langName;
            auto q1 = nextLine.find('"');
            auto q2 = nextLine.rfind('"');
            if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1) {
                desc = nextLine.substr(q1 + 1, q2 - q1 - 1);
            }

            int id = static_cast<int>(outLng.languages.size());
            try {
                id = std::stoi(trimmed.substr(4));
            } catch (...) {}

            std::string code = DetectLanguageCode(langName);

            outLng.languages.push_back({id, fileName, langName, desc, code});
        }

        if (trimmed.rfind("enum:", 0) == 0) {
            outLng.enumName = trimmed.substr(5);
            enumLineIdx = i;
            inHeader = false;
        }
    }

    if (outLng.languages.empty()) {
        outLng.languages = defaultLanguages;
    }

    const size_t expectedLangs = outLng.languages.size();
    std::vector<std::string> commentsAcc;

    size_t idx = enumLineIdx + 1;
    while (idx < lines.size()) {
        std::string trimmed = Trim(lines[idx]);

        if (trimmed.empty()) {
            ++idx;
            continue;
        }

        if (trimmed.front() == '#') {
            commentsAcc.push_back(lines[idx]);
            ++idx;
            continue;
        }

        if (trimmed.rfind("include_dir(", 0) == 0 || trimmed.rfind("m4_", 0) == 0) {
            outLng.trailingDirectives.push_back(lines[idx]);
            ++idx;
            continue;
        }

        // Key block
        std::string key = trimmed;
        size_t startLine = idx + 1;
        ++idx;

        std::vector<std::string> labels;
        std::vector<TranslationValue> translations;

        // Optional labels: l: or `l:
        while (idx < lines.size()) {
            std::string cur = Trim(lines[idx]);
            if (cur.empty()) {
                ++idx;
                continue;
            }
            if (cur.rfind("l:", 0) == 0 || cur.rfind("`l:", 0) == 0 || cur.rfind("//", 0) == 0) {
                labels.push_back(lines[idx]);
                ++idx;
            } else {
                break;
            }
        }

        // Sequential translations
        while (idx < lines.size() && translations.size() < expectedLangs) {
            std::string cur = Trim(lines[idx]);
            if (cur.empty()) {
                ++idx;
                continue;
            }
            translations.push_back(ParseTranslationLine(cur));
            ++idx;
        }

        // Pad if missing
        while (translations.size() < expectedLangs) {
            TranslationValue missing;
            missing.text = "";
            missing.isUpd = true;
            missing.isEmpty = true;
            missing.rawLine = "upd:\"\"";
            translations.push_back(missing);
        }

        KeyBlock block;
        block.id = key + "_" + std::to_string(startLine);
        block.key = key;
        block.labels = std::move(labels);
        block.translations = std::move(translations);
        block.commentsBefore = std::move(commentsAcc);
        block.lineIndex = startLine;
        block.prefixGroup = DetectPrefixGroup(key);

        outLng.blocks.push_back(std::move(block));
        commentsAcc.clear();
    }

    return true;
}

std::string FarLngParser::SerializeToString(const FarLngFile& lng) {
    std::ostringstream ss;

    // Header
    for (const auto& line : lng.headerLines) {
        ss << line << "\n";
    }
    ss << "\n";

    // Blocks
    for (const auto& block : lng.blocks) {
        for (const auto& c : block.commentsBefore) {
            ss << c << "\n";
        }
        ss << block.key << "\n";

        for (const auto& l : block.labels) {
            ss << l << "\n";
        }

        for (const auto& t : block.translations) {
            ss << FormatTranslationLine(t) << "\n";
        }

        ss << "\n"; // Blank separator
    }

    // Trailing directives
    for (const auto& d : lng.trailingDirectives) {
        ss << d << "\n";
    }

    return ss.str();
}

bool FarLngParser::SaveToFile(const std::string& filePath, const FarLngFile& lng, std::string& errorMsg) {
    std::ofstream file(filePath, std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        errorMsg = "Could not open file for writing: " + filePath;
        return false;
    }
    std::string serialized = SerializeToString(lng);
    file.write(serialized.data(), serialized.size());
    return true;
}

namespace {

bool SplitCsvFirstColumn(std::string_view line, std::string& outKey, std::string& outRest) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size()) return false;

    std::string first;
    if (line[i] == '"') {
        ++i;
        while (i < line.size()) {
            if (line[i] == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    first.push_back('"');
                    i += 2;
                } else {
                    ++i;
                    break;
                }
            } else {
                first.push_back(line[i++]);
            }
        }
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
        if (i >= line.size() || line[i] != ',') return false;
        ++i;
    } else {
        size_t comma = line.find(',', i);
        if (comma == std::string_view::npos) return false;
        first = FarLngParser::Trim(line.substr(i, comma - i));
        i = comma + 1;
    }

    std::string rest = FarLngParser::Trim(line.substr(i));
    if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"') {
        std::string inner = rest.substr(1, rest.size() - 2);
        std::string unescaped;
        unescaped.reserve(inner.size());
        for (size_t j = 0; j < inner.size(); ++j) {
            if (inner[j] == '"' && j + 1 < inner.size() && inner[j + 1] == '"') {
                unescaped.push_back('"');
                ++j;
            } else if (inner[j] == '\\' && j + 1 < inner.size() && inner[j + 1] == '"') {
                unescaped.push_back('"');
                ++j;
            } else {
                unescaped.push_back(inner[j]);
            }
        }
        rest = std::move(unescaped);
    }

    outKey = FarLngParser::Trim(first);
    outRest = std::move(rest);
    return true;
}

std::string StripSurroundingQuotes(std::string_view raw) {
    std::string s = FarLngParser::Trim(raw);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return FarLngParser::UnescapeQuotes(s.substr(1, s.size() - 2));
    }
    return s;
}

bool ContainsWhitespace(std::string_view s) {
    for (unsigned char ch : s) {
        if (std::isspace(ch) != 0) return true;
    }
    return false;
}

} // namespace

std::vector<FarLngParser::BulkKeyEntry> FarLngParser::ParseBulkKeys(
    std::string_view input,
    BulkDelimiterMode mode,
    const std::vector<KeyBlock>& existingBlocks
) {
    std::vector<BulkKeyEntry> results;
    std::unordered_set<std::string> existingKeys;
    existingKeys.reserve(existingBlocks.size());
    for (const auto& b : existingBlocks) {
        existingKeys.insert(b.key);
    }
    std::unordered_set<std::string> seenInInput;

    size_t pos = 0;
    size_t lineNum = 0;
    while (pos <= input.size()) {
        size_t nl = input.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
            ? input.substr(pos)
            : input.substr(pos, nl - pos);
        ++lineNum;

        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }

        std::string trimmed = Trim(line);
        if (!trimmed.empty() && trimmed.front() != '#') {
            BulkDelimiterMode effective = mode;
            if (effective == BulkDelimiterMode::Auto) {
                if (line.find('\t') != std::string_view::npos) {
                    effective = BulkDelimiterMode::Tab;
                } else if (trimmed.find(':') != std::string::npos) {
                    effective = BulkDelimiterMode::Colon;
                } else if (trimmed.find(',') != std::string::npos) {
                    effective = BulkDelimiterMode::Csv;
                } else {
                    effective = BulkDelimiterMode::Colon;
                }
            }

            std::string key;
            std::string baseText;
            bool splitOk = false;

            if (effective == BulkDelimiterMode::Tab) {
                size_t sep = line.find('\t');
                if (sep != std::string_view::npos) {
                    key = Trim(line.substr(0, sep));
                    baseText = StripSurroundingQuotes(line.substr(sep + 1));
                    splitOk = true;
                }
            } else if (effective == BulkDelimiterMode::Csv) {
                splitOk = SplitCsvFirstColumn(line, key, baseText);
            } else {
                size_t sep = trimmed.find(':');
                if (sep != std::string::npos) {
                    key = Trim(std::string_view(trimmed).substr(0, sep));
                    baseText = StripSurroundingQuotes(std::string_view(trimmed).substr(sep + 1));
                    splitOk = true;
                }
            }

            BulkKeyEntry entry;
            entry.lineNumber = lineNum;
            entry.key = splitOk ? key : trimmed;
            entry.baseText = baseText;

            if (!splitOk || key.empty()) {
                entry.valid = false;
                entry.skipReason = "Could not split key and base text";
            } else if (ContainsWhitespace(key)) {
                entry.valid = false;
                entry.skipReason = "Key name cannot contain spaces";
            } else if (existingKeys.count(key) > 0) {
                entry.valid = false;
                entry.skipReason = "Key already exists in file";
            } else if (seenInInput.count(key) > 0) {
                entry.valid = false;
                entry.skipReason = "Duplicate key in pasted text";
            } else {
                seenInInput.insert(key);
                entry.valid = true;
            }
            results.push_back(std::move(entry));
        }

        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }

    return results;
}

} // namespace Far2lLng
