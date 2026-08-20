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

    OutputPaths p;
    p.output_dir = dir.generic_string();
    p.gcode      = (dir / (stem + ".gcode")).generic_string();
    if (ext == ".3mf")
        p.threemf = (dir / (stem + " (sliced).3mf")).generic_string();
    else
        p.threemf = (dir / (stem + ".3mf")).generic_string();
    return p;
}

}} // namespace Slic3r::BackgroundSlice
