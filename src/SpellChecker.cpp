#include "SpellChecker.h"
#include <wx/unichar.h>
#include <algorithm>
#include <cctype>
#include <cwctype>

#ifdef HAVE_ENCHANT
#include <enchant.h>
#endif

namespace Far2lLng {

SpellChecker::SpellChecker() {
#ifdef HAVE_ENCHANT
    m_broker = enchant_broker_init();
#endif
}

SpellChecker::~SpellChecker() {
    ClearDictionaries();
#ifdef HAVE_ENCHANT
    if (m_broker != nullptr) {
        enchant_broker_free(static_cast<EnchantBroker*>(m_broker));
        m_broker = nullptr;
    }
#endif
}

bool SpellChecker::IsAvailable() const {
#ifdef HAVE_ENCHANT
    return m_broker != nullptr;
#else
    return false;
#endif
}

std::string SpellChecker::BackendName() const {
#ifdef HAVE_ENCHANT
    return "Enchant (Hunspell / Aspell / Nuspell)";
#else
    return "Not compiled (install libenchant-2-dev and rebuild)";
#endif
}

void SpellChecker::ClearDictionaries() {
#ifdef HAVE_ENCHANT
    if (m_broker != nullptr) {
        auto* broker = static_cast<EnchantBroker*>(m_broker);
        for (auto& kv : m_dicts) {
            if (kv.second.dict != nullptr) {
                enchant_broker_free_dict(broker, static_cast<EnchantDict*>(kv.second.dict));
                kv.second.dict = nullptr;
            }
        }
    }
    m_dicts.clear();
#endif
}

std::vector<std::string> SpellChecker::GetCandidateDictTags(const std::string& langCode) {
    if (langCode == "en") return {"en_US", "en_GB", "en_CA", "en"};
    if (langCode == "ru") return {"ru_RU", "ru"};
    if (langCode == "cs") return {"cs_CZ", "cs"};
    if (langCode == "de") return {"de_DE", "de_AT", "de_CH", "de"};
    if (langCode == "hu") return {"hu_HU", "hu"};
    if (langCode == "pl") return {"pl_PL", "pl"};
    if (langCode == "es") return {"es_ES", "es_MX", "es"};
    if (langCode == "uk") return {"uk_UA", "uk"};
    if (langCode == "be") return {"be_BY", "be"};
    if (langCode == "fr") return {"fr_FR", "fr"};
    if (langCode == "it") return {"it_IT", "it"};
    if (langCode == "sk") return {"sk_SK", "sk"};
    return {langCode};
}

void SpellChecker::ActivateDictionariesForLanguages(const std::vector<LanguageDef>& languages) {
    ClearDictionaries();
#ifdef HAVE_ENCHANT
    if (m_broker == nullptr) {
        return;
    }

    auto* broker = static_cast<EnchantBroker*>(m_broker);
    for (const auto& lang : languages) {
        if (m_dicts.find(lang.code) != m_dicts.end()) {
            continue;
        }
        for (const auto& tag : GetCandidateDictTags(lang.code)) {
            if (enchant_broker_dict_exists(broker, tag.c_str()) != 0) {
                EnchantDict* dict = enchant_broker_request_dict(broker, tag.c_str());
                if (dict != nullptr) {
                    m_dicts.emplace(lang.code, ActiveDict{tag, dict});
                    break;
                }
            }
        }
    }
#else
    (void)languages;
#endif
}

bool SpellChecker::HasDictionary(const std::string& langCode) const {
#ifdef HAVE_ENCHANT
    auto it = m_dicts.find(langCode);
    return it != m_dicts.end() && it->second.dict != nullptr;
#else
    (void)langCode;
    return false;
#endif
}

std::string SpellChecker::GetActiveDictTag(const std::string& langCode) const {
#ifdef HAVE_ENCHANT
    auto it = m_dicts.find(langCode);
    if (it != m_dicts.end()) {
        return it->second.tag;
    }
#else
    (void)langCode;
#endif
    return "";
}

std::vector<std::string> SpellChecker::GetActiveLanguageSummary(const std::vector<LanguageDef>& languages) const {
    std::vector<std::string> lines;
    for (const auto& lang : languages) {
        std::string tag = GetActiveDictTag(lang.code);
        if (!tag.empty()) {
            lines.push_back(lang.name + " (" + lang.code + "): ACTIVE [" + tag + "]");
        } else {
            lines.push_back(lang.name + " (" + lang.code + "): not installed");
        }
    }
    return lines;
}

namespace {

bool IsWordChar(wxUniChar ch) {
    const auto cp = ch.GetValue();
    if (cp < 128) {
        return std::isalpha(static_cast<unsigned char>(cp)) != 0;
    }
    return std::iswalpha(static_cast<std::wint_t>(cp)) != 0;
}

bool IsUpperChar(wxUniChar ch) {
    const auto cp = ch.GetValue();
    if (cp < 128) {
        return std::isupper(static_cast<unsigned char>(cp)) != 0;
    }
    return std::iswupper(static_cast<std::wint_t>(cp)) != 0;
}

bool IsAsciiDigit(wxUniChar ch) {
    const auto cp = ch.GetValue();
    return cp < 128 && std::isdigit(static_cast<unsigned char>(cp)) != 0;
}

bool IsAsciiAlpha(wxUniChar ch) {
    const auto cp = ch.GetValue();
    return cp < 128 && std::isalpha(static_cast<unsigned char>(cp)) != 0;
}

bool IsInternalWordPunct(wxUniChar ch) {
    // Allow accelerator '&' and apostrophes inside words (e.g. "Sea&rch", "don't", Ukrainian "ім'я")
    return ch == wxUniChar('&') || ch == wxUniChar('\'') || ch == wxUniChar(0x2019);
}

// Skips printf-style format specifiers starting at index i (e.g. %s, %d, %lld, %1$s, %-10s, %%)
size_t SkipPrintfSpecifier(const wxString& text, size_t i) {
    if (i >= text.length() || text[i] != wxUniChar('%')) {
        return i;
    }
    size_t j = i + 1;
    if (j < text.length() && text[j] == wxUniChar('%')) {
        return j + 1;
    }
    while (j < text.length()) {
        wxUniChar c = text[j];
        if (IsAsciiDigit(c) || c == '-' || c == '+' || c == ' ' || c == '#' || c == '.' || c == '$' || c == '*') {
            ++j;
            continue;
        }
        // Length modifiers
        if (c == 'l' || c == 'h' || c == 'z' || c == 'j' || c == 't' || c == 'I') {
            ++j;
            continue;
        }
        // Conversion specifier
        if (IsAsciiAlpha(c)) {
            return j + 1;
        }
        break;
    }
    return i + 1;
}

} // namespace

bool SpellChecker::ShouldSkipToken(const wxString& rawWord, const wxString& cleanWord) {
    if (cleanWord.length() < 2) {
        return true;
    }
    (void)rawWord;

    // Skip all-uppercase acronyms / UI constants like OK, UTF, FTP, SSH, URL, XML
    bool allUpper = true;
    for (size_t i = 0; i < cleanWord.length(); ++i) {
        wxUniChar ch = cleanWord[i];
        if (!IsUpperChar(ch)) {
            allUpper = false;
            break;
        }
    }
    if (allUpper && cleanWord.length() <= 5) {
        return true;
    }

    return false;
}

bool SpellChecker::CheckWord(const std::string& utf8Word, const std::string& langCode) const {
#ifdef HAVE_ENCHANT
    auto it = m_dicts.find(langCode);
    if (it == m_dicts.end() || it->second.dict == nullptr || utf8Word.empty()) {
        return true;
    }
    int res = enchant_dict_check(
        static_cast<EnchantDict*>(it->second.dict),
        utf8Word.c_str(),
        static_cast<ssize_t>(utf8Word.size())
    );
    return res <= 0; // 0 = correct, <0 = error (don't falsely mark red)
#else
    (void)utf8Word;
    (void)langCode;
    return true;
#endif
}

std::vector<std::string> SpellChecker::Suggest(
    const std::string& utf8Word,
    const std::string& langCode,
    size_t maxSuggestions
) const {
    std::vector<std::string> out;
#ifdef HAVE_ENCHANT
    auto it = m_dicts.find(langCode);
    if (it == m_dicts.end() || it->second.dict == nullptr || utf8Word.empty()) {
        return out;
    }

    auto* dict = static_cast<EnchantDict*>(it->second.dict);
    size_t count = 0;
    char** suggs = enchant_dict_suggest(
        dict,
        utf8Word.c_str(),
        static_cast<ssize_t>(utf8Word.size()),
        &count
    );
    if (suggs != nullptr) {
        const size_t limit = std::min(count, maxSuggestions);
        for (size_t i = 0; i < limit; ++i) {
            if (suggs[i] != nullptr) {
                out.emplace_back(suggs[i]);
            }
        }
        enchant_dict_free_string_list(dict, suggs);
    }
#else
    (void)utf8Word;
    (void)langCode;
    (void)maxSuggestions;
#endif
    return out;
}

std::vector<MisspelledSpan> SpellChecker::CheckText(const wxString& text, const std::string& langCode) const {
    std::vector<MisspelledSpan> result;
    if (!HasDictionary(langCode) || text.IsEmpty()) {
        return result;
    }

    size_t i = 0;
    const size_t n = text.length();

    while (i < n) {
        // Skip printf format specifiers like %s, %lld, %1$d
        if (text[i] == wxUniChar('%')) {
            i = SkipPrintfSpecifier(text, i);
            continue;
        }

        // Skip literal '&&'
        if (text[i] == wxUniChar('&') && i + 1 < n && text[i + 1] == wxUniChar('&')) {
            i += 2;
            continue;
        }

        // Skip single '&' leading a word (we want the highlight to start on the actual word letter)
        if (!IsWordChar(text[i])) {
            ++i;
            continue;
        }

        const size_t start = i;
        wxString rawWord;
        wxString cleanWord;

        while (i < n) {
            wxUniChar ch = text[i];
            if (IsWordChar(ch)) {
                rawWord.Append(ch);
                cleanWord.Append(ch);
                ++i;
            } else if (IsInternalWordPunct(ch)) {
                // Only treat '&' or apostrophe as internal if followed by a letter
                if (i + 1 < n && IsWordChar(text[i + 1])) {
                    rawWord.Append(ch);
                    if (ch != wxUniChar('&')) {
                        cleanWord.Append(ch);
                    }
                    ++i;
                } else {
                    break;
                }
            } else {
                break;
            }
        }

        const size_t end = i;

        if (ShouldSkipToken(rawWord, cleanWord)) {
            continue;
        }

        auto utf8Buf = cleanWord.ToUTF8();
        std::string utf8Word(utf8Buf.data() ? utf8Buf.data() : "", utf8Buf.length());
        if (!CheckWord(utf8Word, langCode)) {
            result.push_back(MisspelledSpan{
                static_cast<long>(start),
                static_cast<long>(end),
                std::move(utf8Word)
            });
        }
    }

    return result;
}

bool SpellChecker::FindWordAtPosition(
    const wxString& text,
    long pos,
    long& outStart,
    long& outEnd,
    std::string& outCleanWord
) {
    if (text.IsEmpty() || pos < 0) {
        return false;
    }

    const size_t n = text.length();
    size_t idx = static_cast<size_t>(pos);
    if (idx >= n) {
        idx = n - 1;
    }

    if (!IsWordChar(text[idx]) && idx > 0 && IsWordChar(text[idx - 1])) {
        --idx;
    }
    if (!IsWordChar(text[idx])) {
        return false;
    }

    size_t start = idx;
    while (start > 0) {
        wxUniChar prev = text[start - 1];
        if (IsWordChar(prev)) {
            --start;
        } else if (IsInternalWordPunct(prev) && start >= 2 && IsWordChar(text[start - 2])) {
            --start;
        } else {
            break;
        }
    }

    size_t end = idx + 1;
    while (end < n) {
        wxUniChar cur = text[end];
        if (IsWordChar(cur)) {
            ++end;
        } else if (IsInternalWordPunct(cur) && end + 1 < n && IsWordChar(text[end + 1])) {
            ++end;
        } else {
            break;
        }
    }

    wxString cleanWord;
    for (size_t i = start; i < end; ++i) {
        if (text[i] != wxUniChar('&')) {
            cleanWord.Append(text[i]);
        }
    }

    outStart = static_cast<long>(start);
    outEnd = static_cast<long>(end);
    auto utf8Buf = cleanWord.ToUTF8();
    outCleanWord.assign(utf8Buf.data() ? utf8Buf.data() : "", utf8Buf.length());
    return !outCleanWord.empty();
}

} // namespace Far2lLng
