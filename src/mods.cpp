#include "mods.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool Mods::load_pack(const std::string &dir, std::string &err)
{
    std::string idx = dir + "/pack.txt";
    FILE *f = fopen(idx.c_str(), "r");
    if (!f) { err = "falta " + idx; return false; }
    char line[1024]; int n = 0, lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\r' || !*p) continue;
        unsigned off; int w, h; char file[800];
        if (sscanf(p, "%x %dx%d %799[^\r\n]", &off, &w, &h, file) != 4 || w <= 0 || h <= 0) {
            fprintf(stderr, "mods: %s:%d línea ignorada\n", idx.c_str(), lineno); continue;
        }
        ModSprite m; m.w = w; m.h = h;
        std::string e2;
        if (!png_load(dir + "/" + file, m.img, e2)) { fprintf(stderr, "mods: %s\n", e2.c_str()); continue; }
        if (m.img.w % w || m.img.h % h || m.img.w / w != m.img.h / h || m.img.w / w < 1 || m.img.w / w > 4) {
            fprintf(stderr, "mods: %s mide %dx%d; debe ser %dx%d multiplicado por 1..4\n", file, m.img.w, m.img.h, w, h); continue;
        }
        m.k = m.img.w / w;
        if (m.k > max_k) max_k = m.k;
        map_[key(off, w, h)] = std::move(m);
        n++;
    }
    fclose(f);
    if (!n) { err = "el pack no tiene sprites válidos: " + dir; return false; }
    return true;
}
