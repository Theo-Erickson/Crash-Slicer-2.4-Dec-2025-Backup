#pragma once
#include <string>

namespace Slic3r { namespace BackgroundSlice {

// Sibling output paths for a background slice of `source_path`.
struct OutputPaths {
    std::string output_dir; // directory the child slicer writes into
    std::string threemf;    // sliced project 3mf
    std::string gcode;      // g-code file
};

// Resolves output paths next to `source_path`, using forward slashes.
// If the source is itself a .3mf (case-insensitive), the sliced project uses a
// " (sliced)" suffix so the original file is never overwritten.
OutputPaths resolve_output_paths(const std::string& source_path);

}} // namespace Slic3r::BackgroundSlice
