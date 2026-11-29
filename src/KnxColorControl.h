#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace KnxColorControl {
inline uint8_t cctPosition(uint16_t kelvin, uint16_t warm, uint16_t cool) {
    if (warm >= cool) return 0;
    kelvin = std::max(warm, std::min(cool, kelvin));
    return (uint32_t(kelvin - warm) * 255 + (cool - warm) / 2) / (cool - warm);
}
inline uint16_t cctKelvin(uint8_t position, uint16_t warm, uint16_t cool) {
    if (warm >= cool) return warm;
    return warm + (uint32_t(cool - warm) * position + 127) / 255;
}
// Reject reserved bits atomically before any command takeover.
inline bool relative(const uint8_t* data, size_t size, bool white, uint8_t& mask, bool& starts) {
    if (!data || size != (white ? 5u : 3u)) return false;
    mask = white ? data[4] : 14;
    if (mask & 0xf0) return false;
    starts = false;
    for (unsigned i = 0; i < (white ? 4u : 3u); ++i) {
        if (data[i] & 0xf0) return false;
        if ((mask & (8u >> i)) && (data[i] & 7)) starts = true;
    }
    return true;
}
inline bool absoluteWhite(const uint8_t* data, size_t size) {
    return data && size == 6 && data[4] == 0 && !(data[5] & 0xf0);
}
struct Ramp {
    bool active = false, increase = false;
    int16_t remaining = -1;
    uint32_t started = 0, last = 0, rest = 0;
    void start(uint8_t control, uint32_t now) {
        const uint8_t code = control & 7;
        active = code != 0; increase = control & 8;
        remaining = code <= 1 ? -1 : (255 + (1 << (code - 1)) - 1) / (1 << (code - 1));
        started = last = now; rest = 0;
    }
    int16_t step(uint32_t now, uint32_t duration) {
        if (!active) return 0;
        duration = std::max<uint32_t>(100, std::min<uint32_t>(60000, duration));
        const uint32_t age = now - started;
        if (age > duration + 2000) { active = false; return 0; }
        const uint32_t elapsed = now - last;
        if (elapsed < 40) return 0;
        last = now;
        const uint32_t scaled = 255u * std::min(elapsed, duration) + rest;
        int16_t delta = scaled / duration;
        rest = scaled % duration;
        if (remaining >= 0) {
            delta = std::min(delta, remaining); remaining -= delta;
            if (!remaining) active = false;
        }
        return increase ? delta : -delta;
    }
};
}
