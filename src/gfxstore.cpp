#include "gfxstore.h"
#include <string.h>

void RamGfx::read(uint32_t off, uint8_t *dst, uint32_t n)
{
    uint32_t sz = (uint32_t)data.size();
    if (off >= sz) { memset(dst, 0, n); return; }
    uint32_t c = (n < sz - off) ? n : sz - off;
    memcpy(dst, &data[off], c);
    if (c < n) memset(dst + c, 0, n - c);
}
