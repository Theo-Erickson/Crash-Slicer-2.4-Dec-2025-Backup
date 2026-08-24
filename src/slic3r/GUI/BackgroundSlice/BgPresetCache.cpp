#include "BgPresetCache.hpp"
#include "BgPresetExport.hpp"

#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/log/trivial.hpp>
#include <nlohmann/json.hpp>

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

namespace fs = boost::filesystem;

static void write_category(const PresetCollection& coll, const std::string& type,
                           const std::string& cat_dir_name, const fs::path& cache_dir,
                           nlohmann::json& jcat)
{
    jcat["selected"] = coll.get_selected_preset_name();

    boost::system::error_code ec;
    fs::create_directories(cache_dir / cat_dir_name, ec);

    nlohmann::json items = nlohmann::json::array();
    int i = 0;
    for (const Preset& p : coll.get_presets()) {
        if (!p.is_visible)
            continue;
        const std::string rel = cat_dir_name + "/" + std::to_string(i) + ".json";
        std::string err;
        if (write_preset_json(p, type, (cache_dir / rel).string(), err)) {
            nlohmann::json item;
            item["name"] = p.name;
            item["file"] = rel;
            items.push_back(item);
            ++i;
        } else {
            BOOST_LOG_TRIVIAL(warning) << "[bgslice] cache: failed to write " << p.name << ": " << err;
        }
    }
    jcat["items"] = items;
}

void write_preset_cache(PresetBundle& bundle, const std::string& cache_dir_str)
{
    try {
        const fs::path cache_dir(cache_dir_str);
        boost::system::error_code ec;
        fs::create_directories(cache_dir, ec);

        nlohmann::json j;
        j["version"] = 1;
        write_category(bundle.printers,  "machine",  "printer",  cache_dir, j["printer"]);
        write_category(bundle.prints,    "process",  "process",  cache_dir, j["process"]);
        write_category(bundle.filaments, "filament", "filament", cache_dir, j["filament"]);

        boost::nowide::ofstream out((cache_dir / "index.json").string(), std::ios::out | std::ios::trunc);
        out << j.dump(1, '\t') << std::endl;
        BOOST_LOG_TRIVIAL(info) << "[bgslice] wrote preset cache to " << cache_dir_str;
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "[bgslice] write_preset_cache failed: " << e.what();
    }
}

static void read_category(const nlohmann::json& jcat, CachedCategory& cat)
{
    cat.selected = jcat.value("selected", std::string());
    if (jcat.contains("items") && jcat["items"].is_array()) {
        for (const auto& it : jcat["items"]) {
            CachedPresetItem item;
            item.name = it.value("name", std::string());
            item.file = it.value("file", std::string());
            if (!item.name.empty() && !item.file.empty())
                cat.items.push_back(item);
        }
    }
}

PresetCache read_preset_cache(const std::string& cache_dir_str)
{
    PresetCache cache;
    cache.dir = cache_dir_str;
    try {
        const fs::path idx = fs::path(cache_dir_str) / "index.json";
        if (!fs::exists(idx))
            return cache;
        nlohmann::json j;
        {
            boost::nowide::ifstream in(idx.string());
            in >> j;
        }
        if (j.contains("printer"))  read_category(j["printer"],  cache.printer);
        if (j.contains("process"))  read_category(j["process"],  cache.process);
        if (j.contains("filament")) read_category(j["filament"], cache.filament);
        cache.ok = !cache.printer.items.empty()
                && !cache.process.items.empty()
                && !cache.filament.items.empty();
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "[bgslice] read_preset_cache failed: " << e.what();
        cache.ok = false;
    }
    return cache;
}

std::string cached_json_path(const PresetCache& cache, const CachedCategory& cat,
                             const std::string& name)
{
    for (const CachedPresetItem& it : cat.items) {
        if (it.name == name)
            return (fs::path(cache.dir) / it.file).string();
    }
    return std::string();
}

}}} // namespace Slic3r::GUI::BackgroundSlice
