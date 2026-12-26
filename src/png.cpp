#include "png.h"
#include <stdio.h>
#include <string.h>

namespace {

// ---- inflate (RFC 1951), compact canonical-Huffman decoder ----
struct Bits {
    const uint8_t *p; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0; bool bad = false;
    int get(int need) {
        while (cnt < need) { if (pos >= n) { bad = true; return 0; } buf |= (uint32_t)p[pos++] << cnt; cnt += 8; }
        int v = buf & ((1u << need) - 1); buf >>= need; cnt -= need; return v;
    }
};
struct Huff { uint16_t count[16]; uint16_t sym[320]; };
void build(Huff &h, const uint8_t *len, int n)
{
    memset(h.count, 0, sizeof h.count);
    for (int i = 0; i < n; i++) h.count[len[i]]++;
    h.count[0] = 0;
    uint16_t offs[16]; offs[1] = 0;
    for (int i = 1; i < 15; i++) offs[i + 1] = offs[i] + h.count[i];
    for (int i = 0; i < n; i++) if (len[i]) h.sym[offs[len[i]]++] = i;
}
int decode(Bits &b, const Huff &h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        code |= b.get(1);
        int c = h.count[len];
        if (code - c < first) return h.sym[index + (code - first)];
        index += c; first += c; first <<= 1; code <<= 1;
        if (b.bad) return -1;
    }
    return -1;
}
bool inflate(const uint8_t *src, size_t n, std::vector<uint8_t> &out)
{
    static const uint16_t lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const uint16_t le[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const uint16_t db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const uint16_t de[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    Bits b{src, n};
    int last;
    do {
        last = b.get(1);
        int type = b.get(2);
        if (b.bad) return false;
        if (type == 0) {
            b.buf = 0; b.cnt = 0;
            if (b.pos + 4 > n) return false;
            unsigned len = src[b.pos] | (src[b.pos + 1] << 8); b.pos += 4;
            if (b.pos + len > n) return false;
            out.insert(out.end(), src + b.pos, src + b.pos + len); b.pos += len;
        } else if (type == 1 || type == 2) {
            Huff hl, hd; uint8_t lens[320];
            if (type == 1) {
                int i = 0;
                for (; i < 144; i++) lens[i] = 8; for (; i < 256; i++) lens[i] = 9;
                for (; i < 280; i++) lens[i] = 7; for (; i < 288; i++) lens[i] = 8;
                build(hl, lens, 288);
                for (i = 0; i < 30; i++) lens[i] = 5;
                build(hd, lens, 30);
            } else {
                int nlen = b.get(5) + 257, ndist = b.get(5) + 1, ncode = b.get(4) + 4;
                static const uint8_t ord[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                uint8_t cl[19] = {0};
                for (int i = 0; i < ncode; i++) cl[ord[i]] = b.get(3);
                Huff hc; build(hc, cl, 19);
                int idx = 0;
                while (idx < nlen + ndist) {
                    int s = decode(b, hc);
                    if (s < 0) return false;
                    if (s < 16) lens[idx++] = s;
                    else {
                        int rep, v = 0;
                        if (s == 16) { if (!idx) return false; v = lens[idx - 1]; rep = 3 + b.get(2); }
                        else if (s == 17) rep = 3 + b.get(3);
                        else rep = 11 + b.get(7);
                        if (idx + rep > nlen + ndist) return false;
                        while (rep--) lens[idx++] = v;
                    }
                }
                build(hl, lens, nlen);
                build(hd, lens + nlen, ndist);
            }
            for (;;) {
                int s = decode(b, hl);
                if (s < 0) return false;
                if (s < 256) out.push_back((uint8_t)s);
                else if (s == 256) break;
                else {
                    s -= 257; if (s >= 29) return false;
                    int len = lb[s] + b.get(le[s]);
                    int ds = decode(b, hd); if (ds < 0 || ds >= 30) return false;
                    size_t dist = db[ds] + b.get(de[ds]);
                    if (dist > out.size()) return false;
                    size_t from = out.size() - dist;
                    for (int i = 0; i < len; i++) out.push_back(out[from + i]);
                }
                if (b.bad) return false;
            }
        } else return false;
    } while (!last);
    return true;
}

uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
uint32_t crc_table[256]; bool crc_init = false;
uint32_t crc32(uint32_t c, const uint8_t *d, size_t n)
{
    if (!crc_init) { for (uint32_t i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = x & 1 ? 0xedb88320u ^ (x >> 1) : x >> 1; crc_table[i] = x; } crc_init = true; }
    c = ~c; while (n--) c = crc_table[(c ^ *d++) & 255] ^ (c >> 8); return ~c;
}
void put32(std::vector<uint8_t> &v, uint32_t x) { v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x); }
void chunk(std::vector<uint8_t> &f, const char *t, const std::vector<uint8_t> &d)
{
    put32(f, (uint32_t)d.size());
    std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end());
    f.insert(f.end(), td.begin(), td.end());
    put32(f, crc32(0, td.data(), td.size()));
}
} // namespace

