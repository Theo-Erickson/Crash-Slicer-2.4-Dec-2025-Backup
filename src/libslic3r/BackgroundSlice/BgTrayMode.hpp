#pragma once

namespace Slic3r { namespace BackgroundSlice {

// How the CrashSlicer background-slice tray icon behaves. Persisted in AppConfig as an
// integer index (0/1/2) under key "bgslice_tray_icon". Index order matches the
// Preferences dropdown.
enum class TrayIconMode {
    OnlyWhileSlicing = 0,   // shown only while a background slice is running
    WhileAppOpen     = 1,   // shown the whole time CrashSlicer is open
    Resident         = 2,   // shown from launch and kept alive after the window closes,
                            // until the user removes it from the tray (default)
};

// Map a stored config index to a mode; anything out of range falls back to Resident
// (the default), so a corrupt/newer config keeps the icon rather than losing it.
TrayIconMode tray_mode_from_index(int index);

// Whether the icon should currently be shown for a live process: OnlyWhileSlicing ->
// only while slicing; WhileAppOpen and Resident -> always (they differ only in whether
// the process keeps running after its window closes, which this rule does not govern).
bool tray_should_be_visible(TrayIconMode mode, bool slicing_active);

// Whether closing the main window should keep the process alive in the tray (resident).
bool tray_is_resident(TrayIconMode mode);

}} // namespace Slic3r::BackgroundSlice
