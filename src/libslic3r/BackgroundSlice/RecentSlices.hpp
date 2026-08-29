#pragma once
#include <string>
#include <vector>

namespace Slic3r { namespace BackgroundSlice {

// One recorded background slice: the source model and the files it produced.
struct RecentSliceEntry {
    std::string              when;       // display timestamp, e.g. "2:14 PM"
    std::string              source;     // full path to the source .stl/.3mf
    std::vector<std::string> outputs;    // full paths of produced files (g-code(s) + sliced 3mf)
    bool                     ok = false;
    long                     exit_code = 0;
};

// Read the history newest-first. Missing or invalid file -> empty vector (never throws).
std::vector<RecentSliceEntry> load_recent(const std::string& json_path);

// Prepend `e` as the newest entry, truncate to `cap`, and write atomically
// (temp file + rename) so a concurrent read never sees a torn file.
void append_recent(const std::string& json_path, const RecentSliceEntry& e, std::size_t cap = 15);

}} // namespace Slic3r::BackgroundSlice
