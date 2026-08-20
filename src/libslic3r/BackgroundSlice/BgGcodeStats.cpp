#include "BgGcodeStats.hpp"

#include <sstream>
#include <cstdio>
#include <boost/nowide/fstream.hpp>
#include <boost/algorithm/string/trim.hpp>

namespace Slic3r { namespace BackgroundSlice {

static void parse_weight_line(const std::string& line, BgGcodeStats& out)
{
    // "; filament used [g] = 1.74"  or multi-material "... = 1.74, 2.30"
    std::size_t eq = line.find('=');
    if (eq == std::string::npos)
        return;
    double sum = 0.0;
    bool   any = false;
    std::string rhs = line.substr(eq + 1);
    std::stringstream ss(rhs);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        boost::algorithm::trim(tok);
        if (tok.empty())
            continue;
        try {
            std::size_t consumed = 0;
            double v = std::stod(tok, &consumed);
            sum += v;
            any = true;
        } catch (...) {
            // ignore non-numeric fragments
        }
    }
    if (any) {
        out.weight_g   = sum;
        out.has_weight = true;
    }
}

static void parse_time_line(const std::string& line, BgGcodeStats& out)
{
    static const std::string marker = "total estimated time:";
    std::size_t pos = line.find(marker);
    if (pos == std::string::npos)
        return;
    std::string rest = line.substr(pos + marker.size());
    boost::algorithm::trim(rest);
    if (!rest.empty()) {
        out.total_estimated_time = rest;
        out.has_time = true;
    }
}

BgGcodeStats parse_gcode_stats(const std::string& gcode_text)
{
    BgGcodeStats out;
    std::stringstream ss(gcode_text);
    std::string line;
    while (std::getline(ss, line)) {
        if (!out.has_weight && line.find("filament used [g]") != std::string::npos)
            parse_weight_line(line, out);
        if (!out.has_time && line.find("total estimated time:") != std::string::npos)
            parse_time_line(line, out);
        if (out.has_weight && out.has_time)
            break;
    }
    return out;
}

BgGcodeStats parse_gcode_stats_file(const std::string& gcode_path)
{
    boost::nowide::ifstream f(gcode_path.c_str(), std::ios::binary | std::ios::ate);
    if (!f)
        return BgGcodeStats{};

    const std::streamoff size = f.tellg();
    if (size <= 0)
        return BgGcodeStats{};

    const std::streamoff chunk = 64 * 1024;
    std::string buffer;

    if (size <= 2 * chunk) {
        buffer.resize(static_cast<std::size_t>(size));
        f.seekg(0);
        f.read(&buffer[0], size);
    } else {
        // Read head + tail (the two stats live at opposite ends of the file).
        std::string head(static_cast<std::size_t>(chunk), '\0');
        f.seekg(0);
        f.read(&head[0], chunk);

        std::string tail(static_cast<std::size_t>(chunk), '\0');
        f.seekg(size - chunk);
        f.read(&tail[0], chunk);

        buffer = head;
        buffer += '\n';
        buffer += tail;
    }
    return parse_gcode_stats(buffer);
}

}} // namespace Slic3r::BackgroundSlice
