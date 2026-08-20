#pragma once

namespace Slic3r { namespace GUI {

// Registers / removes the "Slice in background with OrcaSlicer" Explorer
// context-menu verb for .stl and .3mf under HKCU (per-user, no admin).
// No-ops on non-Windows platforms.
void register_background_slice_menu();
void unregister_background_slice_menu();

}} // namespace Slic3r::GUI
