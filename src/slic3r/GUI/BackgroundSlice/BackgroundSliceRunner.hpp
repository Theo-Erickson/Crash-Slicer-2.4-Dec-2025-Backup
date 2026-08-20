#pragma once
#include <string>

namespace Slic3r { namespace GUI { class GUI_App; } }

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// Runs the full background-slice flow for one file, synchronously:
//   quick-picker -> export presets -> spawn `--slice` child -> rename plate
//   g-code -> notify. Intended to be called from GUI_App startup when launched
//   with --background-slice; it never creates the main window.
void run(GUI_App* app, const std::string& target_file);

}}} // namespace Slic3r::GUI::BackgroundSlice