bool png_load(const std::string &path, Image &img, std::string &err)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) { err = "no se puede abrir " + path; return false; }
    std::vector<uint8_t> d; static uint8_t tmp[65536]; size_t r;
    while ((r = fread(tmp, 1, sizeof tmp, f)) > 0) d.insert(d.end(), tmp, tmp + r);
    fclose(f);
    static const uint8_t sig[8] = {137,80,78,71,13,10,26,10};
    if (d.size() < 33 || memcmp(d.data(), sig, 8)) { err = "no es PNG: " + path; return false; }
    size_t p = 8; int w = 0, h = 0, depth = 0, ctype = 0, inter = 0;
    std::vector<uint8_t> idat, plte, trns;
    while (p + 12 <= d.size()) {
        uint32_t len = be32(&d[p]); const uint8_t *t = &d[p + 4];
        if (p + 12 + len > d.size()) break;
        const uint8_t *cd = &d[p + 8];
        if (!memcmp(t, "IHDR", 4)) { w = be32(cd); h = be32(cd + 4); depth = cd[8]; ctype = cd[9]; inter = cd[12]; }
        else if (!memcmp(t, "PLTE", 4)) plte.assign(cd, cd + len);
        else if (!memcmp(t, "tRNS", 4)) trns.assign(cd, cd + len);
        else if (!memcmp(t, "IDAT", 4)) idat.insert(idat.end(), cd, cd + len);
        else if (!memcmp(t, "IEND", 4)) break;
        p += 12 + len;
    }
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || depth != 8 || inter) { err = "PNG no soportado (usa 8 bits, sin entrelazado): " + path; return false; }
    int ch = ctype == 6 ? 4 : ctype == 2 ? 3 : ctype == 0 ? 1 : ctype == 4 ? 2 : ctype == 3 ? 1 : 0;
    if (!ch || idat.size() < 6) { err = "PNG no soportado: " + path; return false; }
    d.clear(); d.shrink_to_fit();            // low-memory targets: free the file bytes before decoding
    std::vector<uint8_t> raw;
    raw.reserve((size_t)h * (1 + (size_t)w * ch));   // exact size: no doubling while inflating
    if (!inflate(idat.data() + 2, idat.size() - 2, raw) || raw.size() < (size_t)h * (1 + (size_t)w * ch)) { err = "PNG dañado: " + path; return false; }
    idat.clear(); idat.shrink_to_fit();
    int stride = w * ch;
    std::vector<uint8_t> cur(stride), prev(stride, 0);
    img.w = w; img.h = h; img.px.assign((size_t)w * h, 0);
    for (int y = 0; y < h; y++) {
        const uint8_t *row = &raw[(size_t)y * (stride + 1)];
        int ft = row[0]; row++;
        for (int i = 0; i < stride; i++) {
            int a = i >= ch ? cur[i - ch] : 0, b = prev[i], c = i >= ch ? prev[i - ch] : 0, x = row[i];
            switch (ft) {
            case 1: x += a; break; case 2: x += b; break; case 3: x += (a + b) / 2; break;
            case 4: { int pa = abs(b - c), pb = abs(a - c), pc = abs(a + b - 2 * c); x += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c); break; }
            default: break;
            }
            cur[i] = (uint8_t)x;
        }
        for (int x = 0; x < w; x++) {
            const uint8_t *s = &cur[x * ch]; int r, g, bl, al = 255;
            if (ctype == 6) { r = s[0]; g = s[1]; bl = s[2]; al = s[3]; }
            else if (ctype == 2) { r = s[0]; g = s[1]; bl = s[2]; }
            else if (ctype == 0) { r = g = bl = s[0]; }
            else if (ctype == 4) { r = g = bl = s[0]; al = s[1]; }
            else { int i = s[0]; if ((size_t)i * 3 + 2 >= plte.size()) i = 0; r = plte[i*3]; g = plte[i*3+1]; bl = plte[i*3+2]; al = (size_t)i < trns.size() ? trns[i] : 255; }
            img.px[(size_t)y * w + x] = (uint32_t)al << 24 | bl << 16 | g << 8 | r;
        }
        prev = cur;
    }
    return true;
}

