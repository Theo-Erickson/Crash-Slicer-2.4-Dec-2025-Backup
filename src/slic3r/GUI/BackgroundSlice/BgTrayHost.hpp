#pragma once

#include "BackgroundSliceRunner.hpp"   // SliceJob

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// Run one background-slice job under a notification-area (tray) host: show a tray
// icon while slicing, run the `--slice` child asynchronously, toast on completion,
// and pump a local event loop until the user quits or a short post-completion grace
// period elapses. Blocks until the session ends, so it is safe to call from
// GUI_App::on_init_inner (before the main loop) on a cold start.
void run_tray_session(const SliceJob& job);

}}} // namespace Slic3r::GUI::BackgroundSlice
