#include "BgSliceArgs.hpp"

namespace Slic3r { namespace BackgroundSlice {

std::vector<std::string> build_slice_args(const JobArgsInput& in)
{
    std::vector<std::string> a;
    a.push_back(in.exe_path);
    a.push_back("--slice");          a.push_back("0");
    a.push_back("--load-settings");  a.push_back(in.machine_json + ";" + in.process_json);
    a.push_back("--load-filaments"); a.push_back(in.filament_json);
    a.push_back("--export-3mf");     a.push_back(in.export_3mf_name);  // relative basename
    a.push_back("--outputdir");      a.push_back(in.output_dir);
    a.push_back(in.source_path);     // positional model input, last
    return a;
}

}} // namespace Slic3r::BackgroundSlice
