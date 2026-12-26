#pragma once

#include "FarLngData.h"
#include <wx/string.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace Far2lLng {

struct MisspelledSpan {
    long start = 0;      // Character index in wxString (inclusive)
    long end = 0;        // Character index in wxString (exclusive)
    std::string word;    // Cleaned UTF-8 word checked against dictionary
};

class SpellChecker {
public:
    SpellChecker();
    ~SpellChecker();

    SpellChecker(const SpellChecker&) = delete;
    SpellChecker& operator=(const SpellChecker&) = delete;

    // True when compiled with Enchant and broker initialized successfully
    bool IsAvailable() const;
    std::string BackendName() const;

    // Probes installed system dictionaries and automatically activates matching ones
    void ActivateDictionariesForLanguages(const std::vector<LanguageDef>& languages);

    bool HasDictionary(const std::string& langCode) const;
    std::string GetActiveDictTag(const std::string& langCode) const;
    std::vector<std::string> GetActiveLanguageSummary(const std::vector<LanguageDef>& languages) const;

    // Returns character-index spans of misspelled words in the given wxString
    std::vector<MisspelledSpan> CheckText(const wxString& text, const std::string& langCode) const;

    // Checks a single cleaned UTF-8 word
    bool CheckWord(const std::string& utf8Word, const std::string& langCode) const;

    // Returns spelling suggestions for a cleaned UTF-8 word
    std::vector<std::string> Suggest(
        const std::string& utf8Word,
        const std::string& langCode,
        size_t maxSuggestions = 6
    ) const;

    // Extracts the word span at a wxTextCtrl caret index (skipping '&' accelerators)
    static bool FindWordAtPosition(
        const wxString& text,
        long pos,
        long& outStart,
        long& outEnd,
        std::string& outCleanWord
    );

private:
    void ClearDictionaries();
    static std::vector<std::string> GetCandidateDictTags(const std::string& langCode);
    static bool ShouldSkipToken(const wxString& rawWord, const wxString& cleanWord);

#ifdef HAVE_ENCHANT
    struct ActiveDict {
        std::string tag;
        void* dict = nullptr;
    };
    void* m_broker = nullptr;
    std::unordered_map<std::string, ActiveDict> m_dicts;
#endif
};

} // namespace Far2lLng
