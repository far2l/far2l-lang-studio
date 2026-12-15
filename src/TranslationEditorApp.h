#pragma once

#include <wx/wx.h>

namespace Far2lLng {

class TranslationEditorApp : public wxApp {
public:
    virtual bool OnInit() override;
};

} // namespace Far2lLng

wxDECLARE_APP(Far2lLng::TranslationEditorApp);
