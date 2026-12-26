// User options for the PC build, stored as a plain `key=value` file (mk2pc.ini).
#pragma once
#include <filesystem>
#include <map>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

struct Options {
    bool freeplay = true;          // force DIP switches to "Free Play"
    bool rumble = true;            // controller vibration when a fighter takes a hit (SDL rumble)
    bool comic_ad = false;         // attract page "Collectors Edition comic book and compact disc" (DIP switch bit 0x0800); off by default
    int difficulty = 3;            // computer difficulty 1 (very easy) .. 5 (very hard) = the arcade's own "Computer Difficulty" adjustment
    int time_limit = 99;           // round timer: 30, 60, 99 or 0 = infinite
    int speed = 1;                 // game speed index 0..3 = 0.8x, 1x, 1.25x, 1.5x
    bool buttons_v2 = true;        // the button names of this file are the right ones (see load)
    int pad2[5] = {3, 5, 2, 0, 1};   // same, for controller 2
    int pad[5] = {3, 5, 2, 0, 1};  // gamepad button for: high punch, block, low punch, low kick, high kick (0 A, 1 B, 2 X, 3 Y, 4 L, 5 R)
    int volume_gain = 8;           // output gain (x1..x16) applied to the DCS audio; the original mix is very quiet
    int shadow_pct = 50;           // opacity of cast shadows, 100 = original (opaque black)
    int window_scale = 3;          // window = 400*scale x 254*scale (aspect corrected)
    bool fullscreen = false;
    bool debug_log = false;        // write prefdir/transiciones.log (palette events) for diagnosing transitions
    bool hide_junk = true;         // black out the garbage frames the arcade shows between screens
    bool smooth = false;           // bilinear filtering
    bool aspect43 = true;          // stretch to the arcade monitor's 4:3
    bool vsync = true;             // vertical synchronisation of the display
    // Color Edit: custom colors per fighter (arcade id 0..11) and palette entry (0..255). 0 = original, else 0x8000 | RGB555.
    uint16_t cedit[12][256] = {};
    bool color_any() const { for (int f = 0; f < 12; f++) for (int i = 0; i < 256; i++) if (cedit[f][i]) return true; return false; }
    // Character ranking: matches played / won per fighter (arcade id 0..11), human players only
    int rank_f[12] = {}, rank_w[12] = {};
    std::vector<std::string> mods; // enabled packs (folder names inside mods/), later ones override earlier
    std::string romdir;            // empty = look for ./roms next to the program
    std::map<std::string, std::string> keys;   // "p1.up" -> SDL key name

    static std::string trim(std::string s) {
        size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }
    float speed_mul() const { static const float m[4] = {0.8f, 1.0f, 1.25f, 1.5f}; return m[clampi(speed, 0, 3)]; }
    static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
    // DIP switch word read by the game: coinage = Free Play / DIP source, bit 0x0800 = comic book + CD advert page in the attract loop
    uint16_t dip() const { uint16_t d = freeplay ? 0xfc8d : 0xfc7d; if (!comic_ad) d &= (uint16_t)~0x0800; return d; }

