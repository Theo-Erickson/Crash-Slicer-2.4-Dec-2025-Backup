#include "BgQuickPicker.hpp"

#include "slic3r/GUI/I18N.hpp"

#include <wx/sizer.h>
#include <wx/choice.h>
#include <wx/stattext.h>
#include <wx/button.h>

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
    auto* top = new wxBoxSizer(wxVERTICAL);

    auto add_row = [&](const wxString& label, wxChoice*& choice,
                       const std::vector<std::string>& names, const std::string& sel) {
        top->Add(new wxStaticText(this, wxID_ANY, label), 0, wxLEFT | wxRIGHT | wxTOP, 10);
        choice = new wxChoice(this, wxID_ANY);
        fill_choice(choice, names, sel);
        top->Add(choice, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    };

    add_row(_L("Printer"),  m_printer,  model.printers,  model.selected_printer);
    add_row(_L("Process"),  m_process,  model.processes, model.selected_process);
    add_row(_L("Filament"), m_filament, model.filaments, model.selected_filament);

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
