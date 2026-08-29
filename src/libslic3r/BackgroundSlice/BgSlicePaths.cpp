#include "BgSlicePaths.hpp"

#include <boost/filesystem.hpp>
#include <boost/algorithm/string/case_conv.hpp>

namespace Slic3r { namespace BackgroundSlice {

OutputPaths resolve_output_paths(const std::string& source_path)
{
    namespace fs = boost::filesystem;
    fs::path src(source_path);
    fs::path dir  = src.parent_path();
    std::string stem = src.stem().string();
    std::string ext  = boost::algorithm::to_lower_copy(src.extension().string());

    // Group every output in a folder named after the source stem, sitting beside it.
    fs::path folder = dir / stem;

    OutputPaths p;
    p.output_dir   = folder.generic_string();
    p.gcode        = (folder / (stem + ".gcode")).generic_string();
    if (ext == ".3mf")
        p.threemf = (folder / (stem + " (sliced).3mf")).generic_string();
    else
        p.threemf = (folder / (stem + ".3mf")).generic_string();
    // Copy of the original, keeping its exact filename (and case).
    p.source_copy = (folder / src.filename()).generic_string();
    return p;
}

}} // namespace Slic3r::BackgroundSlice
