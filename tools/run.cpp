#include <array>
#include <set>
#include <map>
// Headless runner: run.exe <romdir> <frames> [out.ppm] [coin=F] [start=F]
#include <filesystem>
#include "png.h"
#include "../src/tunit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <vector>

static void write_ppm(const char *path, TUnit &t)
{
    const int S = t.render_scale(), w = TUnit::W * S, h = TUnit::H * S;
    std::vector<uint32_t> px((size_t)w * h);
    t.render_rgba(px.data());
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (size_t i = 0; i < px.size(); i++) { fputc(px[i] & 255, f); fputc(px[i] >> 8 & 255, f); fputc(px[i] >> 16 & 255, f); }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "uso: run <romdir> <frames> [out.ppm] [coin=F] [start=F]\n"); return 1; }
    TUnit *t = new TUnit();
    std::string err;
    if (!t->load_roms(argv[1], err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    int frames = atoi(argv[2]);
    static TUnit *g_t = t; if (getenv("SNDLOG")) { t->snd_ctx = t; t->snd_hook = [](void *c, uint16_t v) { fprintf(stderr, "SND f=%u v=%04x\n", ((TUnit *)c)->frame, v); }; }
    const char *out = (argc > 3 && !strchr(argv[3], '=') && strcmp(argv[3], "dma") && strcmp(argv[3], "noaudio")) ? argv[3] : nullptr;
    int coin = -1, start = -1, diffn = 0;
    std::vector<std::pair<int, std::string>> ramdumps, paldumps; std::vector<int> palwatch; int pcf0 = 1 << 30, pcf1 = -1; std::string pcfile; std::vector<uint32_t> pclog; int ramseq0 = 0, ramseq1 = -1, ramseq_step = 0; std::string ramseq_dir; std::vector<std::array<int,4>> pokes; std::vector<std::array<int,3>> ucmds; bool credit_auto = false; int tearlog = 0; bool palframes = false; int palframes_from = 0, palframes_to = 0;
    int seq0 = -1, seq1 = -1, seqstep = 1; std::string seqdir;
    struct Press { int f, dur, port, mask, every, end; };
    std::vector<Press> presses;
    int diff_lvl = 0, diff_at = 0; const char *cmos_path = nullptr; const char *wav_path = nullptr; const char *png_path = nullptr; bool noaudio = false;
    for (int i = 4; i < argc; i++) {
        if (!strncmp(argv[i], "coin=", 5)) coin = atoi(argv[i] + 5);
        if (!strncmp(argv[i], "start=", 6)) start = atoi(argv[i] + 6);
        if (!strncmp(argv[i], "p=", 2)) { Press p{}; p.every = 0; p.end = 1 << 30; sscanf(argv[i] + 2, "%d,%d,%d,%x,%d,%d", &p.f, &p.dur, &p.port, &p.mask, &p.every, &p.end); presses.push_back(p); }
        if (!strncmp(argv[i], "cmos=", 5)) cmos_path = argv[i] + 5;
        if (!strncmp(argv[i], "ucmd=", 5)) { int a, b, c; if (sscanf(argv[i] + 5, "%d,%x,%x", &a, &b, &c) == 3) ucmds.push_back({a, b, c}); }
        if (!strcmp(argv[i], "creditauto")) credit_auto = true;
        if (!strncmp(argv[i], "wav=", 4)) wav_path = argv[i] + 4;
        if (!strcmp(argv[i], "noaudio")) noaudio = true;
        if (!strcmp(argv[i], "dma")) t->trace_dma = true;
        if (!strncmp(argv[i], "skippal=", 8)) t->dbg_skip_pal = atoi(argv[i]+8);
        if (!strncmp(argv[i], "skipmode=", 9)) t->dbg_skip_mode = atoi(argv[i]+9);
        if (!strncmp(argv[i], "export=", 7)) { t->export_dir = argv[i] + 7; std::filesystem::create_directories(t->export_dir); }
        if (!strncmp(argv[i], "ramdump=", 8)) { int fr = atoi(argv[i] + 8); const char *c = strchr(argv[i], ':'); if (c) ramdumps.push_back({fr, c + 1}); }
        if (!strncmp(argv[i], "paldump=", 8)) { int fr = atoi(argv[i] + 8); const char *c = strchr(argv[i], ':'); if (c) paldumps.push_back({fr, c + 1}); }
        if (!strncmp(argv[i], "palwatch=", 9)) { const char *q = argv[i] + 9; while (*q) { char *en; palwatch.push_back((int)strtol(q, &en, 16)); q = *en == ',' ? en + 1 : en; if (en == q - 0 && !*en) break; } }
        if (!strncmp(argv[i], "tearlog=", 8)) tearlog = atoi(argv[i] + 8);
        if (!strncmp(argv[i], "palframes=", 10)) { palframes = true; sscanf(argv[i] + 10, "%d,%d", &palframes_from, &palframes_to); }
        if (!strcmp(argv[i], "keepjunk")) t->hide_junk = false;
        if (!strcmp(argv[i], "cmostrace")) t->cmos_trace = true;
        if (!strncmp(argv[i], "poke=", 5)) { int a, b, c, d; if (sscanf(argv[i] + 5, "%d,%d,%d,%d", &a, &b, &c, &d) == 4) pokes.push_back({a, b, c, d}); }
        if (!strncmp(argv[i], "ramseq=", 7)) { char d[400]; if (sscanf(argv[i] + 7, "%d,%d,%d,%399s", &ramseq0, &ramseq1, &ramseq_step, d) == 4) ramseq_dir = d; }
        if (!strncmp(argv[i], "pctrace=", 8)) { char d[400]; if (sscanf(argv[i] + 8, "%d,%d,%399s", &pcf0, &pcf1, d) == 3) pcfile = d; }
        if (!strcmp(argv[i], "gaps=0")) t->fills.gaps_on = false;
        if (!strcmp(argv[i], "gaps=1")) t->fills.gap_need = 1;
        if (!strncmp(argv[i], "fills=", 6)) t->fills.load(argv[i] + 6);
        if (!strncmp(argv[i], "mod=", 4)) { std::string e; if (!t->mods.load_pack(argv[i] + 4, e)) fprintf(stderr, "mod: %s\n", e.c_str()); else t->mods_changed(); }
        if (!strncmp(argv[i], "diff=", 5)) diffn = atoi(argv[i]+5);
        if (!strcmp(argv[i], "freeplay")) t->dsw = 0xfc8d;
        if (!strncmp(argv[i], "diff=", 5)) { diff_lvl = atoi(argv[i] + 5); const char *at = strchr(argv[i], '@'); diff_at = at ? atoi(at + 1) : 0; }
        if (!strncmp(argv[i], "dsw=", 4)) t->dsw = (uint16_t)strtol(argv[i] + 4, nullptr, 16);
        if (!strncmp(argv[i], "png=", 4)) png_path = argv[i] + 4;
        if (!strncmp(argv[i], "onlypal=", 8)) { char *s = argv[i] + 8; while (*s) { t->only_pals.insert((int)strtol(s, &s, 16)); if (*s == ',') s++; } }
        if (!strncmp(argv[i], "seq=", 4)) { char d[512] = {0}; sscanf(argv[i] + 4, "%d,%d,%d,%511s", &seq0, &seq1, &seqstep, d); seqdir = d; std::filesystem::create_directories(seqdir); }
        if (!strncmp(argv[i], "exportfrom=", 11)) t->export_from_frame = atoi(argv[i] + 11);
        if (!strncmp(argv[i], "shadow=", 7)) t->shadow_alpha = atoi(argv[i]+7);
    }
    if (noaudio) t->audio_on = false;
    std::vector<int16_t> allpcm;
    for (int i = 4; i < argc; i++) if (!strncmp(argv[i], "dumpprog=", 9)) { FILE *pf = fopen(argv[i] + 9, "wb"); if (pf) { fwrite(t->prog_data(), 1, t->prog_size(), pf); fclose(pf); } }
    t->reset();
    if (cmos_path) t->load_cmos(cmos_path);
    printf("reset PC=%08X\n", t->cpu.pc());
    auto t0 = std::chrono::steady_clock::now();
    static int g_f = 0;
    if (getenv("SNDLOG")) { t->snd_hook = [](void *, uint16_t v) { printf("SND %d %03x\n", g_f, v); }; }
    for (int f = 0; f < frames; f++) {
        g_f = f;
        t->in1 = 0xffff;
        if (coin >= 0 && f >= coin && f < coin + 4) t->in1 &= ~0x0001;
        if (start >= 0 && f >= start && f < start + 4) t->in1 &= ~0x0004;
        t->in0 = 0xffff; t->in2 = 0xffff;
        for (auto &p : presses) {
            int rel = f - p.f;
            bool on = rel >= 0 && f < p.end && (p.every ? (rel % p.every) < p.dur : rel < p.dur);
            if (!on) continue;
            if (p.port == 0) t->in0 &= ~p.mask; else if (p.port == 1) t->in1 &= ~p.mask; else t->in2 &= ~p.mask;
        }
        if (pcf0 <= f && f <= pcf1) t->cpu.pc_log = &pclog; else if (t->cpu.pc_log) { t->cpu.pc_log = nullptr; FILE *pf = fopen(pcfile.c_str(), "wb"); if (pf) { fwrite(pclog.data(), 4, pclog.size(), pf); fclose(pf); } }
        for (auto &pk : pokes) if (f >= pk[0] && f <= pk[1]) t->ram_data()[pk[2]] = (uint16_t)pk[3];
        for (auto &uc : ucmds) if (f == uc[0]) t->ui_cmd(uc[1], uc[2]);
        if (credit_auto) t->set_credit_text(t->ram_data()[0x601f] == 0 ? 1 : 2);
        if (diff_lvl && f == diff_at) t->set_difficulty(diff_lvl);
        t->run_frame();
        if (!palwatch.empty()) for (int b : palwatch) {
            static std::map<int, uint32_t> last; uint32_t h = 2166136261u, br = 0; const uint16_t *pp = t->pal_data() + (b << 8);
            for (int i = 0; i < 256; i++) { h ^= pp[i]; h *= 16777619u; br += (pp[i] >> 10 & 31) + (pp[i] >> 5 & 31) + (pp[i] & 31); }
            if (!last.count(b) || last[b] != h) { printf("PAL block %02x changed at frame %d bright=%u\n", b, f, br); last[b] = h; }
        }
        if (tearlog && t->tear_last > tearlog) printf("TEAR frame %d px=%d\n", f, t->tear_last);
        if (getenv("DIMSCAN")) {   // blocks whose brightness drops >=12% in one frame (and are not fading out to black as a whole)
            static std::vector<uint32_t> lb(128, 0); const uint16_t *cur = t->pal_data(); std::string out; int nd = 0, nblk = 0;
            for (int b = 0; b < 128; b++) { uint32_t br = 0; for (int i = 0; i < 256; i++) br += (cur[(b << 8) + i] >> 10 & 31) + (cur[(b << 8) + i] >> 5 & 31) + (cur[(b << 8) + i] & 31);
                if (lb[b] > 300 && br * 100 < lb[b] * 88) { char q[64]; snprintf(q, sizeof q, " %02x:%u>%u", b, lb[b], br); out += q; nd++; } if (br) nblk++; lb[b] = br; }
            static std::vector<uint16_t> lastpal(32768);
            if (nd >= 6 && getenv("DIMDUMP")) { char nm[100]; snprintf(nm, sizeof nm, "/tmp/dimpal/b_%d.bin", f); FILE *q = fopen(nm, "wb"); if (q) { fwrite(lastpal.data(), 2, 32768, q); fclose(q); } snprintf(nm, sizeof nm, "/tmp/dimpal/a_%d.bin", f); q = fopen(nm, "wb"); if (q) { fwrite(cur, 2, 32768, q); fclose(q); } }
            memcpy(lastpal.data(), cur, 65536);
            if (nd) printf("DIM %d nd=%d active=%d%s\n", f, nd, nblk, out.c_str());
        }
        if (palframes) {   // per-frame palette change summary: entries changed, blocks touched
            static std::vector<uint16_t> pp(32768); const uint16_t *cur = t->pal_data(); int n = 0; std::set<int> bl;
            for (int i = 0; i < 32768; i++) if (cur[i] != pp[i]) { n++; bl.insert(i >> 8); pp[i] = cur[i]; }
            if (n && f >= palframes_from && f <= palframes_to) { printf("PALF %d n=%d blocks:", f, n); for (int b : bl) printf(" %02x", b); printf("\n"); }
        }
        { static bool lj = false; if (t->junk_active != lj) { printf("JUNK %s at frame %d\n", t->junk_active ? "start" : "end", f); lj = t->junk_active; } }
        for (auto &d : paldumps) if (d.first == f) { FILE *rf = fopen(d.second.c_str(), "wb"); if (rf) { fwrite(t->pal_data(), 2, 32768, rf); fclose(rf); } }
        if (ramseq_step > 0 && f >= ramseq0 && f <= ramseq1 && (f - ramseq0) % ramseq_step == 0) {
            fprintf(stderr, "RSMAP %d %u\n", f, t->frame); char nm[600]; snprintf(nm, sizeof nm, "%s/r%05d.bin", ramseq_dir.c_str(), f); FILE *rf = fopen(nm, "wb");
            if (rf) { fwrite(t->ram_data(), 2, t->ram_size(), rf); fclose(rf); }
            snprintf(nm, sizeof nm, "%s/p%05d.ppm", ramseq_dir.c_str(), f); write_ppm(nm, *t);
        }
        for (auto &d : ramdumps) if (d.first == f) { FILE *rf = fopen(d.second.c_str(), "wb"); if (rf) { fwrite(t->ram_data(), 2, t->ram_size(), rf); fclose(rf); } }
        if (seq0 >= 0 && f >= seq0 && f <= seq1 && (f - seq0) % seqstep == 0) {
            std::vector<uint16_t> ix(TUnit::W * TUnit::H);
            t->render_indices(ix.data());
            Image im; im.w = TUnit::W; im.h = TUnit::H; im.px.resize((size_t)im.w * im.h);
            t->render_rgba(im.px.data());   // scale 1 (no mods)
            for (size_t i = 0; i < im.px.size(); i++) if ((ix[i] & 0x7fff) == 0 || (ix[i] & 0x7fff) == 0x3f) im.px[i] = 0;   // palette block 0 = background fill, not a sprite pixel -> transparent
            char nm[600]; snprintf(nm, sizeof nm, "%s/f%05d.png", seqdir.c_str(), f);
            png_save(nm, im);
        }
        if (diffn && f >= frames - diffn) {
            static std::vector<uint16_t> prev, cur(TUnit::W * TUnit::H); int d = 0, nz = 0;
            t->render_indices(cur.data());
            for (size_t i = 0; i < cur.size(); i++) { if (!prev.empty() && prev[i] != cur[i]) d++; if (cur[i]) nz++; }
            printf("F %d diff=%d nonzero=%d dma=%u\n", f, d, nz, t->dma_count);
            prev = cur;
        }
        if (t->audio_on) { auto &v = t->dcs.pcm(); allpcm.insert(allpcm.end(), v.begin(), v.end()); v.clear(); }
        if (f % 60 == 59) printf("frame %d pc=%08X dma=%u\n", f + 1, t->cpu.pc(), t->dma_count);
    }
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    { static uint16_t ix[TUnit::W * TUnit::H]; t->render_indices(ix); uint32_t h = 2166136261u; for (int i = 0; i < TUnit::W * TUnit::H; i++) { h ^= ix[i]; h *= 16777619u; } printf("hash=%08X\n", h); }
    printf("%d frames in %.2fs (%.1f fps) final PC=%08X dma=%u\n", frames, s, frames / s, t->cpu.pc(), t->dma_count);
    if (t->audio_on) printf("audio: %zu muestras (%.1f s a 44100), dsp ciclos=%llu llamadas=%llu\n", allpcm.size(), allpcm.size() / 44100.0, (unsigned long long)t->dcs.dsp_cycles_run, (unsigned long long)t->dcs.dsp_run_calls);
    if (wav_path && !allpcm.empty()) {
        FILE *w = fopen(wav_path, "wb"); uint32_t n = allpcm.size() * 2, v;
        fwrite("RIFF", 1, 4, w); v = 36 + n; fwrite(&v, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w);
        v = 16; fwrite(&v, 4, 1, w); uint16_t u = 1; fwrite(&u, 2, 1, w); fwrite(&u, 2, 1, w);
        v = 44100; fwrite(&v, 4, 1, w); v = 88200; fwrite(&v, 4, 1, w); u = 2; fwrite(&u, 2, 1, w); u = 16; fwrite(&u, 2, 1, w);
        fwrite("data", 1, 4, w); fwrite(&n, 4, 1, w); fwrite(allpcm.data(), 2, allpcm.size(), w); fclose(w);
    }
    if (out) write_ppm(out, *t);
    if (png_path) { const int S = t->render_scale(); Image im; im.w = TUnit::W * S; im.h = TUnit::H * S; im.px.resize((size_t)im.w * im.h); t->render_rgba(im.px.data()); png_save(png_path, im); }
    if (cmos_path) t->save_cmos(cmos_path);
    return 0;
}
