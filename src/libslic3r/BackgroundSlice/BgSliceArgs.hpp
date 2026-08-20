#pragma once
#include <string>
#include <vector>

namespace Slic3r { namespace BackgroundSlice {

// Inputs needed to build a headless background-slice command line.
struct JobArgsInput {
    std::string exe_path;
    std::string source_path;
    std::string machine_json;
    std::string process_json;
    std::string filament_json;
    std::string output_dir;
    std::string export_3mf_name;  // RELATIVE basename; the CLI resolves it under output_dir
};

// Builds the argv for a headless background slice of all plates:
//   <exe> --slice 0 --load-settings "<machine>;<process>" --load-filaments "<filament>"
//         --export-3mf <name> --outputdir <dir> <source>
std::vector<std::string> build_slice_args(const JobArgsInput& in);

}} // namespace Slic3r::BackgroundSlice
