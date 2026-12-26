// Minimal dependency-free PNG reader/writer (8-bit, non-interlaced) used by the sprite-mod system.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

struct Image { int w = 0, h = 0; std::vector<uint32_t> px; };   // px = 0xAABBGGRR (little-endian RGBA bytes)

bool png_load(const std::string &path, Image &out, std::string &err);
bool png_save(const std::string &path, const Image &img);

// 8-bit indexed PNG (256-entry palette, entries 0xAABBGGRR). If transparent0, palette index 0 is fully transparent.
bool png_save_indexed(const std::string &path, int w, int h, const std::vector<uint8_t> &idx, const std::vector<uint32_t> &pal, bool transparent0);
