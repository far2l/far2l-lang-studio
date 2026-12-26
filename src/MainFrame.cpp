#include "MainFrame.h"
#include "FarLngParser.h"
#include <wx/msgdlg.h>
#include <wx/filedlg.h>
#include <wx/textdlg.h>
#include <wx/artprov.h>
#include <wx/utils.h>
#include <wx/settings.h>
#include <wx/dialog.h>
#include <wx/checkbox.h>
#include <wx/choicdlg.h>
#include <wx/checklst.h>
#include <wx/combobox.h>
#include <wx/progdlg.h>
#include <wx/spinctrl.h>
#include <atomic>
#include <map>
#include <set>
#include <thread>
#include <unordered_map>

namespace Far2lLng {

wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
    EVT_CLOSE(MainFrame::OnClose)
    EVT_MENU(ID_OPEN_FILE, MainFrame::OnOpenFile)
    EVT_MENU(ID_SAVE_FILE, MainFrame::OnSaveFile)
    EVT_MENU(ID_SAVE_FILE_AS, MainFrame::OnSaveFileAs)
    EVT_MENU(wxID_EXIT, MainFrame::OnExit)
    EVT_MENU(ID_UNDO, MainFrame::OnUndo)
    EVT_MENU(ID_REDO, MainFrame::OnRedo)
    EVT_MENU(ID_MARK_VERIFIED, MainFrame::OnMarkKeyVerified)
    EVT_MENU(ID_MARK_NEEDS_UPDATE, MainFrame::OnMarkKeyNeedsUpdate)
    EVT_MENU(ID_BULK_ADD_KEYS, MainFrame::OnBulkAddKeys)
    EVT_MENU(ID_NEXT_INCOMPLETE, MainFrame::OnNextIncomplete)
    EVT_MENU(ID_PREV_INCOMPLETE, MainFrame::OnPrevIncomplete)
    EVT_MENU(ID_JUMP_KEY, MainFrame::OnJumpToKey)
    EVT_MENU(ID_JUMP_LINE, MainFrame::OnJumpToLine)
    EVT_MENU(ID_TOGGLE_VIEW_MODE, MainFrame::OnToggleViewMode)
    EVT_MENU(ID_CHECK_HOTKEYS, MainFrame::OnCheckHotkeys)
    EVT_MENU(ID_CHECK_INTEGRITY, MainFrame::OnCheckIntegrity)
    EVT_MENU(ID_TOGGLE_SPELLCHECK, MainFrame::OnToggleSpellCheck)
    EVT_MENU(ID_SPELL_DICTIONARIES, MainFrame::OnShowSpellDictionaries)
    EVT_MENU(ID_AI_CONFIG, MainFrame::OnAiConfig)
    EVT_MENU(ID_AI_TRANSLATE_KEY, MainFrame::OnAiTranslateKey)
    EVT_MENU(ID_AI_BATCH_TRANSLATE, MainFrame::OnAiBatchTranslate)
    EVT_MENU(ID_STATISTICS, MainFrame::OnStatistics)
    EVT_MENU(wxID_ABOUT, MainFrame::OnAbout)
    EVT_TREE_SEL_CHANGED(ID_TREE_CTRL, MainFrame::OnTreeItemSelected)
    EVT_LIST_ITEM_SELECTED(ID_LIST_CTRL, MainFrame::OnListItemSelected)
    EVT_TEXT(ID_SEARCH_CTRL, MainFrame::OnSearchUpdated)
    EVT_CHOICE(ID_FILTER_CHOICE, MainFrame::OnFilterChanged)
    EVT_CHOICE(ID_SORT_CHOICE, MainFrame::OnSortChanged)
    EVT_TIMER(ID_SPELL_TIMER, MainFrame::OnSpellTimer)
wxEND_EVENT_TABLE()

MainFrame::MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size)
    : wxFrame(nullptr, wxID_ANY, title, pos, size)
    , m_baseTitle(title)
    , m_spellTimer(this, ID_SPELL_TIMER)
{
    m_aiConfig = AiConfig::LoadFromWxConfig();
    m_spellCheckEnabled = m_spellChecker.IsAvailable();
    m_defaultTextFg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    m_defaultTextBg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);

    InitMenuBar();
    InitToolBar();
    InitControls();
    InitStatusBar();

    SetMinSize(wxSize(800, 500));
}

void MainFrame::InitMenuBar() {
    auto* menuBar = new wxMenuBar();

    // File
    auto* menuFile = new wxMenu();
    menuFile->Append(ID_OPEN_FILE, "&Open Far2l .lng...\tCtrl+O");
    menuFile->Append(ID_SAVE_FILE, "&Save\tCtrl+S");
    menuFile->Append(ID_SAVE_FILE_AS, "Save &As...");
    menuFile->AppendSeparator();
    menuFile->Append(ID_STATISTICS, "File &Statistics...");
    menuFile->AppendSeparator();
    menuFile->Append(wxID_EXIT, "E&xit\tAlt+X");
    menuBar->Append(menuFile, "&File");

    // Edit
    auto* menuEdit = new wxMenu();
    menuEdit->Append(ID_UNDO, "&Undo\tCtrl+Z");
    menuEdit->Append(ID_REDO, "&Redo\tCtrl+Y");
    menuEdit->AppendSeparator();
    menuEdit->Append(ID_MARK_VERIFIED, "Mark Key as &Verified (Clear upd:)\tCtrl+Shift+C");
    menuEdit->Append(ID_MARK_NEEDS_UPDATE, "Tag Key as &Needs Update (upd:)\tCtrl+Shift+U");
    menuEdit->AppendSeparator();
    menuEdit->Append(ID_BULK_ADD_KEYS, "&Add Keys from Text (CSV/TSV)...\tCtrl+Shift+A");
    menuBar->Append(menuEdit, "&Edit");

    // View
    auto* menuView = new wxMenu();
    menuView->Append(ID_TOGGLE_VIEW_MODE, "Toggle &Tree / List View\tF8");
    menuBar->Append(menuView, "&View");

    // Navigate
    auto* menuNav = new wxMenu();
    menuNav->Append(ID_NEXT_INCOMPLETE, "&Next Incomplete Key\tF3");
    menuNav->Append(ID_PREV_INCOMPLETE, "&Previous Incomplete Key\tShift+F3");
    menuNav->AppendSeparator();
    menuNav->Append(ID_JUMP_KEY, "Jump to &Key...\tCtrl+K");
    menuNav->Append(ID_JUMP_LINE, "Jump to &Line Number...\tCtrl+G");
    menuBar->Append(menuNav, "&Navigate");

    // Translation / AI
    auto* menuAi = new wxMenu();
    menuAi->Append(ID_AI_CONFIG, "Configure &AI Provider & Model...\tCtrl+Shift+P");
    menuAi->AppendSeparator();
    menuAi->Append(ID_AI_TRANSLATE_KEY, "Translate Selected &Key (Missing Languages)\tCtrl+T");
    menuAi->Append(ID_AI_BATCH_TRANSLATE, "&Batch Translate Keys (AI)...\tCtrl+Shift+T");
    menuBar->Append(menuAi, "Trans&lation / AI");

    // Tools
    auto* menuTools = new wxMenu();
    menuTools->Append(ID_CHECK_HOTKEYS, "Check Hotkey &Accelerators (&X)...");
    menuTools->Append(ID_CHECK_INTEGRITY, "Validate Fixed-Structure &Integrity...");
    menuTools->AppendSeparator();
    auto* spellToggle = menuTools->AppendCheckItem(ID_TOGGLE_SPELLCHECK, "Enable Live &Spell Check (Enchant)");
    spellToggle->Check(m_spellCheckEnabled);
    menuTools->Append(ID_SPELL_DICTIONARIES, "Active Spell Check &Dictionaries...");
    menuBar->Append(menuTools, "&Tools");

    // Help
    auto* menuHelp = new wxMenu();
    menuHelp->Append(wxID_ABOUT, "&About Far2l Translation Editor...");
    menuBar->Append(menuHelp, "&Help");

    SetMenuBar(menuBar);
}

void MainFrame::InitToolBar() {
    auto* toolBar = CreateToolBar(wxTB_FLAT | wxTB_HORIZONTAL);
    toolBar->AddTool(ID_OPEN_FILE, "Open", wxArtProvider::GetBitmap(wxART_FILE_OPEN, wxART_TOOLBAR));
    toolBar->AddTool(ID_SAVE_FILE, "Save", wxArtProvider::GetBitmap(wxART_FILE_SAVE, wxART_TOOLBAR));
    toolBar->AddSeparator();
    toolBar->AddTool(ID_UNDO, "Undo", wxArtProvider::GetBitmap(wxART_UNDO, wxART_TOOLBAR));
    toolBar->AddTool(ID_REDO, "Redo", wxArtProvider::GetBitmap(wxART_REDO, wxART_TOOLBAR));
    toolBar->AddSeparator();
    toolBar->AddTool(ID_PREV_INCOMPLETE, "Previous Incomplete", wxArtProvider::GetBitmap(wxART_GO_UP, wxART_TOOLBAR));
    toolBar->AddTool(ID_NEXT_INCOMPLETE, "Next Incomplete", wxArtProvider::GetBitmap(wxART_GO_DOWN, wxART_TOOLBAR));
    toolBar->AddSeparator();
    toolBar->AddTool(ID_BULK_ADD_KEYS, "Add Keys", wxArtProvider::GetBitmap(wxART_NEW, wxART_TOOLBAR), "Bulk add keys from Key:/TSV/CSV text");
    toolBar->AddSeparator();
    toolBar->AddTool(ID_AI_TRANSLATE_KEY, "AI Key", wxArtProvider::GetBitmap(wxART_FIND_AND_REPLACE, wxART_TOOLBAR), "AI-translate missing languages for selected key");
    toolBar->AddTool(ID_AI_BATCH_TRANSLATE, "AI Batch", wxArtProvider::GetBitmap(wxART_LIST_VIEW, wxART_TOOLBAR), "Batch AI-translate multiple keys");
    toolBar->Realize();
}

void MainFrame::InitStatusBar() {
    CreateStatusBar(3);
    int widths[] = { -2, -1, 150 };
    SetStatusWidths(3, widths);
    SetStatusText("Ready", 0);
    SetStatusText("0 Keys", 1);
    SetStatusText("Synced", 2);
}

