#include "BgTrayMode.hpp"

namespace Slic3r { namespace BackgroundSlice {

TrayIconMode tray_mode_from_index(int index)
{
    switch (index) {
    case 0:  return TrayIconMode::OnlyWhileSlicing;
    case 1:  return TrayIconMode::WhileAppOpen;
    default: return TrayIconMode::Resident;   // 2 and anything unexpected
    }
}

bool tray_should_be_visible(TrayIconMode mode, bool slicing_active)
{
    switch (mode) {
    case TrayIconMode::OnlyWhileSlicing: return slicing_active;
    case TrayIconMode::WhileAppOpen:     return true;
    case TrayIconMode::Resident:         return true;
    }
    return true;
}

bool tray_is_resident(TrayIconMode mode)
{
    return mode == TrayIconMode::Resident;
}

}} // namespace Slic3r::BackgroundSlice
