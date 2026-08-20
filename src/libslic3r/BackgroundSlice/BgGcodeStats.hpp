#pragma once
#include <string>

namespace Slic3r { namespace BackgroundSlice {

// Summary stats parsed from a sliced g-code's comments.
struct BgGcodeStats {
    bool   has_weight = false;
    double weight_g = 0.0;               // sum of "; filament used [g] = ..." values
    bool   has_time = false;
    std::string total_estimated_time;    // verbatim, e.g. "11m 15s"
};

// Scans g-code text for OrcaSlicer's summary comments:
//   "; ... total estimated time: <str>"   (header, near the top)
//   "; filament used [g] = <num>[, <num>...]"  (footer, near the bottom)
// Unmatched fields leave their has_* flag false.
BgGcodeStats parse_gcode_stats(const std::string& gcode_text);

// Reads the head AND tail of a g-code file (the two stats live at opposite ends)
// and parses them. Returns an all-false struct if the file cannot be opened.
BgGcodeStats parse_gcode_stats_file(const std::string& gcode_path);

}} // namespace Slic3r::BackgroundSlice
