#pragma once
#include <string>

namespace Slic3r { namespace BackgroundSlice {

// Output paths for a background slice of `source_path`. Everything lands in a
// dedicated folder named after the source's stem, sitting next to the source.
struct OutputPaths {
    std::string output_dir;  // the per-file folder the child slicer writes into
    std::string threemf;     // sliced project 3mf (inside output_dir)
    std::string gcode;       // g-code file (inside output_dir)
    std::string source_copy; // where the original source file is copied (inside output_dir)
};

// Resolves output paths for `source_path`, using forward slashes. Outputs are grouped
// in a sibling folder named after the source stem (e.g. "C:/m/benchy.stl" ->
// "C:/m/benchy/"), which holds the g-code, the sliced 3mf, and a copy of the original.
// If the source is itself a .3mf (case-insensitive), the sliced project keeps a
// " (sliced)" suffix so it never collides with the copied original in the folder.
OutputPaths resolve_output_paths(const std::string& source_path);

}} // namespace Slic3r::BackgroundSlice
