// romcheck <folder>: tells which ROM files of the set are there, missing or wrong. Exit code 0 = complete.
#include "../src/romset.h"
int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "romcheck <rom folder>\n"); return 2; }
    int bad = 0; static const char *K[3] = {"programa", "graficos", "sonido"};
    for (const RomFile &r : ROMSET) {
        const std::string p = rom_find(argv[1], r.name); uint32_t c = 0; const bool have = !p.empty(), ok = have && rom_crc(p, c) && c == r.crc;
        if (!ok) bad++;
        const std::string as = have ? std::filesystem::path(p).filename().string() : "";
        printf("  %s %-9s %-9s%s\n", ok ? "[OK]   " : have ? "[OTRA] " : "[FALTA]", r.name, K[r.kind], !ok && have ? "  no es la version L3.1 (o esta danado)" : have && as != r.name ? ("  (tu copia lo llama " + as + ")").c_str() : "");
    }
    return bad ? 1 : 0;
}
