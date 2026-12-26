// Sprite-mod packs. A pack is a folder with `pack.txt` and PNG files. Each line of pack.txt:
//   <gfx-offset-hex> <width>x<height> <file.png>
// (offset/size are the ones the game's DMA blitter uses; `run ... export=dir` or the PC build's
// F-key exporter produce them). The PNG may be 1x, 2x, 3x or 4x the original size. Originals are never touched.
#pragma once
#include "png.h"
#include <map>
#include <string>
#include <vector>
#include <stdint.h>

struct ModSprite { int w = 0, h = 0, k = 1; Image img; };

class Mods {
public:
    bool load_pack(const std::string &dir, std::string &err);   // adds/overrides entries
    void clear() { map_.clear(); max_k = 0; }
    const ModSprite *find(uint32_t off, int w, int h) const {
        auto it = map_.find(key(off, w, h)); return it == map_.end() ? nullptr : &it->second;
    }
    bool empty() const { return map_.empty(); }
    size_t size() const { return map_.size(); }
    int max_k = 0;      // largest scale factor in use (0 when empty)
    static uint64_t key(uint32_t off, int w, int h) { return (uint64_t)off << 24 | (uint64_t)(w & 0xfff) << 12 | (h & 0xfff); }
private:
    std::map<uint64_t, ModSprite> map_;
};
