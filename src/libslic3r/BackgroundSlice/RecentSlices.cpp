#include "RecentSlices.hpp"

#include <nlohmann/json.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>

namespace Slic3r { namespace BackgroundSlice {

using nlohmann::json;
namespace fs = boost::filesystem;

std::vector<RecentSliceEntry> load_recent(const std::string& json_path)
{
    std::vector<RecentSliceEntry> out;
    boost::nowide::ifstream in(json_path.c_str());
    if (!in.good())
        return out;
    try {
        json root = json::parse(in);
        if (!root.contains("entries") || !root["entries"].is_array())
            return out;
        for (const json& j : root["entries"]) {
            RecentSliceEntry e;
            e.when      = j.value("when", std::string());
            e.source    = j.value("source", std::string());
            e.ok        = j.value("ok", false);
            e.exit_code = j.value("exit_code", 0L);
            if (j.contains("outputs") && j["outputs"].is_array())
                for (const json& o : j["outputs"])
                    if (o.is_string())
                        e.outputs.push_back(o.get<std::string>());
            out.push_back(std::move(e));
        }
    } catch (...) {
        out.clear();   // invalid JSON -> treat as empty
    }
    return out;
}

void append_recent(const std::string& json_path, const RecentSliceEntry& e, std::size_t cap)
{
    std::vector<RecentSliceEntry> entries = load_recent(json_path);
    entries.insert(entries.begin(), e);            // newest first
    if (entries.size() > cap)
        entries.resize(cap);

    json arr = json::array();
    for (const RecentSliceEntry& x : entries) {
        json j;
        j["when"]      = x.when;
        j["source"]    = x.source;
        j["outputs"]   = x.outputs;
        j["ok"]        = x.ok;
        j["exit_code"] = x.exit_code;
        arr.push_back(std::move(j));
    }
    json root;
    root["entries"] = std::move(arr);

    // Atomic write: dump to a temp sibling, then rename over the target.
    const std::string tmp = json_path + ".tmp";
    {
        boost::nowide::ofstream f(tmp.c_str(), std::ios::binary | std::ios::trunc);
        if (!f.good())
            return;
        f << root.dump(2);
    }
    boost::system::error_code ec;
    fs::rename(tmp, json_path, ec);                 // MOVEFILE_REPLACE_EXISTING on Windows
    if (ec) {                                       // fall back if rename-over failed
        fs::remove(json_path, ec);
        fs::rename(tmp, json_path, ec);
    }
}

}} // namespace Slic3r::BackgroundSlice
