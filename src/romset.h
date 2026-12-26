// The ROM set this program needs: Mortal Kombat II, arcade T-Unit, version L3.1 ("mk2" in MAME). Only names, sizes and CRC32 values here.
// A file is taken by its name or, when the copy uses other names (they changed between MAME versions), by its contents.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct RomFile { const char *name; uint32_t size, crc; int kind; };        // kind: 0 program, 1 graphics, 2 sound
static const RomFile ROMSET[20] = {
    {"ug12.l31", 0x80000, 0x582c7dfd, 0}, {"uj12.l31", 0x80000, 0xcf100a75, 0},
    {"ug14-vid", 0x100000, 0x01e73af6, 1}, {"ug16-vid", 0x100000, 0x8ba6ae18, 1}, {"ug17-vid", 0x100000, 0x937d8620, 1},
    {"ug19-vid", 0x100000, 0xfec137be, 1}, {"ug20-vid", 0x100000, 0x809118c1, 1}, {"ug22-vid", 0x100000, 0x154d53b1, 1},
    {"uj14-vid", 0x100000, 0xd4985cbb, 1}, {"uj16-vid", 0x100000, 0x39d885b4, 1}, {"uj17-vid", 0x100000, 0x218de160, 1},
    {"uj19-vid", 0x100000, 0x2d763156, 1}, {"uj20-vid", 0x100000, 0xb96824f0, 1}, {"uj22-vid", 0x100000, 0x8891d785, 1},
    {"su2.l1", 0x80000, 0x5f23d71d, 2}, {"su3.l1", 0x80000, 0xd6d92bf9, 2}, {"su4.l1", 0x80000, 0xeebc8e0f, 2},
    {"su5.l1", 0x80000, 0x2b0b7961, 2}, {"su6.l1", 0x80000, 0xf694b27f, 2}, {"su7.l1", 0x80000, 0x20387e0a, 2}};

inline bool rom_crc(const std::string &path, uint32_t &crc)
{
    static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; }
    FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
    static uint8_t b[65536]; size_t n; uint32_t c = ~0u;
    while ((n = fread(b, 1, sizeof b, f)) > 0) for (size_t i = 0; i < n; i++) c = t[(c ^ b[i]) & 255] ^ (c >> 8);
    fclose(f); crc = ~c; return true;
}
// Path of a ROM inside the folder ("" = not there).
inline std::string rom_find(const std::string &dir, const std::string &name)
{
    namespace fs = std::filesystem; std::error_code ec;
    const RomFile *r = nullptr; for (const RomFile &q : ROMSET) if (name == q.name) r = &q;
    if (!r) return "";
    const std::string p = dir + "/" + name;
    if (fs::is_regular_file(p, ec) && fs::file_size(p, ec) == r->size) return p;
    static std::map<std::string, std::map<uint32_t, std::string>> seen;        // folder -> contents (only files with the size of a ROM)
    auto it = seen.find(dir);
    if (it == seen.end()) {
        it = seen.emplace(dir, std::map<uint32_t, std::string>()).first;
        for (fs::directory_iterator d(dir, ec), e; !ec && d != e; d.increment(ec)) {
            std::error_code e2; if (!d->is_regular_file(e2)) continue;
            const auto sz = d->file_size(e2); if (e2 || (sz != 0x80000 && sz != 0x100000)) continue;
            uint32_t c; if (rom_crc(d->path().string(), c)) it->second[c] = d->path().string();
        }
    }
    auto f = it->second.find(r->crc); return f == it->second.end() ? "" : f->second;
}
// What is wrong with a folder, in plain words ("" = complete and the right version).
inline std::string rom_report(const std::string &dir)
{
    namespace fs = std::filesystem; std::error_code ec; std::string miss, bad, out;
    for (const RomFile &r : ROMSET) {
        const std::string p = rom_find(dir, r.name); uint32_t c = 0;
        if (p.empty()) miss += std::string(miss.empty() ? "" : " ") + r.name;
        else if (!rom_crc(p, c) || c != r.crc) bad += std::string(bad.empty() ? "" : " ") + r.name;
    }
    if (!miss.empty()) out += "Missing: " + miss + "\n";
    if (!bad.empty()) out += "Damaged or from another version: " + bad + "\n";
    if (!miss.empty() && fs::exists(dir + "/mk2.zip", ec)) out += "mk2.zip is in that folder, but it must be UNZIPPED.\n";
    return out;
}
