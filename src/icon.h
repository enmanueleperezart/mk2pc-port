// Application icon: a pixel-art frame around a picture of ICON_ART x ICON_ART pixels. The picture is either the generic art of the project (assets/icons/generic_art.png)
// or, on the player's own computer, a portrait captured from the player's own ROM (never part of the source or of the published packages).
#pragma once
#include <string>
#include "png.h"
static const int ICON_ART = 128;
bool icon_capture_art(const std::string &romdir, const std::string &cmos, Image &out);   // the big Scorpion portrait of the "BATTLE" screen
Image icon_compose(const Image &art);                                                     // 1024x1024
Image icon_resize(const Image &src, int S);                                               // box filter, alpha-correct
bool icon_save_icns(const std::string &path, const Image &full);                          // every size macOS uses, 16 to 1024