    bool load(const std::string &path) {
        FILE *f = fopen(path.c_str(), "r");
        if (!f) return false;
        buttons_v2 = false;
        char line[4096];
        while (fgets(line, sizeof line, f)) {
            std::string l = trim(line);
            if (l.empty() || l[0] == '#') continue;
            size_t eq = l.find('=');
            if (eq == std::string::npos) continue;
            std::string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1));
            if (k == "buttons_v2") buttons_v2 = true;
            else if (k == "freeplay") freeplay = atoi(v.c_str()) != 0;
            else if (k == "rumble") rumble = atoi(v.c_str()) != 0;
            else if (k == "comic_ad") comic_ad = atoi(v.c_str()) != 0;
            else if (k == "time_limit") { int t = atoi(v.c_str()); time_limit = (t == 30 || t == 60 || t == 0) ? t : 99; }
            else if (k == "speed") speed = clampi(atoi(v.c_str()), 0, 3);
            else if (k == "pad2") { int a[5]; if (sscanf(v.c_str(), "%d,%d,%d,%d,%d", a, a + 1, a + 2, a + 3, a + 4) == 5) for (int i = 0; i < 5; i++) pad2[i] = clampi(a[i], 0, 5); }
            else if (k == "pad") { int a[5]; if (sscanf(v.c_str(), "%d,%d,%d,%d,%d", a, a + 1, a + 2, a + 3, a + 4) == 5) for (int i = 0; i < 5; i++) pad[i] = clampi(a[i], 0, 5); }
            else if (k == "difficulty") difficulty = clampi(atoi(v.c_str()), 1, 5);
            else if (k == "volume_gain") volume_gain = clampi(atoi(v.c_str()), 1, 16);
            else if (k == "shadow_pct") shadow_pct = clampi(atoi(v.c_str()), 0, 100);
            else if (k == "window_scale") window_scale = clampi(atoi(v.c_str()), 1, 8);
            else if (k == "fullscreen") fullscreen = atoi(v.c_str()) != 0;
            else if (k == "smooth") smooth = atoi(v.c_str()) != 0;
            else if (k == "debug_log") debug_log = atoi(v.c_str()) != 0;
            else if (k == "hide_junk") hide_junk = atoi(v.c_str()) != 0;
            else if (k == "aspect43") aspect43 = atoi(v.c_str()) != 0;
            else if (k == "vsync") vsync = atoi(v.c_str()) != 0;
            else if (k == "romdir") romdir = v;
            else if (k == "mods") {
                mods.clear();
                size_t p = 0;
                while (p <= v.size()) {
                    size_t c = v.find(',', p); if (c == std::string::npos) c = v.size();
                    std::string n = trim(v.substr(p, c - p)); if (!n.empty()) mods.push_back(n);
                    p = c + 1;
                }
            }
            else if (k.rfind("color.", 0) == 0) {   // color.<fighter id>=index:hex,index:hex,...
                int f = atoi(k.c_str() + 6);
                if (f >= 0 && f < 12) {
                    memset(cedit[f], 0, sizeof cedit[f]);
                    const char *q = v.c_str();
                    while (*q) { int i = 0; unsigned c = 0, n = 0; if (sscanf(q, "%d:%x%n", &i, &c, (int *)&n) < 2 || i < 0 || i > 255) break; cedit[f][i] = (uint16_t)((c & 0x7fff) | 0x8000); q += n; if (*q == ',') q++; }
                }
            }
            else if (k == "rank") { const char *q = v.c_str(); for (int i = 0; i < 12; i++) { int a = 0, b = 0, n = 0; if (sscanf(q, "%d:%d%n", &a, &b, &n) < 2) break; rank_f[i] = a < 0 ? 0 : a; rank_w[i] = b < 0 ? 0 : (b > a ? a : b); q += n; if (*q == ',') q++; } }
            else if (k.rfind("key.", 0) == 0) keys[k.substr(4)] = v;
        }
        fclose(f);
        if (!buttons_v2) {   // files from before the names of three buttons were corrected (LOW PUNCH was the high kick, LOW KICK the low punch, HIGH KICK the low kick)
            auto turn = [](auto &lp, auto &lk, auto &hk) { auto a = lp, b = lk, c = hk; lp = b; lk = c; hk = a; };   // a layout chosen by the player keeps every attack where it was
            const int def[5] = {3, 5, 2, 0, 1};
            for (int *q : {pad, pad2}) if (memcmp(q, def, sizeof def)) turn(q[2], q[3], q[4]);
            const char *kd[2][3] = {{"X", "V", "B"}, {"9", "0", "-"}};
            for (int p = 0; p < 2; p++) {
                const std::string n = p ? "p2." : "p1."; auto a = keys.find(n + "lp"), b = keys.find(n + "lk"), c = keys.find(n + "hk");
                if (a != keys.end() && b != keys.end() && c != keys.end() && !(a->second == kd[p][0] && b->second == kd[p][1] && c->second == kd[p][2])) turn(a->second, b->second, c->second);
            }
            buttons_v2 = true;
        }
        return true;
    }
    // The whole settings file as text: comparing it with the last one written tells whether there is something to save.
    std::string text() const {
        std::string out;
        auto put = [&out](const char *fmt, auto... a) { const int n = snprintf(nullptr, 0, fmt, a...); if (n <= 0) return; std::string t((size_t)n + 1, 0); snprintf(&t[0], t.size(), fmt, a...); t.pop_back(); out += t; };
        put("# MK2 PC - options\n");
        put("rumble=%d\ncomic_ad=%d\ndifficulty=%d\nfreeplay=%d\nvolume_gain=%d\nshadow_pct=%d\nwindow_scale=%d\nfullscreen=%d\nsmooth=%d\naspect43=%d\nhide_junk=%d\ndebug_log=%d\n",
                rumble, comic_ad, difficulty, freeplay, volume_gain, shadow_pct, window_scale, fullscreen, smooth, aspect43, hide_junk, debug_log);
        put("buttons_v2=1\nvsync=%d\n", vsync);
        put("time_limit=%d\nspeed=%d\npad=%d,%d,%d,%d,%d\npad2=%d,%d,%d,%d,%d\n", time_limit, speed, pad[0], pad[1], pad[2], pad[3], pad[4], pad2[0], pad2[1], pad2[2], pad2[3], pad2[4]);
        for (int fi = 0; fi < 12; fi++) {
            bool any = false; for (int i = 0; i < 256; i++) if (cedit[fi][i]) any = true;
            if (!any) continue;
            put("color.%d=", fi);
            bool first = true; for (int i = 0; i < 256; i++) if (cedit[fi][i]) { put("%s%d:%04x", first ? "" : ",", i, cedit[fi][i] & 0x7fff); first = false; }
            put("\n");
        }
        put("rank="); for (int i = 0; i < 12; i++) put("%s%d:%d", i ? "," : "", rank_f[i], rank_w[i]); put("\n");
        put("romdir=%s\nmods=", romdir.c_str());
        for (size_t i = 0; i < mods.size(); i++) put("%s%s", i ? "," : "", mods[i].c_str());
        put("\n# Teclas: key.<jugador>.<accion>=<nombre de tecla SDL>, p. ej. key.p1.up=W\n");
        for (auto &kv : keys) put("key.%s=%s\n", kv.first.c_str(), kv.second.c_str());
        return out;
    }
    bool save(const std::string &path) const { const std::string t = text(); return write_safe(path, t.data(), t.size()); }
    // Written to a temporary file that then takes the place of the old one: a crash or a power cut in the middle never leaves a broken file.
    static bool write_safe(const std::string &path, const void *d, size_t n) {
        const std::string tmp = path + ".tmp"; FILE *f = fopen(tmp.c_str(), "wb"); if (!f) return false;
        const bool ok = fwrite(d, 1, n, f) == n; if (fclose(f) != 0 || !ok) { remove(tmp.c_str()); return false; }
        std::error_code ec; std::filesystem::rename(tmp, path, ec); return !ec;
    }
};
