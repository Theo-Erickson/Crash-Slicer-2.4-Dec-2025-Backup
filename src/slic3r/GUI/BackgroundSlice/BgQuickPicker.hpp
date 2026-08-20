#pragma once
#include <wx/dialog.h>
#include <string>

namespace Slic3r { class PresetBundle; }
class wxChoice;

namespace Slic3r { namespace GUI {

// Small modal dialog that lets the user pick the printer, process and filament
// preset for a background slice. Each dropdown is pre-selected to the currently
// active preset in that collection.
class BgQuickPicker : public wxDialog
{
public:
    BgQuickPicker(wxWindow* parent, Slic3r::PresetBundle& bundle);

    std::string printer_name() const;
    std::string process_name() const;
    std::string filament_name() const;

private:
    wxChoice* m_printer  { nullptr };
    wxChoice* m_process  { nullptr };
    wxChoice* m_filament { nullptr };
};

}} // namespace Slic3r::GUI
