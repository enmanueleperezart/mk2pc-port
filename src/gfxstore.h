// Graphics ROM storage: the blitter reads the 12 MB sprite ROM through this interface.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

class GfxStore {
public:
    virtual ~GfxStore() {}
    virtual uint32_t size() const = 0;
    virtual void read(uint32_t off, uint8_t *dst, uint32_t n) = 0;   // bytes beyond size() read as 0
};

class RamGfx : public GfxStore {
public:
    std::vector<uint8_t> data;
    uint32_t size() const override { return (uint32_t)data.size(); }
    void read(uint32_t off, uint8_t *dst, uint32_t n) override;
};