bool png_save(const std::string &path, const Image &img)
{
    std::vector<uint8_t> raw;
    for (int y = 0; y < img.h; y++) {
        raw.push_back(0);
        for (int x = 0; x < img.w; x++) { uint32_t c = img.px[(size_t)y * img.w + x]; raw.push_back(c); raw.push_back(c >> 8); raw.push_back(c >> 16); raw.push_back(c >> 24); }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size() || i == 0; ) {
        size_t n = raw.size() - i; if (n > 65535) n = 65535;
        bool last = i + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255);
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n); i += n;
        if (last) break;
    }
    put32(z, (b << 16) | a);
    std::vector<uint8_t> f = {137,80,78,71,13,10,26,10}, ih;
    put32(ih, img.w); put32(ih, img.h); ih.push_back(8); ih.push_back(6); ih.push_back(0); ih.push_back(0); ih.push_back(0);
    chunk(f, "IHDR", ih); chunk(f, "IDAT", z); chunk(f, "IEND", {});
    FILE *o = fopen(path.c_str(), "wb");
    if (!o) return false;
    fwrite(f.data(), 1, f.size(), o); fclose(o);
    return true;
}

bool png_save_indexed(const std::string &path, int w, int h, const std::vector<uint8_t> &idx, const std::vector<uint32_t> &pal, bool transparent0)
{
    std::vector<uint8_t> raw;
    for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), idx.begin() + (size_t)y * w, idx.begin() + (size_t)(y + 1) * w); }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size() || i == 0; ) {
        size_t n = raw.size() - i; if (n > 65535) n = 65535;
        bool last = i + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255);
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n); i += n;
        if (last) break;
    }
    put32(z, (b << 16) | a);
    std::vector<uint8_t> f = {137,80,78,71,13,10,26,10}, ih, pl;
    put32(ih, w); put32(ih, h); ih.push_back(8); ih.push_back(3); ih.push_back(0); ih.push_back(0); ih.push_back(0);
    for (int i = 0; i < 256; i++) { uint32_t c = i < (int)pal.size() ? pal[i] : 0xff000000u; pl.push_back(c & 255); pl.push_back(c >> 8 & 255); pl.push_back(c >> 16 & 255); }
    chunk(f, "IHDR", ih); chunk(f, "PLTE", pl);
    if (transparent0) chunk(f, "tRNS", std::vector<uint8_t>{0});
    chunk(f, "IDAT", z); chunk(f, "IEND", {});
    FILE *o = fopen(path.c_str(), "wb");
    if (!o) return false;
    fwrite(f.data(), 1, f.size(), o); fclose(o);
    return true;
}
