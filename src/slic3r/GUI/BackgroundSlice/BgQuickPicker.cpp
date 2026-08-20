#include "BgQuickPicker.hpp"

#include "slic3r/GUI/I18N.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"

#include <wx/sizer.h>
#include <wx/choice.h>
#include <wx/stattext.h>
#include <wx/button.h>

namespace Slic3r { namespace GUI {

static void fill_choice(wxChoice* choice, const PresetCollection& coll)
{
    const std::string selected = coll.get_selected_preset_name();
    int selected_idx = 0;
    for (const Preset& p : coll.get_presets()) {
        if (!p.is_visible)
            continue;
        const int idx = choice->Append(wxString::FromUTF8(p.name.c_str()));
        if (p.name == selected)
            selected_idx = idx;
    }
    if (choice->GetCount() > 0)
        choice->SetSelection(selected_idx);
}

BgQuickPicker::BgQuickPicker(wxWindow* parent, PresetBundle& bundle)
    : wxDialog(parent, wxID_ANY, _L("Slice in background"), wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE)
{
    auto* top = new wxBoxSizer(wxVERTICAL);

    auto add_row = [&](const wxString& label, wxChoice*& choice, const PresetCollection& coll) {
        top->Add(new wxStaticText(this, wxID_ANY, label), 0, wxLEFT | wxRIGHT | wxTOP, 10);
        choice = new wxChoice(this, wxID_ANY);
        fill_choice(choice, coll);
        top->Add(choice, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    };

    add_row(_L("Printer"),  m_printer,  bundle.printers);
    add_row(_L("Process"),  m_process,  bundle.prints);
    add_row(_L("Filament"), m_filament, bundle.filaments);

    if (auto* btns = CreateButtonSizer(wxOK | wxCANCEL))
        top->Add(btns, 0, wxEXPAND | wxALL, 10);
    if (auto* ok = wxDynamicCast(FindWindow(wxID_OK), wxButton))
        ok->SetLabel(_L("Slice"));

    SetSizerAndFit(top);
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
