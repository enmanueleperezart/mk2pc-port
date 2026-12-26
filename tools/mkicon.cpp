// mkicon <rom folder | art.png> <out.icns | out.png>
// Icon of the application. With a ROM folder the picture comes from that ROM: for the player's own computer only, never publish the result.
#include "../src/icon.h"
#include "../src/romdata.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "mkicon <rom folder | art.png> <out.icns | out.png>\n"); return 2; }
    const std::string in = argv[1], out = argv[2]; Image art; std::string err;
    auto ends = [](const std::string &s, const char *e) { std::string x = e; return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0; };
    if (ends(in, ".png")) { if (!png_load(in, art, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; } }
    else {
        const std::string cm = out + ".cmos.tmp";
        const bool ok = make_cmos(in, cm) && icon_capture_art(in, cm, art); remove(cm.c_str());
        if (!ok) { fprintf(stderr, "no icon could be made from the ROMs in %s\n", in.c_str()); return 1; }
    }
    const Image full = icon_compose(art);
    return (ends(out, ".icns") ? icon_save_icns(out, full) : png_save(out, full)) ? 0 : 1;
}
