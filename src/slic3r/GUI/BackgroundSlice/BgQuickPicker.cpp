#include "BgQuickPicker.hpp"

#include "slic3r/GUI/I18N.hpp"
#include "libslic3r/Utils.hpp"    // Slic3r::var
#include "libslic3r_version.h"    // SoftFever_VERSION, GIT_COMMIT_HASH (generated header)

#include <wx/sizer.h>
#include <wx/choice.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/settings.h>
#include <wx/icon.h>

namespace Slic3r { namespace GUI {

static void fill_choice(wxChoice* choice, const std::vector<std::string>& names, const std::string& selected)
{
    int selected_idx = 0;
    for (const std::string& n : names) {
        const int idx = choice->Append(wxString::FromUTF8(n.c_str()));
        if (n == selected)
            selected_idx = idx;
    }
    if (choice->GetCount() > 0)
        choice->SetSelection(selected_idx);
}

BgQuickPicker::BgQuickPicker(wxWindow* parent, const PickerModel& model)
    : wxDialog(parent, wxID_ANY, _L("Slice in background"), wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE)
{
    // CrashSlicer-branded title-bar / taskbar icon.
    {
        wxIcon icon(wxString::FromUTF8(Slic3r::var("CrashSlicer.ico").c_str()), wxBITMAP_TYPE_ICO);
        if (icon.IsOk())
            SetIcon(icon);
    }

    auto* top = new wxBoxSizer(wxVERTICAL);

    // Create the dropdowns EMPTY with a fixed width, and populate them only AFTER the
    // dialog has been laid out (below). Populating before SetSizerAndFit is a wxMSW
    // performance trap: fitting measures the widest string across every item, so a
    // 584-preset process list costs hundreds of GDI text measurements — seconds under
    // contention. Empty-then-fill keeps construction in the millisecond range.
    auto add_row = [&](const wxString& label, wxChoice*& choice) {
        top->Add(new wxStaticText(this, wxID_ANY, label), 0, wxLEFT | wxRIGHT | wxTOP, 10);
        choice = new wxChoice(this, wxID_ANY);
        choice->SetMinSize(wxSize(FromDIP(340), -1));   // fixes width without measuring items
        top->Add(choice, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    };

    add_row(_L("Printer"),  m_printer);
    add_row(_L("Process"),  m_process);
    add_row(_L("Filament"), m_filament);

    if (auto* btns = CreateButtonSizer(wxOK | wxCANCEL))
        top->Add(btns, 0, wxEXPAND | wxALL, 10);
    if (auto* ok = wxDynamicCast(FindWindow(wxID_OK), wxButton))
        ok->SetLabel(_L("Slice"));

    // Build/version stamp — lets a tester confirm which binary the Explorer verb ran.
    auto* ver = new wxStaticText(this, wxID_ANY,
        wxString::FromUTF8((std::string("build ") + SoftFever_VERSION + " (" + GIT_COMMIT_HASH + ")").c_str()));
    ver->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
    top->Add(ver, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);

    SetSizerAndFit(top);   // measures nothing expensive: the choices are still empty

    // Now fill the (already-sized) dropdowns. Freeze to avoid per-append repaints.
    Freeze();
    fill_choice(m_printer,  model.printers,  model.selected_printer);
    fill_choice(m_process,  model.processes, model.selected_process);
    fill_choice(m_filament, model.filaments, model.selected_filament);
    Thaw();

    CenterOnScreen();
}

static std::string selection_string(wxChoice* c)
{
    if (c == nullptr || c->GetSelection() == wxNOT_FOUND)
        return std::string();
    return std::string(c->GetStringSelection().ToUTF8().data());
}

std::string BgQuickPicker::printer_name()  const { return selection_string(m_printer); }
std::string BgQuickPicker::process_name()  const { return selection_string(m_process); }
std::string BgQuickPicker::filament_name() const { return selection_string(m_filament); }

}} // namespace Slic3r::GUI
