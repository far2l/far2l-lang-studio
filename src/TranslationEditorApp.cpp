#include "TranslationEditorApp.h"
#include "MainFrame.h"

wxIMPLEMENT_APP(Far2lLng::TranslationEditorApp);

namespace Far2lLng {

bool TranslationEditorApp::OnInit() {
    if (!wxApp::OnInit()) return false;

    wxString appTitle = "Far2l Translation Editor (wxWidgets / C++17)";
    auto* frame = new MainFrame(appTitle, wxDefaultPosition, wxSize(1024, 680));
    frame->Show(true);

    // If a command line parameter is given, load it
    if (argc > 1) {
        wxString filePath = argv[1];
        frame->LoadFile(filePath.ToStdString());
    }

    return true;
}

} // namespace Far2lLng
