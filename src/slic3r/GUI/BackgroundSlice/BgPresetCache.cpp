#include "BgPresetCache.hpp"
#include "BgPresetExport.hpp"

#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/log/trivial.hpp>
#include <nlohmann/json.hpp>

#include <ctime>
#include <functional>

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

namespace fs = boost::filesystem;

// Cheap fingerprint of the visible presets: per category, the selected name plus
// every visible preset's name and source-file mtime. Changes when a preset is
// added/removed/renamed, its selection changes, or its config file is edited —
// so the cache is only rewritten when it would actually differ.
static std::string compute_signature(PresetBundle& bundle)
{
    std::string sig;
    auto add = [&](const PresetCollection& coll) {
        sig += coll.get_selected_preset_name();
        sig += '\n';
        for (const Preset& p : coll.get_presets()) {
            if (!p.is_visible)
                continue;
            std::time_t t = 0;
            if (!p.file.empty()) {
                boost::system::error_code ec;
                t = fs::last_write_time(p.file, ec);
                if (ec) t = 0;
            }
            sig += p.name;
            sig += '|';
            sig += std::to_string(static_cast<long long>(t));
            sig += '\n';
        }
    };
    add(bundle.printers);
    add(bundle.prints);
    add(bundle.filaments);
    return std::to_string(std::hash<std::string>{}(sig));
}

static std::string read_cached_signature(const fs::path& index_path)
{
    try {
        if (!fs::exists(index_path))
            return std::string();
        nlohmann::json j;
        {
            boost::nowide::ifstream in(index_path.string());
            in >> j;
        }
        return j.value("signature", std::string());
    } catch (const std::exception&) {
        return std::string();
    }
}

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
        const fs::path index_path = cache_dir / "index.json";

        // Skip-if-fresh: only rewrite when the presets actually changed, so a
        // normal launch doesn't re-serialize hundreds of files every time.
        const std::string signature = compute_signature(bundle);
        if (!signature.empty() && signature == read_cached_signature(index_path)) {
            BOOST_LOG_TRIVIAL(info) << "[bgslice] preset cache is fresh, skipping rewrite";
            return;
        }

        boost::system::error_code ec;
        fs::create_directories(cache_dir, ec);

        nlohmann::json j;
        j["version"]   = 1;
        j["signature"] = signature;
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
