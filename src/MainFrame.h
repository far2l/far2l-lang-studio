#pragma once

#include "FarLngData.h"
#include "SpellChecker.h"
#include "AiTranslator.h"
#include <wx/wx.h>
#include <wx/splitter.h>
#include <wx/treectrl.h>
#include <wx/listctrl.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>
#include <wx/scrolwin.h>
#include <wx/timer.h>
#include <vector>
#include <memory>

namespace Far2lLng {

struct LangRowControls {
    wxStaticText* labelId = nullptr;
    wxStaticText* labelName = nullptr;
    wxStaticText* labelDict = nullptr;
    wxStaticText* labelHotkey = nullptr;
    wxToggleButton* btnUpd = nullptr;
    wxTextCtrl* textCtrl = nullptr;
    wxButton* btnAi = nullptr;
    wxButton* btnGoogleTranslate = nullptr;
    wxButton* btnCopyEnglish = nullptr;
};

class MainFrame : public wxFrame {
public:
    MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size);

    bool LoadFile(const std::string& path);
    bool SaveFile(const std::string& path);
    bool SaveFileInteractive();
    bool PromptSaveIfModified(const wxString& actionVerb);

private:
    void InitMenuBar();
    void InitToolBar();
    void InitControls();
    void InitStatusBar();

    void UpdateKeyList();
    void UpdateTreeCtrl();
    void DisplaySelectedKey(size_t blockIndex);
    void SaveCurrentKeyValues();
    size_t FindEnglishLanguageIndex() const;
    void RunSpellCheckAllRows();
    void ApplySpellCheckToRow(size_t rowIndex);

    // Event handlers
    void OnOpenFile(wxCommandEvent& event);
    void OnSaveFile(wxCommandEvent& event);
    void OnSaveFileAs(wxCommandEvent& event);
    void OnExit(wxCommandEvent& event);

    void OnUndo(wxCommandEvent& event);
    void OnRedo(wxCommandEvent& event);
    void OnMarkKeyVerified(wxCommandEvent& event);
    void OnMarkKeyNeedsUpdate(wxCommandEvent& event);
    void OnBulkAddKeys(wxCommandEvent& event);
    void OnClose(wxCloseEvent& event);

    void SetModified(bool modified);
    void UpdateWindowTitle();

    void OnNextIncomplete(wxCommandEvent& event);
    void OnPrevIncomplete(wxCommandEvent& event);
    void OnJumpToKey(wxCommandEvent& event);
    void OnJumpToLine(wxCommandEvent& event);

    void OnToggleViewMode(wxCommandEvent& event);
    void OnSortChanged(wxCommandEvent& event);
    void OnFilterChanged(wxCommandEvent& event);
    void OnSearchUpdated(wxCommandEvent& event);

    void OnCheckHotkeys(wxCommandEvent& event);
    void OnCheckIntegrity(wxCommandEvent& event);
    void OnToggleSpellCheck(wxCommandEvent& event);
    void OnShowSpellDictionaries(wxCommandEvent& event);
    void OnAiConfig(wxCommandEvent& event);
    void OnAiTranslateKey(wxCommandEvent& event);
    void OnAiBatchTranslate(wxCommandEvent& event);
    void OnStatistics(wxCommandEvent& event);
    void OnAbout(wxCommandEvent& event);

    void RunBatchTranslateIndices(
        const std::vector<size_t>& blockIndices,
        const std::vector<LanguageDef>& targetLangs,
        bool onlyIncompleteSlots
    );

    void OnTreeItemSelected(wxTreeEvent& event);
    void OnListItemSelected(wxListEvent& event);
    void OnTranslationTextChange(wxCommandEvent& event);
    void OnTranslationTextEnter(wxCommandEvent& event);
    void OnTranslationContextMenu(wxContextMenuEvent& event);
    void OnSpellTimer(wxTimerEvent& event);
    void OnToggleUpdClicked(wxCommandEvent& event);
    void OnAiTranslateRowClicked(wxCommandEvent& event);
    void OnGoogleTranslateClicked(wxCommandEvent& event);
    void OnCopyEnglishClicked(wxCommandEvent& event);