void MainFrame::InitControls() {
    m_mainSplitter = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE);

    // Left Panel (Navigation & Keys)
    m_leftPanel = new wxPanel(m_mainSplitter);
    auto* leftSizer = new wxBoxSizer(wxVERTICAL);

    // Search and Filters bar
    auto* filterBarSizer = new wxBoxSizer(wxHORIZONTAL);
    m_searchCtrl = new wxSearchCtrl(m_leftPanel, ID_SEARCH_CTRL, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_searchCtrl->ShowSearchButton(true);
    m_searchCtrl->ShowCancelButton(true);
    filterBarSizer->Add(m_searchCtrl, 1, wxEXPAND | wxRIGHT, 4);

    wxArrayString filterOptions;
    filterOptions.Add("All Keys");
    filterOptions.Add("Incomplete");
    filterOptions.Add("upd: Only");
    filterOptions.Add("Complete");
    m_filterChoice = new wxChoice(m_leftPanel, ID_FILTER_CHOICE, wxDefaultPosition, wxDefaultSize, filterOptions);
    m_filterChoice->SetSelection(0);
    filterBarSizer->Add(m_filterChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);

    wxArrayString sortOptions;
    sortOptions.Add("File Order");
    sortOptions.Add("Key (A-Z)");
    sortOptions.Add("Incomplete 1st");
    m_sortChoice = new wxChoice(m_leftPanel, ID_SORT_CHOICE, wxDefaultPosition, wxDefaultSize, sortOptions);
    m_sortChoice->SetSelection(0);
    filterBarSizer->Add(m_sortChoice, 0, wxALIGN_CENTER_VERTICAL);

    leftSizer->Add(filterBarSizer, 0, wxEXPAND | wxALL, 4);

    // Splitter for Tree and List inside Left Pane
    m_treeCtrl = new wxTreeCtrl(m_leftPanel, ID_TREE_CTRL, wxDefaultPosition, wxSize(-1, 160), wxTR_DEFAULT_STYLE | wxTR_HIDE_ROOT);
    leftSizer->Add(m_treeCtrl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

    m_listCtrl = new wxListCtrl(m_leftPanel, ID_LIST_CTRL, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    m_listCtrl->InsertColumn(0, "Key", wxLIST_FORMAT_LEFT, 150);
    m_listCtrl->InsertColumn(1, "Line", wxLIST_FORMAT_RIGHT, 50);
    m_listCtrl->InsertColumn(2, "Status", wxLIST_FORMAT_LEFT, 60);
    m_listCtrl->InsertColumn(3, "English Value", wxLIST_FORMAT_LEFT, 200);
    leftSizer->Add(m_listCtrl, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

    m_leftPanel->SetSizer(leftSizer);

    // Right Panel (Key & Translation Editor)
    m_rightPanel = new wxPanel(m_mainSplitter);
    auto* rightSizer = new wxBoxSizer(wxVERTICAL);

    // Header info box
    auto* headerPanel = new wxPanel(m_rightPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_THEME);
    auto* headerSizer = new wxBoxSizer(wxVERTICAL);

    auto* topRow = new wxBoxSizer(wxHORIZONTAL);
    m_lblKeyTitle = new wxStaticText(headerPanel, wxID_ANY, "No Key Selected");
    wxFont titleFont = m_lblKeyTitle->GetFont();
    titleFont.SetWeight(wxFONTWEIGHT_BOLD);
    titleFont.SetPointSize(titleFont.GetPointSize() + 2);
    m_lblKeyTitle->SetFont(titleFont);
    topRow->Add(m_lblKeyTitle, 1, wxALIGN_CENTER_VERTICAL);

    m_btnMarkVerified = new wxButton(headerPanel, wxID_ANY, "Mark Verified");
    m_btnMarkNeedsUpdate = new wxButton(headerPanel, wxID_ANY, "Tag upd:");
    m_btnNextIncomplete = new wxButton(headerPanel, wxID_ANY, "Next Incomplete >>");

    topRow->Add(m_btnMarkVerified, 0, wxRIGHT, 4);
    topRow->Add(m_btnMarkNeedsUpdate, 0, wxRIGHT, 4);
    topRow->Add(m_btnNextIncomplete, 0);
    headerSizer->Add(topRow, 0, wxEXPAND | wxALL, 6);

    auto* subRow = new wxBoxSizer(wxHORIZONTAL);
    m_lblLineInfo = new wxStaticText(headerPanel, wxID_ANY, "Line: -");
    m_lblPrefixInfo = new wxStaticText(headerPanel, wxID_ANY, "Prefix: -");
    m_lblStatusNotice = new wxStaticText(headerPanel, wxID_ANY, "Status: -");

    subRow->Add(m_lblLineInfo, 0, wxRIGHT, 12);
    subRow->Add(m_lblPrefixInfo, 0, wxRIGHT, 12);
    subRow->Add(m_lblStatusNotice, 1, wxEXPAND);
    headerSizer->Add(subRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    headerPanel->SetSizer(headerSizer);
    rightSizer->Add(headerPanel, 0, wxEXPAND | wxALL, 6);

    // Scrolled window with 9 translation rows
    m_scrollTrans = new wxScrolledWindow(m_rightPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
    m_scrollTrans->SetScrollRate(0, 10);
    auto* scrollSizer = new wxBoxSizer(wxVERTICAL);

    // Pre-allocate 9 rows (or up to 16)
    m_langRows.resize(9);
    for (size_t i = 0; i < 9; ++i) {
        auto* rowPanel = new wxPanel(m_scrollTrans, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_THEME);
        auto* rowSizer = new wxBoxSizer(wxVERTICAL);

        auto* metaRow = new wxBoxSizer(wxHORIZONTAL);
        m_langRows[i].labelId = new wxStaticText(rowPanel, wxID_ANY, wxString::Format("#%zu", i));
        m_langRows[i].labelName = new wxStaticText(rowPanel, wxID_ANY, "Language");
        wxFont boldFont = m_langRows[i].labelName->GetFont();
        boldFont.SetWeight(wxFONTWEIGHT_BOLD);
        m_langRows[i].labelName->SetFont(boldFont);

        m_langRows[i].labelDict = new wxStaticText(rowPanel, wxID_ANY, "");
        m_langRows[i].labelDict->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        m_langRows[i].labelHotkey = new wxStaticText(rowPanel, wxID_ANY, "");
        m_langRows[i].btnUpd = new wxToggleButton(rowPanel, ID_ROW_UPD_BASE + static_cast<int>(i), "upd:");

        metaRow->Add(m_langRows[i].labelId, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        metaRow->Add(m_langRows[i].labelName, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
        metaRow->Add(m_langRows[i].labelDict, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
        metaRow->Add(m_langRows[i].labelHotkey, 1, wxALIGN_CENTER_VERTICAL);
        metaRow->Add(m_langRows[i].btnUpd, 0, wxALIGN_CENTER_VERTICAL);
        rowSizer->Add(metaRow, 0, wxEXPAND | wxALL, 4);

        auto* editRow = new wxBoxSizer(wxHORIZONTAL);
        // Multiline + RICH2 is required on GTK3 for wxTextCtrl::SetStyle red wavy/dashed spellcheck underlines
        m_langRows[i].textCtrl = new wxTextCtrl(
            rowPanel,
            ID_ROW_TEXT_BASE + static_cast<int>(i),
            wxEmptyString,
            wxDefaultPosition,
            wxSize(-1, 36),
            wxTE_MULTILINE | wxTE_RICH2 | wxTE_PROCESS_ENTER | wxTE_BESTWRAP
        );
        m_langRows[i].btnAi = new wxButton(rowPanel, ID_ROW_AI_BASE + static_cast<int>(i), "AI", wxDefaultPosition, wxSize(42, -1));
        m_langRows[i].btnAi->SetToolTip("Translate this language from key name + English text using configured AI API");
        m_langRows[i].btnGoogleTranslate = new wxButton(rowPanel, ID_ROW_GT_BASE + static_cast<int>(i), "Google", wxDefaultPosition, wxSize(65, -1));
        m_langRows[i].btnGoogleTranslate->SetToolTip("Open translate.google.com to translate English text");
        m_langRows[i].btnCopyEnglish = new wxButton(rowPanel, ID_ROW_COPY_BASE + static_cast<int>(i), "Copy EN", wxDefaultPosition, wxSize(70, -1));

        editRow->Add(m_langRows[i].textCtrl, 1, wxEXPAND | wxRIGHT, 4);
        editRow->Add(m_langRows[i].btnAi, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
        editRow->Add(m_langRows[i].btnGoogleTranslate, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
        editRow->Add(m_langRows[i].btnCopyEnglish, 0, wxALIGN_CENTER_VERTICAL);
        rowSizer->Add(editRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

        rowPanel->SetSizer(rowSizer);
        scrollSizer->Add(rowPanel, 0, wxEXPAND | wxBOTTOM, 4);

        // Bind events
        m_langRows[i].btnUpd->Bind(wxEVT_TOGGLEBUTTON, &MainFrame::OnToggleUpdClicked, this);
        m_langRows[i].textCtrl->Bind(wxEVT_TEXT, &MainFrame::OnTranslationTextChange, this);
        m_langRows[i].textCtrl->Bind(wxEVT_TEXT_ENTER, &MainFrame::OnTranslationTextEnter, this);
        m_langRows[i].textCtrl->Bind(wxEVT_CONTEXT_MENU, &MainFrame::OnTranslationContextMenu, this);
        m_langRows[i].btnAi->Bind(wxEVT_BUTTON, &MainFrame::OnAiTranslateRowClicked, this);
        m_langRows[i].btnGoogleTranslate->Bind(wxEVT_BUTTON, &MainFrame::OnGoogleTranslateClicked, this);
        m_langRows[i].btnCopyEnglish->Bind(wxEVT_BUTTON, &MainFrame::OnCopyEnglishClicked, this);
    }

    m_scrollTrans->SetSizer(scrollSizer);
    rightSizer->Add(m_scrollTrans, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    m_rightPanel->SetSizer(rightSizer);

    // Connect right panel header buttons
    m_btnMarkVerified->Bind(wxEVT_BUTTON, &MainFrame::OnMarkKeyVerified, this);
    m_btnMarkNeedsUpdate->Bind(wxEVT_BUTTON, &MainFrame::OnMarkKeyNeedsUpdate, this);
    m_btnNextIncomplete->Bind(wxEVT_BUTTON, &MainFrame::OnNextIncomplete, this);

    m_mainSplitter->SplitVertically(m_leftPanel, m_rightPanel, 350);
}

bool MainFrame::LoadFile(const std::string& path) {
    std::string err;
    if (!FarLngParser::LoadFromFile(path, m_lngFile, err)) {
        wxMessageBox(wxString::FromUTF8(err), "Error Loading Far2l File", wxICON_ERROR | wxOK, this);
        return false;
    }

    m_undoStack.clear();
    m_redoStack.clear();
    SetModified(false);

    // Automatically probe and activate installed Enchant dictionaries for loaded languages
    m_spellChecker.ActivateDictionariesForLanguages(m_lngFile.languages);

    // Update language row titles, dictionary status, and action tooltips
    const size_t engIdx = FindEnglishLanguageIndex();
    for (size_t i = 0; i < m_langRows.size() && i < m_lngFile.languages.size(); ++i) {
        const auto& lang = m_lngFile.languages[i];
        m_langRows[i].labelId->SetLabel(wxString::Format("#%d %s", lang.id, lang.code));
        m_langRows[i].labelName->SetLabel(wxString::FromUTF8(lang.name + " (" + lang.description + ")"));

        std::string dictTag = m_spellChecker.GetActiveDictTag(lang.code);
        if (!dictTag.empty()) {
            m_langRows[i].labelDict->SetLabel(wxString::FromUTF8("dict: " + dictTag));
            m_langRows[i].labelDict->SetForegroundColour(wxColour(22, 130, 70));
        } else if (m_spellChecker.IsAvailable()) {
            m_langRows[i].labelDict->SetLabel("no dict");
            m_langRows[i].labelDict->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        } else {
            m_langRows[i].labelDict->SetLabel("");
        }

        const bool isEnglish = (i == engIdx);
        m_langRows[i].btnAi->Enable(!isEnglish);
        m_langRows[i].btnGoogleTranslate->Enable(!isEnglish);
        m_langRows[i].btnCopyEnglish->Enable(!isEnglish);
        if (!isEnglish) {
            m_langRows[i].btnAi->SetToolTip(
                wxString::FromUTF8("AI-translate to " + lang.name + " using key name + English source")
            );
            m_langRows[i].btnGoogleTranslate->SetToolTip(
                wxString::FromUTF8("Open translate.google.com (English -> " + lang.name + ")")
            );
        }
    }

    UpdateTreeCtrl();
    UpdateKeyList();

    if (!m_filteredIndices.empty()) {
        DisplaySelectedKey(m_filteredIndices[0]);
    }

    SetStatusText(wxString::Format("%zu Keys loaded", m_lngFile.blocks.size()), 1);
    SetStatusText("File loaded", 2);
    return true;
}

bool MainFrame::SaveFile(const std::string& path) {
    SaveCurrentKeyValues();
    std::string err;
    if (!FarLngParser::SaveToFile(path, m_lngFile, err)) {
        wxMessageBox(wxString::FromUTF8(err), "Save Error", wxICON_ERROR | wxOK, this);
        return false;
    }
    SetModified(false);
    SetStatusText("File saved", 2);
    return true;
}

void MainFrame::UpdateWindowTitle() {
    wxString title = m_isModified ? "* " + m_baseTitle : m_baseTitle;
    if (!m_lngFile.filePath.empty()) {
        title += " - " + wxString::FromUTF8(m_lngFile.filePath);
    }
    SetTitle(title);
}

void MainFrame::SetModified(bool modified) {
    if (m_isModified == modified) return;
    m_isModified = modified;
    UpdateWindowTitle();
    SetStatusText(modified ? "Modified" : "Synced", 2);
}

bool MainFrame::SaveFileInteractive() {
    if (m_lngFile.filePath.empty()) {
        wxFileDialog saveFileDialog(this, "Save Far2l Language File", "", "lang.inc",
            "Far2l files (*.lng;*.inc)|*.lng;*.inc|All files (*.*)|*.*",
            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (saveFileDialog.ShowModal() == wxID_CANCEL) {
            return false;
        }
        return SaveFile(saveFileDialog.GetPath().ToStdString());
    }
    return SaveFile(m_lngFile.filePath);
}

bool MainFrame::PromptSaveIfModified(const wxString& actionVerb) {
    if (!m_isModified) {
        return true;
    }

    wxMessageDialog dlg(
        this,
        "Your translations are modified.\nDo you want to save them before " + actionVerb + "?",
        "Unsaved Changes",
        wxYES_NO | wxCANCEL | wxICON_WARNING
    );
    dlg.SetYesNoCancelLabels("Save", "Don't Save", "Cancel");

    const int choice = dlg.ShowModal();
    if (choice == wxID_YES) {
        return SaveFileInteractive();
    }
    if (choice == wxID_NO) {
        return true;
    }
    return false;
}

void MainFrame::UpdateTreeCtrl() {
    m_treeCtrl->DeleteAllItems();
    auto rootId = m_treeCtrl->AddRoot("All");

    std::map<std::string, size_t> groupCounts;
    for (const auto& b : m_lngFile.blocks) {
        groupCounts[b.prefixGroup]++;
    }

    for (const auto& [grp, count] : groupCounts) {
        m_treeCtrl->AppendItem(rootId, wxString::Format("%s (%zu)", grp, count));
    }
    m_treeCtrl->ExpandAll();
}

void MainFrame::UpdateKeyList() {
    m_filteredIndices.clear();
    m_listCtrl->DeleteAllItems();

    wxString searchLower = m_searchTerm.Lower();

    for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
        const auto& b = m_lngFile.blocks[i];

        // Prefix filter
        if (!m_selectedPrefixGroup.IsEmpty() && b.prefixGroup != m_selectedPrefixGroup) {
            continue;
        }

        // Status filter
        if (m_filterStatus == FilterStatus::Incomplete && !b.hasIncomplete()) continue;
        if (m_filterStatus == FilterStatus::UpdOnly && b.updCount() == 0) continue;
        if (m_filterStatus == FilterStatus::EmptyOnly && b.emptyCount() == 0) continue;
        if (m_filterStatus == FilterStatus::Complete && b.hasIncomplete()) continue;

        // Search
        if (!searchLower.IsEmpty()) {
            wxString keyLower = wxString::FromUTF8(b.key).Lower();
            if (!keyLower.Contains(searchLower)) {
                continue;
            }
        }

        m_filteredIndices.push_back(i);
    }

    // Populate wxListCtrl
    for (size_t row = 0; row < m_filteredIndices.size(); ++row) {
        size_t bIdx = m_filteredIndices[row];
        const auto& b = m_lngFile.blocks[bIdx];

        long item = m_listCtrl->InsertItem(static_cast<long>(row), wxString::FromUTF8(b.key));
        m_listCtrl->SetItem(item, 1, wxString::Format("%zu", b.lineIndex));

        if (b.hasIncomplete()) {
            m_listCtrl->SetItem(item, 2, wxString::Format("%zu upd", b.updCount()));
            m_listCtrl->SetItemTextColour(item, wxColour(200, 100, 0));
        } else {
            m_listCtrl->SetItem(item, 2, "OK");
            m_listCtrl->SetItemTextColour(item, wxColour(0, 150, 0));
        }

        std::string engVal = b.translations.size() > 1 ? b.translations[1].text : "";
        m_listCtrl->SetItem(item, 3, wxString::FromUTF8(engVal));
        m_listCtrl->SetItemData(item, static_cast<long>(bIdx));
    }
}

void MainFrame::DisplaySelectedKey(size_t blockIndex) {
    if (blockIndex >= m_lngFile.blocks.size()) return;
    m_selectedBlockIndex = static_cast<int>(blockIndex);
    const auto& b = m_lngFile.blocks[blockIndex];

    m_lblKeyTitle->SetLabel(wxString::FromUTF8(b.key));
    m_lblLineInfo->SetLabel(wxString::Format("Line #%zu", b.lineIndex));
    m_lblPrefixInfo->SetLabel(wxString::FromUTF8("Prefix: " + b.prefixGroup));

    if (b.hasIncomplete()) {
        m_lblStatusNotice->SetLabel(wxString::Format("Incomplete: %zu upd tags, %zu empty", b.updCount(), b.emptyCount()));
        m_lblStatusNotice->SetForegroundColour(wxColour(200, 100, 0));
    } else {
        m_lblStatusNotice->SetLabel("All 9 languages verified");
        m_lblStatusNotice->SetForegroundColour(wxColour(0, 150, 0));
    }

    for (size_t i = 0; i < m_langRows.size(); ++i) {
        if (i < b.translations.size()) {
            const auto& t = b.translations[i];
            m_langRows[i].textCtrl->ChangeValue(wxString::FromUTF8(t.text));
            m_langRows[i].btnUpd->SetValue(t.isUpd);

            if (t.hotkey.has_value()) {
                m_langRows[i].labelHotkey->SetLabel(wxString::Format("Alt+%c", t.hotkey.value()));
            } else {
                m_langRows[i].labelHotkey->SetLabel("");
            }
        } else {
            m_langRows[i].textCtrl->ChangeValue("");
            m_langRows[i].btnUpd->SetValue(false);
            m_langRows[i].labelHotkey->SetLabel("");
        }
    }

    RunSpellCheckAllRows();
}

void MainFrame::SaveCurrentKeyValues() {
    if (m_selectedBlockIndex < 0 || static_cast<size_t>(m_selectedBlockIndex) >= m_lngFile.blocks.size()) {
        return;
    }
    auto& b = m_lngFile.blocks[m_selectedBlockIndex];

    for (size_t i = 0; i < m_langRows.size() && i < b.translations.size(); ++i) {
        std::string txt = m_langRows[i].textCtrl->GetValue().ToUTF8().data();
        bool isUpd = m_langRows[i].btnUpd->GetValue();
        b.translations[i].text = txt;
        b.translations[i].isUpd = isUpd;
        b.translations[i].isEmpty = txt.empty();
        b.translations[i].hotkey = FarLngParser::ExtractHotkey(txt);
    }
}

void MainFrame::OnOpenFile(wxCommandEvent& /*event*/) {
    if (!PromptSaveIfModified("opening another file")) {
        return;
    }
    wxFileDialog openFileDialog(this, "Open Far2l Language File", "", "",
        "Far2l files (*.lng;*.inc;*.m4)|*.lng;*.inc;*.m4|All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);

    if (openFileDialog.ShowModal() == wxID_CANCEL) return;
    LoadFile(openFileDialog.GetPath().ToStdString());
}

void MainFrame::OnSaveFile(wxCommandEvent& /*event*/) {
    SaveFileInteractive();
}

void MainFrame::OnSaveFileAs(wxCommandEvent& /*event*/) {
    wxFileDialog saveFileDialog(this, "Save Far2l Language File", "", "lang.inc",
        "Far2l files (*.lng;*.inc)|*.lng;*.inc|All files (*.*)|*.*",
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);

    if (saveFileDialog.ShowModal() == wxID_CANCEL) return;
    SaveFile(saveFileDialog.GetPath().ToStdString());
}

void MainFrame::OnExit(wxCommandEvent& /*event*/) {
    Close(false);
}

void MainFrame::OnClose(wxCloseEvent& event) {
    if (event.CanVeto() && !PromptSaveIfModified("exiting")) {
        event.Veto();
        return;
    }
    event.Skip();
}

void MainFrame::OnUndo(wxCommandEvent& /*event*/) {
    if (!m_undoStack.empty()) {
        m_redoStack.push_back(m_lngFile);
        m_lngFile = m_undoStack.back();
        m_undoStack.pop_back();
        UpdateKeyList();
        if (m_selectedBlockIndex >= 0) DisplaySelectedKey(m_selectedBlockIndex);
    }
}

void MainFrame::OnRedo(wxCommandEvent& /*event*/) {
    if (!m_redoStack.empty()) {
        m_undoStack.push_back(m_lngFile);
        m_lngFile = m_redoStack.back();
        m_redoStack.pop_back();
        UpdateKeyList();
        if (m_selectedBlockIndex >= 0) DisplaySelectedKey(m_selectedBlockIndex);
    }
}

void MainFrame::OnMarkKeyVerified(wxCommandEvent& /*event*/) {
    if (m_selectedBlockIndex < 0) return;
    SaveCurrentKeyValues();
    auto& b = m_lngFile.blocks[m_selectedBlockIndex];
    for (auto& t : b.translations) {
        t.isUpd = false;
    }
    DisplaySelectedKey(m_selectedBlockIndex);
    SetModified(true);
}

void MainFrame::OnMarkKeyNeedsUpdate(wxCommandEvent& /*event*/) {
    if (m_selectedBlockIndex < 0) return;
    SaveCurrentKeyValues();
    auto& b = m_lngFile.blocks[m_selectedBlockIndex];
    for (size_t i = 0; i < b.translations.size(); ++i) {
        if (i != 1) b.translations[i].isUpd = true; // keep English clean
    }
    DisplaySelectedKey(m_selectedBlockIndex);
    SetModified(true);
}

void MainFrame::OnBulkAddKeys(wxCommandEvent& /*event*/) {
    if (m_lngFile.languages.empty()) {
        wxMessageBox("Please load a Far2l .lng/lang.inc file first.", "Add Keys", wxICON_INFORMATION | wxOK, this);
        return;
    }

    SaveCurrentKeyValues();

    wxDialog dlg(this, wxID_ANY, "Bulk Add New Keys (Key: / TSV / CSV)",
                 wxDefaultPosition, wxSize(640, 500),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* topSizer = new wxBoxSizer(wxVERTICAL);

    auto* hint = new wxStaticText(&dlg, wxID_ANY,
        "Paste one key per line:  Key: Base text   |   Key<TAB>Base text   |   Key, \"Base text\"\n"
        "Non-base languages will be tagged with upd: so you can translate them afterwards.");
    topSizer->Add(hint, 0, wxALL, 8);

    auto* optsSizer = new wxBoxSizer(wxHORIZONTAL);
    optsSizer->Add(new wxStaticText(&dlg, wxID_ANY, "Format:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    wxArrayString fmtChoices;
    fmtChoices.Add("Auto-detect");
    fmtChoices.Add("Colon (Key: text)");
    fmtChoices.Add("Tab-separated (TSV)");
    fmtChoices.Add("Comma-separated (CSV)");
    auto* choiceFormat = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, fmtChoices);
    choiceFormat->SetSelection(0);
    optsSizer->Add(choiceFormat, 0, wxRIGHT, 12);

    optsSizer->Add(new wxStaticText(&dlg, wxID_ANY, "Base Language:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    wxArrayString langChoices;
    const size_t engIdx = FindEnglishLanguageIndex();
    for (const auto& l : m_lngFile.languages) {
        langChoices.Add(wxString::Format("#%d %s (%s)", l.id, l.name, l.code));
    }
    auto* choiceBaseLang = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, langChoices);
    choiceBaseLang->SetSelection(static_cast<int>(engIdx));
    optsSizer->Add(choiceBaseLang, 0, wxRIGHT, 12);

    auto* chkLabel = new wxCheckBox(&dlg, wxID_ANY, "Add l: label");
    auto* chkBeforeLast = new wxCheckBox(&dlg, wxID_ANY, "Before \"#Must be the last\"");
    bool hasMustBeLast = false;
    if (!m_lngFile.blocks.empty()) {
        for (const auto& c : m_lngFile.blocks.back().commentsBefore) {
            if (wxString::FromUTF8(c).Lower().Contains("must be the last")) {
                hasMustBeLast = true;
                break;
            }
        }
    }
    chkBeforeLast->SetValue(hasMustBeLast);
    chkBeforeLast->Enable(hasMustBeLast);

    optsSizer->Add(chkLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    optsSizer->Add(chkBeforeLast, 0, wxALIGN_CENTER_VERTICAL);
    topSizer->Add(optsSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    auto* txtInput = new wxTextCtrl(&dlg, wxID_ANY,
        wxEmptyString, wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_DONTWRAP);
    txtInput->SetHint("NewFunKey1: Open folder\nNewFunKey2: &Close tab\n");
    wxFont monoFont(10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    txtInput->SetFont(monoFont);
    topSizer->Add(txtInput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    auto* lblPreview = new wxStaticText(&dlg, wxID_ANY, "0 ready, 0 skipped");
    auto* previewRow = new wxBoxSizer(wxHORIZONTAL);
    auto* btnPreview = new wxButton(&dlg, wxID_ANY, "Validate / Preview");
    auto* chkAutoAi = new wxCheckBox(&dlg, wxID_ANY, "Auto-translate with AI");
    auto* btnGoogleBatch = new wxButton(&dlg, wxID_ANY, "Open Base Texts in Google Translate...");
    previewRow->Add(btnPreview, 0, wxRIGHT, 8);
    previewRow->Add(lblPreview, 1, wxALIGN_CENTER_VERTICAL);
    previewRow->Add(chkAutoAi, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    previewRow->Add(btnGoogleBatch, 0);
    topSizer->Add(previewRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    auto* btnSizer = dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL);
    topSizer->Add(btnSizer, 0, wxEXPAND | wxALL, 8);

    auto parseCurrent = [&]() {
        auto mode = static_cast<FarLngParser::BulkDelimiterMode>(choiceFormat->GetSelection());
        auto utf8Buf = txtInput->GetValue().ToUTF8();
        std::string utf8Input(utf8Buf.data() ? utf8Buf.data() : "", utf8Buf.length());
        return FarLngParser::ParseBulkKeys(utf8Input, mode, m_lngFile.blocks);
    };

    auto updatePreview = [&]() {
        const auto rows = parseCurrent();
        size_t okCount = 0;
        size_t skipCount = 0;
        for (const auto& r : rows) {
            if (r.valid) ++okCount;
            else ++skipCount;
        }
        lblPreview->SetLabel(wxString::Format("%zu ready, %zu skipped (duplicate/invalid)", okCount, skipCount));
    };

    btnPreview->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { updatePreview(); });
    txtInput->Bind(wxEVT_TEXT, [&](wxCommandEvent&) { updatePreview(); });
    choiceFormat->Bind(wxEVT_CHOICE, [&](wxCommandEvent&) { updatePreview(); });

    btnGoogleBatch->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) {
        const auto rows = parseCurrent();
        std::string joined;
        for (const auto& r : rows) {
            if (r.valid && !r.baseText.empty()) {
                if (!joined.empty()) joined.push_back('\n');
                joined += r.baseText;
            }
        }
        if (joined.empty()) {
            wxMessageBox("Paste at least one valid key first.", "Google Translate", wxICON_INFORMATION | wxOK, &dlg);
            return;
        }
        const int baseSel = choiceBaseLang->GetSelection();
        const std::string srcCode = (baseSel >= 0 && static_cast<size_t>(baseSel) < m_lngFile.languages.size())
            ? m_lngFile.languages[baseSel].code : "en";
        wxArrayString targetChoices;
        std::vector<std::string> targetCodes;
        for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
            if (static_cast<int>(i) == baseSel) continue;
            targetChoices.Add(wxString::FromUTF8(m_lngFile.languages[i].name + " (" + m_lngFile.languages[i].code + ")"));
            targetCodes.push_back(m_lngFile.languages[i].code);
        }
        if (targetChoices.IsEmpty()) return;
        wxSingleChoiceDialog langDlg(&dlg, "Choose target language for Google Translate:", "Google Translate", targetChoices);
        if (langDlg.ShowModal() == wxID_OK) {
            std::string url = FarLngParser::BuildGoogleTranslateUrl(joined, targetCodes[langDlg.GetSelection()], srcCode);
            wxLaunchDefaultBrowser(wxString::FromUTF8(url));
        }
    });

    dlg.SetSizer(topSizer);
    dlg.CentreOnParent();

    if (dlg.ShowModal() != wxID_OK) {
        return;
    }

    const auto parsed = parseCurrent();
    std::vector<KeyBlock> newBlocks;
    const int baseSel = choiceBaseLang->GetSelection();
    const size_t baseIdx = (baseSel >= 0 && static_cast<size_t>(baseSel) < m_lngFile.languages.size())
        ? static_cast<size_t>(baseSel) : engIdx;

    const size_t baseLine = (chkBeforeLast->GetValue() && !m_lngFile.blocks.empty())
        ? m_lngFile.blocks.back().lineIndex
        : (m_lngFile.blocks.empty() ? 1 : m_lngFile.blocks.back().lineIndex + m_lngFile.languages.size() + 2);

    for (const auto& entry : parsed) {
        if (!entry.valid) continue;

        KeyBlock block;
        block.id = entry.key + "_" + std::to_string(baseLine + newBlocks.size());
        block.key = entry.key;
        if (chkLabel->GetValue()) {
            block.labels.push_back("l:");
        }
        block.lineIndex = baseLine + newBlocks.size() * (m_lngFile.languages.size() + 2);
        block.prefixGroup = FarLngParser::DetectPrefixGroup(entry.key);

        for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
            TranslationValue tv;
            tv.text = entry.baseText;
            tv.isUpd = (i != baseIdx);
            tv.isEmpty = entry.baseText.empty();
            tv.hotkey = FarLngParser::ExtractHotkey(entry.baseText);
            tv.rawLine = FarLngParser::FormatTranslationLine(tv);
            block.translations.push_back(std::move(tv));
        }

        newBlocks.push_back(std::move(block));
    }

    if (newBlocks.empty()) {
        wxMessageBox("No valid new keys to add.", "Add Keys", wxICON_INFORMATION | wxOK, this);
        return;
    }

    m_undoStack.push_back(m_lngFile);
    m_redoStack.clear();

    size_t firstNewIdx = m_lngFile.blocks.size();
    if (chkBeforeLast->GetValue() && !m_lngFile.blocks.empty()) {
        firstNewIdx = m_lngFile.blocks.size() - 1;
        m_lngFile.blocks.back().lineIndex = baseLine + newBlocks.size() * (m_lngFile.languages.size() + 2);
        auto insertIt = m_lngFile.blocks.end() - 1;
        m_lngFile.blocks.insert(insertIt, newBlocks.begin(), newBlocks.end());
    } else {
        m_lngFile.blocks.insert(m_lngFile.blocks.end(), newBlocks.begin(), newBlocks.end());
    }

    SetModified(true);
    m_selectedPrefixGroup.Clear();
    m_filterStatus = FilterStatus::All;
    m_filterChoice->SetSelection(0);
    m_searchTerm.Clear();
    m_searchCtrl->ChangeValue("");
    UpdateTreeCtrl();
    UpdateKeyList();
    DisplaySelectedKey(firstNewIdx);
    SetStatusText(wxString::Format("%zu Keys loaded", m_lngFile.blocks.size()), 1);
    SetStatusText(wxString::Format("Added %zu new key(s)", newBlocks.size()), 0);

    if (chkAutoAi->GetValue()) {
        std::vector<size_t> addedIndices;
        for (size_t i = 0; i < newBlocks.size(); ++i) {
            addedIndices.push_back(firstNewIdx + i);
        }
        std::vector<LanguageDef> targetLangs;
        for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
            if (i != baseIdx) targetLangs.push_back(m_lngFile.languages[i]);
        }
        if (!targetLangs.empty()) {
            RunBatchTranslateIndices(addedIndices, targetLangs, true);
        }
    }
}

void MainFrame::OnNextIncomplete(wxCommandEvent& /*event*/) {
    SaveCurrentKeyValues();
    if (m_lngFile.blocks.empty()) return;

    size_t start = (m_selectedBlockIndex >= 0) ? m_selectedBlockIndex + 1 : 0;
    for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
        size_t idx = (start + i) % m_lngFile.blocks.size();
        if (m_lngFile.blocks[idx].hasIncomplete()) {
            DisplaySelectedKey(idx);
            // Select in list if present
            for (size_t r = 0; r < m_filteredIndices.size(); ++r) {
                if (m_filteredIndices[r] == idx) {
                    m_listCtrl->SetItemState(static_cast<long>(r), wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
                    m_listCtrl->EnsureVisible(static_cast<long>(r));
                    break;
                }
            }
            return;
        }
    }
    wxMessageBox("No more incomplete keys found!", "Navigation", wxICON_INFORMATION | wxOK, this);
}

void MainFrame::OnPrevIncomplete(wxCommandEvent& /*event*/) {
    SaveCurrentKeyValues();
    if (m_lngFile.blocks.empty()) return;

    size_t count = m_lngFile.blocks.size();
    size_t cur = (m_selectedBlockIndex > 0) ? m_selectedBlockIndex - 1 : count - 1;

    for (size_t i = 0; i < count; ++i) {
        size_t idx = (cur + count - i) % count;
        if (m_lngFile.blocks[idx].hasIncomplete()) {
            DisplaySelectedKey(idx);
            for (size_t r = 0; r < m_filteredIndices.size(); ++r) {
                if (m_filteredIndices[r] == idx) {
                    m_listCtrl->SetItemState(static_cast<long>(r), wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
                    m_listCtrl->EnsureVisible(static_cast<long>(r));
                    break;
                }
            }
            return;
        }
    }
    wxMessageBox("No more incomplete keys found!", "Navigation", wxICON_INFORMATION | wxOK, this);
}

void MainFrame::OnJumpToKey(wxCommandEvent& /*event*/) {
    wxTextEntryDialog dlg(this, "Enter Key Name (e.g. PanelSortName):", "Jump to Key");
    if (dlg.ShowModal() == wxID_OK) {
        wxString query = dlg.GetValue().Lower();
        for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
            if (wxString::FromUTF8(m_lngFile.blocks[i].key).Lower().Contains(query)) {
                DisplaySelectedKey(i);
                return;
            }
        }
        wxMessageBox("Key not found.", "Search", wxICON_WARNING | wxOK, this);
    }
}

void MainFrame::OnJumpToLine(wxCommandEvent& /*event*/) {
    wxTextEntryDialog dlg(this, "Enter Far2l file line number:", "Jump to Line");
    if (dlg.ShowModal() == wxID_OK) {
        long line = 0;
        if (dlg.GetValue().ToLong(&line)) {
            for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
                if (m_lngFile.blocks[i].lineIndex >= static_cast<size_t>(line)) {
                    DisplaySelectedKey(i);
                    return;
                }
            }
        }
    }
}

void MainFrame::OnToggleViewMode(wxCommandEvent& /*event*/) {
    bool isVisible = m_treeCtrl->IsShown();
    m_treeCtrl->Show(!isVisible);
    m_leftPanel->Layout();
}

void MainFrame::OnSortChanged(wxCommandEvent& /*event*/) {
    m_sortMode = static_cast<SortMode>(m_sortChoice->GetSelection());
    UpdateKeyList();
}

void MainFrame::OnFilterChanged(wxCommandEvent& /*event*/) {
    m_filterStatus = static_cast<FilterStatus>(m_filterChoice->GetSelection());
    UpdateKeyList();
}

void MainFrame::OnSearchUpdated(wxCommandEvent& /*event*/) {
    m_searchTerm = m_searchCtrl->GetValue();
    UpdateKeyList();
}

void MainFrame::OnTreeItemSelected(wxTreeEvent& event) {
    wxTreeItemId item = event.GetItem();
    if (!item.IsOk() || item == m_treeCtrl->GetRootItem()) {
        m_selectedPrefixGroup.Clear();
    } else {
        wxString text = m_treeCtrl->GetItemText(item);
        auto paren = text.Find(" (");
        if (paren != wxNOT_FOUND) {
            m_selectedPrefixGroup = text.SubString(0, paren - 1);
        } else {
            m_selectedPrefixGroup = text;
        }
    }
    UpdateKeyList();
}

void MainFrame::OnListItemSelected(wxListEvent& event) {
    long item = event.GetIndex();
    size_t blockIdx = static_cast<size_t>(m_listCtrl->GetItemData(item));
    SaveCurrentKeyValues();
    DisplaySelectedKey(blockIdx);
}

void MainFrame::OnTranslationTextChange(wxCommandEvent& /*event*/) {
    if (m_isApplyingStyle) {
        return;
    }
    SetModified(true);
    if (m_spellCheckEnabled) {
        // Debounce live spell checking while typing
        m_spellTimer.StartOnce(350);
    }
}

void MainFrame::OnTranslationTextEnter(wxCommandEvent& event) {
    // Advance focus to the next language row instead of inserting a raw newline into a Far2l string
    int row = event.GetId() - ID_ROW_TEXT_BASE;
    if (row >= 0 && static_cast<size_t>(row + 1) < m_langRows.size()) {
        m_langRows[row + 1].textCtrl->SetFocus();
    }
}

void MainFrame::OnSpellTimer(wxTimerEvent& /*event*/) {
    RunSpellCheckAllRows();
}

void MainFrame::ApplySpellCheckToRow(size_t rowIndex) {
    if (rowIndex >= m_langRows.size() || !m_langRows[rowIndex].textCtrl) {
        return;
    }

    wxTextCtrl* ctrl = m_langRows[rowIndex].textCtrl;
    const wxString text = ctrl->GetValue();
    if (text.IsEmpty()) {
        return;
    }

    m_isApplyingStyle = true;

    // Reset full range to default text appearance
    wxTextAttr normalAttr;
    normalAttr.SetTextColour(m_defaultTextFg);
    normalAttr.SetBackgroundColour(m_defaultTextBg);
#if wxCHECK_VERSION(3, 1, 3)
    normalAttr.SetFontUnderlined(wxTEXT_ATTR_UNDERLINE_NONE);
#else
    normalAttr.SetFontUnderlined(false);
#endif
    ctrl->SetStyle(0, static_cast<long>(text.length()), normalAttr);

    if (m_spellCheckEnabled && rowIndex < m_lngFile.languages.size()) {
        const std::string& langCode = m_lngFile.languages[rowIndex].code;
        if (m_spellChecker.HasDictionary(langCode)) {
            const auto misspelled = m_spellChecker.CheckText(text, langCode);
            if (!misspelled.empty()) {
                wxTextAttr typoAttr;
                typoAttr.SetTextColour(wxColour(185, 28, 28));
#if wxCHECK_VERSION(3, 1, 3)
                // Red wavy / special spellcheck underline supported natively on GTK3 / MSW (wxWidgets 3.1.3+)
                typoAttr.SetFontUnderlined(wxTEXT_ATTR_UNDERLINE_SPECIAL, wxColour(220, 38, 38));
#else
                // Universal fallback for wxWidgets 3.0
                typoAttr.SetFontUnderlined(true);
                typoAttr.SetBackgroundColour(wxColour(254, 226, 226));
#endif
                for (const auto& span : misspelled) {
                    ctrl->SetStyle(span.start, span.end, typoAttr);
                }
            }
        }
    }

    m_isApplyingStyle = false;
}

void MainFrame::RunSpellCheckAllRows() {
    for (size_t i = 0; i < m_langRows.size(); ++i) {
        ApplySpellCheckToRow(i);
    }
}

void MainFrame::OnTranslationContextMenu(wxContextMenuEvent& event) {
    auto* ctrl = dynamic_cast<wxTextCtrl*>(event.GetEventObject());
    if (!ctrl) {
        event.Skip();
        return;
    }

    int row = ctrl->GetId() - ID_ROW_TEXT_BASE;
    if (row < 0 || static_cast<size_t>(row) >= m_lngFile.languages.size()) {
        event.Skip();
        return;
    }

    wxMenu menu;
    const std::string& langCode = m_lngFile.languages[row].code;
    long wordStart = 0;
    long wordEnd = 0;
    std::string cleanWord;
    std::vector<std::string> suggestions;

    if (m_spellCheckEnabled && m_spellChecker.HasDictionary(langCode)) {
        const wxString text = ctrl->GetValue();
        long caretPos = ctrl->GetInsertionPoint();
        if (SpellChecker::FindWordAtPosition(text, caretPos, wordStart, wordEnd, cleanWord)) {
            if (!m_spellChecker.CheckWord(cleanWord, langCode)) {
                suggestions = m_spellChecker.Suggest(cleanWord, langCode, 6);
                if (!suggestions.empty()) {
                    for (size_t i = 0; i < suggestions.size(); ++i) {
                        menu.Append(ID_SPELL_SUGGEST_BASE + static_cast<int>(i),
                                    wxString::FromUTF8(suggestions[i]));
                    }
                } else {
                    auto* item = menu.Append(wxID_ANY, "(No spelling suggestions)");
                    item->Enable(false);
                }
                menu.AppendSeparator();
            }
        }
    }

    menu.Append(wxID_CUT, "Cu&t");
    menu.Append(wxID_COPY, "&Copy");
    menu.Append(wxID_PASTE, "&Paste");
    menu.AppendSeparator();
    menu.Append(wxID_SELECTALL, "Select &All");

    menu.Bind(wxEVT_MENU, [this, ctrl, row, wordStart, wordEnd, suggestions](wxCommandEvent& cmdEvt) {
        const int id = cmdEvt.GetId();
        if (id >= ID_SPELL_SUGGEST_BASE &&
            static_cast<size_t>(id - ID_SPELL_SUGGEST_BASE) < suggestions.size()) {
            const wxString replacement = wxString::FromUTF8(suggestions[id - ID_SPELL_SUGGEST_BASE]);
            ctrl->Replace(wordStart, wordEnd, replacement);
            SetModified(true);
            ApplySpellCheckToRow(static_cast<size_t>(row));
        } else if (id == wxID_CUT) {
            ctrl->Cut();
        } else if (id == wxID_COPY) {
            ctrl->Copy();
        } else if (id == wxID_PASTE) {
            ctrl->Paste();
        } else if (id == wxID_SELECTALL) {
            ctrl->SelectAll();
        }
    });

    ctrl->PopupMenu(&menu);
}

void MainFrame::OnToggleUpdClicked(wxCommandEvent& /*event*/) {
    SetModified(true);
}

size_t MainFrame::FindEnglishLanguageIndex() const {
    for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
        if (m_lngFile.languages[i].code == "en" || m_lngFile.languages[i].id == 1) {
            return i;
        }
    }
    return m_lngFile.languages.size() > 1 ? 1 : 0;
}

void MainFrame::OnGoogleTranslateClicked(wxCommandEvent& event) {
    int row = event.GetId() - ID_ROW_GT_BASE;
    if (row < 0 || static_cast<size_t>(row) >= m_langRows.size()) {
        return;
    }

    const size_t engIdx = FindEnglishLanguageIndex();
    if (engIdx >= m_langRows.size()) {
        return;
    }

    wxString engWx = m_langRows[engIdx].textCtrl->GetValue();
    if (engWx.IsEmpty()) {
        wxMessageBox("English source text is empty.", "Google Translate", wxICON_INFORMATION | wxOK, this);
        return;
    }

    std::string targetCode;
    if (static_cast<size_t>(row) < m_lngFile.languages.size()) {
        targetCode = m_lngFile.languages[row].code;
    } else {
        return;
    }

    std::string engText = std::string(engWx.ToUTF8().data());
    std::string url = FarLngParser::BuildGoogleTranslateUrl(engText, targetCode, "en");
    if (!wxLaunchDefaultBrowser(wxString::FromUTF8(url))) {
        wxMessageBox("Failed to launch default web browser.", "Google Translate", wxICON_ERROR | wxOK, this);
    }
}

void MainFrame::OnCopyEnglishClicked(wxCommandEvent& event) {
    int row = event.GetId() - ID_ROW_COPY_BASE;
    const size_t engIdx = FindEnglishLanguageIndex();
    if (row >= 0 && static_cast<size_t>(row) < m_langRows.size() && engIdx < m_langRows.size()) {
        wxString eng = m_langRows[engIdx].textCtrl->GetValue();
        m_langRows[row].textCtrl->SetValue(eng);
        m_langRows[row].btnUpd->SetValue(true);
        SetModified(true);
    }
}

void MainFrame::OnCheckHotkeys(wxCommandEvent& /*event*/) {
    size_t missingCount = 0;
    for (const auto& b : m_lngFile.blocks) {
        if (b.translations.size() > 1 && b.translations[1].hotkey.has_value()) {
            for (size_t i = 0; i < b.translations.size(); ++i) {
                if (i != 1 && !b.translations[i].isEmpty && !b.translations[i].hotkey.has_value()) {
                    missingCount++;
                }
            }
        }
    }

    wxMessageBox(wxString::Format(
        "Hotkey Accelerator Analysis:\n\n"
        "Found %zu language translations missing an accelerator hotkey (&) where the English source has one.\n"
        "Ensure all dialog items preserve Alt+ hotkey navigation.", missingCount),
        "Accelerator Check", wxICON_INFORMATION | wxOK, this);
}

void MainFrame::OnCheckIntegrity(wxCommandEvent& /*event*/) {
    size_t expected = m_lngFile.languages.size();
    size_t violations = 0;
    for (const auto& b : m_lngFile.blocks) {
        if (b.translations.size() != expected) violations++;
    }

    if (violations == 0) {
        wxMessageBox(wxString::Format(
            "File Structure Integrity Verified!\n\n"
            "All %zu keys have exactly %zu sequential translation lines.\n"
            "The file will compile correctly in Far2l's Perl/M4 pipeline.",
            m_lngFile.blocks.size(), expected), "Integrity Verified", wxICON_INFORMATION | wxOK, this);
    } else {
        wxMessageBox(wxString::Format("Warning: %zu blocks do not match the expected %zu languages.", violations, expected),
            "Integrity Warning", wxICON_WARNING | wxOK, this);
    }
}

void MainFrame::OnToggleSpellCheck(wxCommandEvent& event) {
    m_spellCheckEnabled = event.IsChecked();
    if (m_spellCheckEnabled && !m_spellChecker.IsAvailable()) {
        m_spellCheckEnabled = false;
        if (auto* mb = GetMenuBar()) {
            mb->Check(ID_TOGGLE_SPELLCHECK, false);
        }
        wxMessageBox(
            "Local spell checking is not compiled in this build.\n"
            "Install libenchant-2-dev (and Hunspell dictionaries) and rebuild with CMake.",
            "Spell Check Unavailable", wxICON_INFORMATION | wxOK, this);
        return;
    }
    RunSpellCheckAllRows();
}

void MainFrame::OnShowSpellDictionaries(wxCommandEvent& /*event*/) {
    wxString msg = wxString::Format("Backend: %s\n\n", m_spellChecker.BackendName());
    if (!m_lngFile.languages.empty()) {
        const auto summary = m_spellChecker.GetActiveLanguageSummary(m_lngFile.languages);
        for (const auto& line : summary) {
            msg += wxString::FromUTF8("  • " + line + "\n");
        }
    } else {
        msg += "Load a Far2l .lng/lang.inc file to inspect active language dictionaries.\n";
    }
    msg += "\nUbuntu/Debian dictionary packages:\n"
           "  sudo apt install libenchant-2-dev hunspell-en-us hunspell-ru \\\n"
           "    hunspell-cs hunspell-de-de hunspell-hu hunspell-pl \\\n"
           "    hunspell-es hunspell-uk hunspell-be";
    wxMessageBox(msg, "Active Spell Check Dictionaries", wxICON_INFORMATION | wxOK, this);
}

void MainFrame::OnStatistics(wxCommandEvent& /*event*/) {
    size_t total = m_lngFile.blocks.size();
    size_t incomplete = 0;
    size_t totalUpd = 0;

    for (const auto& b : m_lngFile.blocks) {
        if (b.hasIncomplete()) incomplete++;
        totalUpd += b.updCount();
    }

    wxString msg = wxString::Format(
        "Far2l Translation Statistics:\n\n"
        "Total Keys: %zu\n"
        "Verified Keys: %zu (%zu%%)\n"
        "Incomplete Keys: %zu\n"
        "Total 'upd:' tags: %zu\n"
        "Languages: %zu\n\n"
        "File: %s",
        total, total - incomplete, total > 0 ? ((total - incomplete) * 100 / total) : 100,
        incomplete, totalUpd, m_lngFile.languages.size(), m_lngFile.hppFileName);

    wxMessageBox(msg, "File Statistics", wxICON_INFORMATION | wxOK, this);
}

void MainFrame::OnAiConfig(wxCommandEvent& /*event*/) {
    wxDialog dlg(this, wxID_ANY, "AI Translation API Settings",
                 wxDefaultPosition, wxSize(560, 440),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* topSizer = new wxBoxSizer(wxVERTICAL);

    auto* statusLbl = new wxStaticText(&dlg, wxID_ANY,
        wxString::FromUTF8("HTTP Backend: " + AiTranslator::BackendStatus()));
    statusLbl->SetForegroundColour(AiTranslator::IsHttpAvailable()
        ? wxColour(22, 130, 70)
        : wxColour(185, 28, 28));
    topSizer->Add(statusLbl, 0, wxALL, 10);

    auto* grid = new wxFlexGridSizer(2, 8, 10);
    grid->AddGrowableCol(1, 1);

    // Provider protocol
    grid->Add(new wxStaticText(&dlg, wxID_ANY, "Provider Protocol:"), 0, wxALIGN_CENTER_VERTICAL);
    wxArrayString providerChoices;
    providerChoices.Add("OpenAI-Compatible (OpenAI / OpenRouter / Ollama / vLLM)");
    providerChoices.Add("Google Gemini REST API");
    auto* choiceProvider = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, providerChoices);
    choiceProvider->SetSelection(static_cast<int>(m_aiConfig.provider));
    grid->Add(choiceProvider, 1, wxEXPAND);

    // Base URL
    grid->Add(new wxStaticText(&dlg, wxID_ANY, "API Base URL:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* txtUrl = new wxTextCtrl(&dlg, wxID_ANY, wxString::FromUTF8(m_aiConfig.baseUrl));
    grid->Add(txtUrl, 1, wxEXPAND);

    // API Key (masked + toggle show)
    grid->Add(new wxStaticText(&dlg, wxID_ANY, "API Key:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* keyRow = new wxBoxSizer(wxHORIZONTAL);
    auto* txtKeyHidden = new wxTextCtrl(&dlg, wxID_ANY, wxString::FromUTF8(m_aiConfig.apiKey),
                                        wxDefaultPosition, wxDefaultSize, wxTE_PASSWORD);
    auto* txtKeyShown = new wxTextCtrl(&dlg, wxID_ANY, wxString::FromUTF8(m_aiConfig.apiKey));
    txtKeyShown->Hide();
    auto* chkShowKey = new wxCheckBox(&dlg, wxID_ANY, "Show");
    keyRow->Add(txtKeyHidden, 1, wxEXPAND | wxRIGHT, 6);
    keyRow->Add(txtKeyShown, 1, wxEXPAND | wxRIGHT, 6);
    keyRow->Add(chkShowKey, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(keyRow, 1, wxEXPAND);

    // Remember API key option
    grid->Add(new wxStaticText(&dlg, wxID_ANY, ""), 0);
    auto* chkRememberKey = new wxCheckBox(&dlg, wxID_ANY,
        "Remember API key in local config (otherwise session-only / env var)");
    chkRememberKey->SetValue(m_aiConfig.rememberApiKey);
    grid->Add(chkRememberKey, 1, wxEXPAND);

    // Model dropdown + live Fetch button
    grid->Add(new wxStaticText(&dlg, wxID_ANY, "Model:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* modelRow = new wxBoxSizer(wxHORIZONTAL);
    auto* cmbModel = new wxComboBox(&dlg, wxID_ANY, wxString::FromUTF8(m_aiConfig.model),
                                    wxDefaultPosition, wxDefaultSize, wxArrayString(), wxCB_DROPDOWN);
    auto populatePresets = [&](AiProviderType p) {
        const wxString currentVal = cmbModel->GetValue();
        cmbModel->Clear();
        for (const auto& m : AiConfig::PresetModels(p)) {
            cmbModel->Append(wxString::FromUTF8(m));
        }
        if (!currentVal.IsEmpty()) cmbModel->SetValue(currentVal);
    };
    populatePresets(m_aiConfig.provider);
    auto* btnFetchModels = new wxButton(&dlg, wxID_ANY, "Fetch Models");
    modelRow->Add(cmbModel, 1, wxEXPAND | wxRIGHT, 6);
    modelRow->Add(btnFetchModels, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(modelRow, 1, wxEXPAND);

    // Timeout & batch size
    grid->Add(new wxStaticText(&dlg, wxID_ANY, "Timeout (sec):"), 0, wxALIGN_CENTER_VERTICAL);
    auto* spinTimeout = new wxSpinCtrl(&dlg, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(90, -1),
                                       wxSP_ARROW_KEYS, 5, 300, m_aiConfig.timeoutSeconds);
    grid->Add(spinTimeout, 0);

    grid->Add(new wxStaticText(&dlg, wxID_ANY, "Batch Size (keys):"), 0, wxALIGN_CENTER_VERTICAL);
    auto* spinBatch = new wxSpinCtrl(&dlg, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(90, -1),
                                     wxSP_ARROW_KEYS, 1, 30, m_aiConfig.batchSize);
    grid->Add(spinBatch, 0);

    topSizer->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    auto* lblHint = new wxStaticText(&dlg, wxID_ANY,
        "Tip: Leave API Key empty to fall back to OPENAI_API_KEY / GEMINI_API_KEY environment variables.");
    lblHint->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
    topSizer->Add(lblHint, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);

    auto* testRow = new wxBoxSizer(wxHORIZONTAL);
    auto* btnTest = new wxButton(&dlg, wxID_ANY, "Test Connection");
    auto* lblTestStatus = new wxStaticText(&dlg, wxID_ANY, "");
    testRow->Add(btnTest, 0, wxRIGHT, 8);
    testRow->Add(lblTestStatus, 1, wxALIGN_CENTER_VERTICAL);
    topSizer->Add(testRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    topSizer->AddStretchSpacer();
    topSizer->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 10);

    // Helper to read current dialog values into an AiConfig snapshot
    auto readDraft = [&]() -> AiConfig {
        AiConfig draft;
        draft.provider = (choiceProvider->GetSelection() == 1)
            ? AiProviderType::GeminiRest
            : AiProviderType::OpenAiCompatible;
        auto urlBuf = txtUrl->GetValue().ToUTF8();
        draft.baseUrl.assign(urlBuf.data() ? urlBuf.data() : "", urlBuf.length());
        wxTextCtrl* activeKey = chkShowKey->GetValue() ? txtKeyShown : txtKeyHidden;
        auto keyBuf = activeKey->GetValue().ToUTF8();
        draft.apiKey.assign(keyBuf.data() ? keyBuf.data() : "", keyBuf.length());
        auto modBuf = cmbModel->GetValue().ToUTF8();
        draft.model.assign(modBuf.data() ? modBuf.data() : "", modBuf.length());
        draft.timeoutSeconds = spinTimeout->GetValue();
        draft.batchSize = spinBatch->GetValue();
        draft.rememberApiKey = chkRememberKey->GetValue();
        return draft;
    };

    chkShowKey->Bind(wxEVT_CHECKBOX, [&](wxCommandEvent&) {
        if (chkShowKey->GetValue()) {
            txtKeyShown->ChangeValue(txtKeyHidden->GetValue());
            txtKeyHidden->Hide();
            txtKeyShown->Show();
        } else {
            txtKeyHidden->ChangeValue(txtKeyShown->GetValue());
            txtKeyShown->Hide();
            txtKeyHidden->Show();
        }
        dlg.Layout();
    });

    choiceProvider->Bind(wxEVT_CHOICE, [&](wxCommandEvent&) {
        auto nextProv = (choiceProvider->GetSelection() == 1)
            ? AiProviderType::GeminiRest
            : AiProviderType::OpenAiCompatible;
        auto prevProv = (nextProv == AiProviderType::GeminiRest)
            ? AiProviderType::OpenAiCompatible
            : AiProviderType::GeminiRest;
        if (txtUrl->GetValue().IsEmpty() ||
            txtUrl->GetValue() == wxString::FromUTF8(AiConfig::DefaultBaseUrl(prevProv))) {
            txtUrl->ChangeValue(wxString::FromUTF8(AiConfig::DefaultBaseUrl(nextProv)));
        }
        if (cmbModel->GetValue().IsEmpty() ||
            cmbModel->GetValue() == wxString::FromUTF8(AiConfig::DefaultModel(prevProv))) {
            cmbModel->SetValue(wxString::FromUTF8(AiConfig::DefaultModel(nextProv)));
        }
        populatePresets(nextProv);
    });

    auto fetchModelsAction = [&](bool updateCombo) {
        AiConfig draft = readDraft();
        std::vector<std::string> models;
        std::string err;
        bool ok = false;
        std::atomic<bool> done{false};
        std::thread worker([&]() {
            ok = AiTranslator::ListModels(draft, models, err);
            done.store(true);
        });
        wxProgressDialog prog("AI Provider", "Querying available models...", 100, &dlg,
                              wxPD_APP_MODAL | wxPD_AUTO_HIDE);
        while (!done.load()) {
            prog.Pulse();
            wxMilliSleep(30);
        }
        worker.join();

        if (!ok) {
            lblTestStatus->SetLabel("Error: " + wxString::FromUTF8(err));
            lblTestStatus->SetForegroundColour(wxColour(185, 28, 28));
            wxMessageBox(wxString::FromUTF8(err), "AI Connection Error", wxICON_ERROR | wxOK, &dlg);
            return;
        }

        lblTestStatus->SetLabel(wxString::Format("Connected! Found %zu models.", models.size()));
        lblTestStatus->SetForegroundColour(wxColour(22, 130, 70));

        if (updateCombo) {
            const wxString prevModel = cmbModel->GetValue();
            cmbModel->Clear();
            for (const auto& m : models) {
                cmbModel->Append(wxString::FromUTF8(m));
            }
            if (!prevModel.IsEmpty()) {
                cmbModel->SetValue(prevModel);
            } else if (!models.empty()) {
                cmbModel->SetValue(wxString::FromUTF8(models[0]));
            }
        }
    };

    btnFetchModels->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { fetchModelsAction(true); });
    btnTest->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) { fetchModelsAction(false); });

    dlg.SetSizer(topSizer);
    dlg.CentreOnParent();

    if (dlg.ShowModal() == wxID_OK) {
        m_aiConfig = readDraft();
        m_aiConfig.SaveToWxConfig();
        SetStatusText(wxString::FromUTF8("AI configured: " + m_aiConfig.model), 0);
    }
}

void MainFrame::OnAiTranslateRowClicked(wxCommandEvent& event) {
    if (m_selectedBlockIndex < 0 || static_cast<size_t>(m_selectedBlockIndex) >= m_lngFile.blocks.size()) {
        return;
    }
    int row = event.GetId() - ID_ROW_AI_BASE;
    if (row < 0 || static_cast<size_t>(row) >= m_lngFile.languages.size()) {
        return;
    }

    SaveCurrentKeyValues();
    auto& block = m_lngFile.blocks[m_selectedBlockIndex];
    const size_t engIdx = FindEnglishLanguageIndex();
    const std::string engText = (engIdx < block.translations.size()) ? block.translations[engIdx].text : "";
    const std::string rusText = (!block.translations.empty() && !block.translations[0].isUpd && engIdx != 0)
        ? block.translations[0].text : "";

    if (engText.empty() && rusText.empty()) {
        wxMessageBox("English source text is empty for this key.", "AI Translate", wxICON_INFORMATION | wxOK, this);
        return;
    }

    const LanguageDef targetLang = m_lngFile.languages[row];
    std::unordered_map<int, std::string> translated;
    std::string err;
    bool ok = false;
    std::atomic<bool> done{false};

    std::thread worker([&]() {
        ok = AiTranslator::TranslateKey(
            m_aiConfig,
            block.key,
            engText,
            rusText,
            {targetLang},
            translated,
            err
        );
        done.store(true);
    });

    wxProgressDialog prog(
        "AI Translation",
        wxString::FromUTF8("Translating " + block.key + " -> " + targetLang.name + "..."),
        100, this, wxPD_APP_MODAL | wxPD_AUTO_HIDE
    );
    while (!done.load()) {
        prog.Pulse();
        wxMilliSleep(30);
    }
    worker.join();

    if (!ok) {
        wxMessageBox(wxString::FromUTF8(err), "AI Translation Failed", wxICON_ERROR | wxOK, this);
        return;
    }

    auto it = translated.find(targetLang.id);
    if (it != translated.end() && static_cast<size_t>(row) < block.translations.size()) {
        m_undoStack.push_back(m_lngFile);
        m_redoStack.clear();
        auto& tv = block.translations[row];
        tv.text = it->second;
        tv.isUpd = false;
        tv.isEmpty = tv.text.empty();
        tv.hotkey = FarLngParser::ExtractHotkey(tv.text);
        tv.rawLine = FarLngParser::FormatTranslationLine(tv);
        SetModified(true);
        DisplaySelectedKey(static_cast<size_t>(m_selectedBlockIndex));
        UpdateKeyList();
        SetStatusText(wxString::FromUTF8("AI translated " + block.key + " (" + targetLang.name + ")"), 0);
    }
}

void MainFrame::OnAiTranslateKey(wxCommandEvent& /*event*/) {
    if (m_selectedBlockIndex < 0 || static_cast<size_t>(m_selectedBlockIndex) >= m_lngFile.blocks.size()) {
        wxMessageBox("Select a key first.", "AI Translate", wxICON_INFORMATION | wxOK, this);
        return;
    }

    SaveCurrentKeyValues();
    auto& block = m_lngFile.blocks[m_selectedBlockIndex];
    const size_t engIdx = FindEnglishLanguageIndex();
    const std::string engText = (engIdx < block.translations.size()) ? block.translations[engIdx].text : "";
    const std::string rusText = (!block.translations.empty() && !block.translations[0].isUpd && engIdx != 0)
        ? block.translations[0].text : "";

    if (engText.empty() && rusText.empty()) {
        wxMessageBox("English source text is empty for this key.", "AI Translate", wxICON_INFORMATION | wxOK, this);
        return;
    }

    std::vector<LanguageDef> targetLangs;
    for (size_t i = 0; i < m_lngFile.languages.size() && i < block.translations.size(); ++i) {
        if (i == engIdx) continue;
        const auto& tv = block.translations[i];
        if (tv.isUpd || tv.isEmpty || tv.text == engText) {
            targetLangs.push_back(m_lngFile.languages[i]);
        }
    }

    if (targetLangs.empty()) {
        int answer = wxMessageBox(
            "All non-English translations for this key look complete.\nRe-translate all non-English languages anyway?",
            "AI Translate", wxYES_NO | wxICON_QUESTION, this);
        if (answer != wxYES) return;
        for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
            if (i != engIdx) targetLangs.push_back(m_lngFile.languages[i]);
        }
    }

    std::unordered_map<int, std::string> translated;
    std::string err;
    bool ok = false;
    std::atomic<bool> done{false};

    std::thread worker([&]() {
        ok = AiTranslator::TranslateKey(
            m_aiConfig,
            block.key,
            engText,
            rusText,
            targetLangs,
            translated,
            err
        );
        done.store(true);
    });

    wxProgressDialog prog(
        "AI Translation",
        wxString::Format("Translating key '%s' into %zu language(s)...", wxString::FromUTF8(block.key), targetLangs.size()),
        100, this, wxPD_APP_MODAL | wxPD_AUTO_HIDE
    );
    while (!done.load()) {
        prog.Pulse();
        wxMilliSleep(30);
    }
    worker.join();

    if (!ok) {
        wxMessageBox(wxString::FromUTF8(err), "AI Translation Failed", wxICON_ERROR | wxOK, this);
        return;
    }

    m_undoStack.push_back(m_lngFile);
    m_redoStack.clear();

    size_t applied = 0;
    for (size_t i = 0; i < m_lngFile.languages.size() && i < block.translations.size(); ++i) {
        auto it = translated.find(m_lngFile.languages[i].id);
        if (it != translated.end()) {
            auto& tv = block.translations[i];
            tv.text = it->second;
            tv.isUpd = false;
            tv.isEmpty = tv.text.empty();
            tv.hotkey = FarLngParser::ExtractHotkey(tv.text);
            tv.rawLine = FarLngParser::FormatTranslationLine(tv);
            ++applied;
        }
    }

    if (applied > 0) {
        SetModified(true);
        DisplaySelectedKey(static_cast<size_t>(m_selectedBlockIndex));
        UpdateKeyList();
        SetStatusText(wxString::Format("AI translated %zu language(s) for %s", applied, wxString::FromUTF8(block.key)), 0);
    }
}

void MainFrame::RunBatchTranslateIndices(
    const std::vector<size_t>& blockIndices,
    const std::vector<LanguageDef>& targetLangs,
    bool onlyIncompleteSlots
) {
    if (blockIndices.empty() || targetLangs.empty()) return;

    const size_t engIdx = FindEnglishLanguageIndex();

    // Build per-key translation jobs
    struct Job {
        size_t blockIdx = 0;
        AiBatchItemInput input;
    };
    std::vector<Job> jobs;
    std::unordered_map<std::string, size_t> keyToBlockIdx;

    for (size_t bIdx : blockIndices) {
        if (bIdx >= m_lngFile.blocks.size()) continue;
        const auto& b = m_lngFile.blocks[bIdx];
        const std::string engText = (engIdx < b.translations.size()) ? b.translations[engIdx].text : "";
        const std::string rusText = (!b.translations.empty() && !b.translations[0].isUpd && engIdx != 0)
            ? b.translations[0].text : "";
        if (engText.empty() && rusText.empty()) continue;

        std::vector<LanguageDef> neededLangs;
        for (const auto& lang : targetLangs) {
            // Locate translation slot matching lang.id
            size_t slot = m_lngFile.languages.size();
            for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
                if (m_lngFile.languages[i].id == lang.id) {
                    slot = i;
                    break;
                }
            }
            if (slot >= b.translations.size()) continue;
            if (onlyIncompleteSlots) {
                const auto& tv = b.translations[slot];
                if (!tv.isUpd && !tv.isEmpty && tv.text != engText) {
                    continue;
                }
            }
            neededLangs.push_back(lang);
        }

        if (neededLangs.empty()) continue;
        Job job;
        job.blockIdx = bIdx;
        job.input.key = b.key;
        job.input.englishText = engText;
        job.input.russianText = rusText;
        job.input.targetLanguages = std::move(neededLangs);
        keyToBlockIdx[b.key] = bIdx;
        jobs.push_back(std::move(job));
    }

    if (jobs.empty()) {
        wxMessageBox("No eligible keys need translation with the selected options.",
                     "Batch AI Translation", wxICON_INFORMATION | wxOK, this);
        return;
    }

    const size_t chunkSize = static_cast<size_t>(std::max(1, m_aiConfig.batchSize));
    const size_t totalKeys = jobs.size();

    wxProgressDialog prog(
        "Batch AI Translation",
        wxString::Format("Preparing %zu key(s) using %s...", totalKeys, wxString::FromUTF8(m_aiConfig.model)),
        static_cast<int>(totalKeys),
        this,
        wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_ELAPSED_TIME | wxPD_AUTO_HIDE
    );

    m_undoStack.push_back(m_lngFile);
    m_redoStack.clear();

    size_t processedKeys = 0;
    size_t updatedKeys = 0;
    size_t updatedSlots = 0;
    bool cancelled = false;
    std::string lastError;

    for (size_t offset = 0; offset < jobs.size() && !cancelled; offset += chunkSize) {
        const size_t end = std::min(offset + chunkSize, jobs.size());
        std::vector<AiBatchItemInput> batchInput;
        batchInput.reserve(end - offset);
        for (size_t i = offset; i < end; ++i) {
            batchInput.push_back(jobs[i].input);
        }

        std::vector<AiBatchItemResult> batchResults;
        std::string chunkErr;
        bool ok = false;
        std::atomic<bool> done{false};

        std::thread worker([&]() {
            ok = AiTranslator::TranslateBatch(m_aiConfig, batchInput, batchResults, chunkErr);
            done.store(true);
        });

        const wxString msg = wxString::Format(
            "Translating keys %zu-%zu of %zu (%s)...",
            offset + 1, end, totalKeys, wxString::FromUTF8(m_aiConfig.model)
        );
        while (!done.load()) {
            if (!prog.Update(static_cast<int>(processedKeys), msg)) {
                cancelled = true;
            }
            wxMilliSleep(30);
        }
        worker.join();

        if (!ok) {
            lastError = chunkErr;
            break;
        }

        for (const auto& res : batchResults) {
            auto keyIt = keyToBlockIdx.find(res.key);
            if (keyIt == keyToBlockIdx.end()) continue;
            auto& block = m_lngFile.blocks[keyIt->second];
            bool keyTouched = false;
            for (size_t i = 0; i < m_lngFile.languages.size() && i < block.translations.size(); ++i) {
                auto tIt = res.translations.find(m_lngFile.languages[i].id);
                if (tIt == res.translations.end()) continue;
                auto& tv = block.translations[i];
                tv.text = tIt->second;
                tv.isUpd = false;
                tv.isEmpty = tv.text.empty();
                tv.hotkey = FarLngParser::ExtractHotkey(tv.text);
                tv.rawLine = FarLngParser::FormatTranslationLine(tv);
                ++updatedSlots;
                keyTouched = true;
            }
            if (keyTouched) ++updatedKeys;
        }

        processedKeys = end;
        prog.Update(static_cast<int>(processedKeys));
    }

    if (updatedSlots > 0) {
        SetModified(true);
        UpdateKeyList();
        if (m_selectedBlockIndex >= 0) {
            DisplaySelectedKey(static_cast<size_t>(m_selectedBlockIndex));
        }
    }

    wxString summary = wxString::Format(
        "Batch AI Translation %s.\n\n"
        "Keys updated: %zu / %zu\n"
        "Translation strings filled: %zu",
        cancelled ? "cancelled" : (lastError.empty() ? "completed" : "stopped on error"),
        updatedKeys, totalKeys, updatedSlots
    );
    if (!lastError.empty()) {
        summary += "\n\nError:\n" + wxString::FromUTF8(lastError);
    }

    wxMessageBox(summary, "Batch AI Translation",
                 lastError.empty() ? (wxICON_INFORMATION | wxOK) : (wxICON_WARNING | wxOK),
                 this);
    SetStatusText(wxString::Format("AI batch: %zu keys / %zu strings updated", updatedKeys, updatedSlots), 0);
}

void MainFrame::OnAiBatchTranslate(wxCommandEvent& /*event*/) {
    if (m_lngFile.blocks.empty() || m_lngFile.languages.empty()) {
        wxMessageBox("Load a Far2l .lng/lang.inc file first.", "Batch AI Translation", wxICON_INFORMATION | wxOK, this);
        return;
    }

    SaveCurrentKeyValues();

    wxDialog dlg(this, wxID_ANY, "Batch AI Translation",
                 wxDefaultPosition, wxSize(460, 420),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* topSizer = new wxBoxSizer(wxVERTICAL);

    auto* infoLbl = new wxStaticText(&dlg, wxID_ANY,
        wxString::FromUTF8("Model: " + m_aiConfig.model +
                           "  |  Batch size: " + std::to_string(m_aiConfig.batchSize) + " keys/request"));
    topSizer->Add(infoLbl, 0, wxALL, 10);

    topSizer->Add(new wxStaticText(&dlg, wxID_ANY, "Keys to translate:"), 0, wxLEFT | wxRIGHT, 10);
    wxArrayString scopeChoices;
    scopeChoices.Add("All incomplete keys (upd: or empty)");
    scopeChoices.Add("Only keys with upd: tags");
    scopeChoices.Add(wxString::Format("Currently filtered keys (%zu)", m_filteredIndices.size()));
    auto* choiceScope = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, scopeChoices);
    choiceScope->SetSelection(0);
    topSizer->Add(choiceScope, 0, wxEXPAND | wxALL, 10);

    topSizer->Add(new wxStaticText(&dlg, wxID_ANY, "Target languages:"), 0, wxLEFT | wxRIGHT, 10);
    wxArrayString langLabels;
    const size_t engIdx = FindEnglishLanguageIndex();
    for (const auto& l : m_lngFile.languages) {
        langLabels.Add(wxString::FromUTF8("#" + std::to_string(l.id) + " " + l.name + " (" + l.code + ")"));
    }
    auto* chkLangs = new wxCheckListBox(&dlg, wxID_ANY, wxDefaultPosition, wxSize(-1, 160), langLabels);
    for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
        chkLangs->Check(static_cast<unsigned int>(i), i != engIdx);
    }
    topSizer->Add(chkLangs, 1, wxEXPAND | wxALL, 10);

    auto* chkOnlyIncomplete = new wxCheckBox(&dlg, wxID_ANY, "Only overwrite incomplete (upd: or empty) slots");
    chkOnlyIncomplete->SetValue(true);
    topSizer->Add(chkOnlyIncomplete, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);

    auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
    auto* btnConfigure = new wxButton(&dlg, wxID_ANY, "AI Settings...");
    btnRow->Add(btnConfigure, 0, wxALIGN_CENTER_VERTICAL);
    btnRow->AddStretchSpacer();
    btnRow->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0);
    topSizer->Add(btnRow, 0, wxEXPAND | wxALL, 10);

    btnConfigure->Bind(wxEVT_BUTTON, [&](wxCommandEvent& e) {
        OnAiConfig(e);
        infoLbl->SetLabel(wxString::FromUTF8(
            "Model: " + m_aiConfig.model +
            "  |  Batch size: " + std::to_string(m_aiConfig.batchSize) + " keys/request"));
    });

    dlg.SetSizer(topSizer);
    dlg.CentreOnParent();

    if (dlg.ShowModal() != wxID_OK) {
        return;
    }

    std::vector<size_t> indices;
    const int scope = choiceScope->GetSelection();
    if (scope == 0) {
        for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
            if (m_lngFile.blocks[i].hasIncomplete()) indices.push_back(i);
        }
    } else if (scope == 1) {
        for (size_t i = 0; i < m_lngFile.blocks.size(); ++i) {
            if (m_lngFile.blocks[i].updCount() > 0) indices.push_back(i);
        }
    } else {
        indices = m_filteredIndices;
    }

    std::vector<LanguageDef> targetLangs;
    for (size_t i = 0; i < m_lngFile.languages.size(); ++i) {
        if (chkLangs->IsChecked(static_cast<unsigned int>(i))) {
            targetLangs.push_back(m_lngFile.languages[i]);
        }
    }

    RunBatchTranslateIndices(indices, targetLangs, chkOnlyIncomplete->GetValue());
}

void MainFrame::OnAbout(wxCommandEvent& /*event*/) {
    wxMessageBox(
        "Far2l Translation Studio (C++17 & wxWidgets)\n\n"
        "A native desktop editor for Far2l's fixed-sequence language files (lang.inc, .lng).\n"
        "Features RegEdit-style prefix tree collation, instant search, Enchant spell checking, "
        "Google Translate links, OpenAI/Gemini AI translation API, bulk key import, and integrity checks.",
        "About", wxICON_INFORMATION | wxOK, this);
}

} // namespace Far2lLng
