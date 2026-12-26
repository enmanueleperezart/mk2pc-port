// Data the menus need that is made from the player's own ROM the first time the program runs (nothing of it ships with the program):
//  - a valid CMOS (settings memory) made by the game itself, used as the starting point of the captures below,
//  - the animated title screen behind the main menu,
//  - the fighters' palettes / idle animations / portraits for the Color Edit screen (about 25 seconds, once),
#pragma once
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
bool make_cmos(const std::string &romdir, const std::string &path);
bool make_title_loop_file(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out);
bool make_fighter_colors(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out, const std::function<void(int, int)> &progress);
// Pictures of the ten stages without fighters, for SELECT STAGE (VERSUS): "MKS2" + STAGES x STAGE_W x STAGE_H RGB555 words, and the stone wall of the
// "BATTLE" screen without portraits or texts (TUnit::W x TUnit::H), the background of that page.
static const int STAGES = 10, STAGE_W = 320, STAGE_H = 180;
bool make_stage_pictures(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out, const std::function<void(int, int)> &progress);