    // Data
    FarLngFile m_lngFile;
    std::vector<FarLngFile> m_undoStack;
    std::vector<FarLngFile> m_redoStack;
    bool m_isModified = false;
    wxString m_baseTitle;

    std::vector<size_t> m_filteredIndices; // indices into m_lngFile.blocks
    int m_selectedBlockIndex = -1;

    SortMode m_sortMode = SortMode::FileOrder;
    FilterStatus m_filterStatus = FilterStatus::All;
    wxString m_searchTerm;
    bool m_searchInValues = false;
    wxString m_selectedPrefixGroup;

    SpellChecker m_spellChecker;
    AiConfig m_aiConfig;
    bool m_spellCheckEnabled = true;
    bool m_isApplyingStyle = false;
    wxTimer m_spellTimer;
    wxColour m_defaultTextFg;
    wxColour m_defaultTextBg;

    // GUI Controls
    wxSplitterWindow* m_mainSplitter = nullptr;
    wxPanel* m_leftPanel = nullptr;
    wxPanel* m_rightPanel = nullptr;

    wxSearchCtrl* m_searchCtrl = nullptr;
    wxChoice* m_filterChoice = nullptr;
    wxChoice* m_sortChoice = nullptr;
    wxToggleButton* m_btnViewMode = nullptr;

    wxTreeCtrl* m_treeCtrl = nullptr;
    wxListCtrl* m_listCtrl = nullptr;

    // Right pane controls
    wxStaticText* m_lblKeyTitle = nullptr;
    wxStaticText* m_lblLineInfo = nullptr;
    wxStaticText* m_lblPrefixInfo = nullptr;
    wxStaticText* m_lblStatusNotice = nullptr;
    wxButton* m_btnMarkVerified = nullptr;
    wxButton* m_btnMarkNeedsUpdate = nullptr;
    wxButton* m_btnNextIncomplete = nullptr;

    wxScrolledWindow* m_scrollTrans = nullptr;
    std::vector<LangRowControls> m_langRows;

    wxDECLARE_EVENT_TABLE();
};

enum {
    ID_OPEN_FILE = wxID_HIGHEST + 1,
    ID_SAVE_FILE,
    ID_SAVE_FILE_AS,
    ID_UNDO,
    ID_REDO,
    ID_MARK_VERIFIED,
    ID_MARK_NEEDS_UPDATE,
    ID_BULK_ADD_KEYS,
    ID_NEXT_INCOMPLETE,
    ID_PREV_INCOMPLETE,
    ID_JUMP_KEY,
    ID_JUMP_LINE,
    ID_TOGGLE_VIEW_MODE,
    ID_SORT_CHOICE,
    ID_FILTER_CHOICE,
    ID_SEARCH_CTRL,
    ID_TREE_CTRL,
    ID_LIST_CTRL,
    ID_CHECK_HOTKEYS,
    ID_CHECK_INTEGRITY,
    ID_TOGGLE_SPELLCHECK,
    ID_SPELL_DICTIONARIES,
    ID_SPELL_TIMER,
    ID_AI_CONFIG,
    ID_AI_TRANSLATE_KEY,
    ID_AI_BATCH_TRANSLATE,
    ID_STATISTICS,
    ID_ROW_UPD_BASE = wxID_HIGHEST + 100,
    ID_ROW_COPY_BASE = wxID_HIGHEST + 200,
    ID_ROW_TEXT_BASE = wxID_HIGHEST + 300,
    ID_ROW_GT_BASE = wxID_HIGHEST + 400,
    ID_SPELL_SUGGEST_BASE = wxID_HIGHEST + 500,
    ID_ROW_AI_BASE = wxID_HIGHEST + 600,
};

} // namespace Far2lLng
