#pragma once
#include <wx/dialog.h>
#include <string>
#include <vector>

class wxChoice;

namespace Slic3r { namespace GUI {

// Data the quick-picker renders: the visible preset names per category and the
// name to pre-select. Built either from a live PresetBundle or from the
// background-slice preset cache, so the picker itself has no PresetBundle
// dependency.
struct PickerModel {
    std::vector<std::string> printers;
    std::vector<std::string> processes;
    std::vector<std::string> filaments;
    std::string              selected_printer;
    std::string              selected_process;
    std::string              selected_filament;
};

// Small modal dialog: pick the printer, process and filament preset for a
// background slice. Each dropdown is pre-selected to the model's selected name.
class BgQuickPicker : public wxDialog
{
public:
    BgQuickPicker(wxWindow* parent, const PickerModel& model);

    std::string printer_name() const;
    std::string process_name() const;
    std::string filament_name() const;

private:
    wxChoice* m_printer  { nullptr };
    wxChoice* m_process  { nullptr };
    wxChoice* m_filament { nullptr };
};

}} // namespace Slic3r::GUI
