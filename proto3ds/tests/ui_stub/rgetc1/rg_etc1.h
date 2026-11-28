#pragma once

#include <cstdint>

namespace rg_etc1 {
inline void pack_etc1_block_init() {}
inline void unpack_etc1_block(const uint8_t*, uint32_t pixels[16]) {
    for (int i = 0; i < 16; ++i) pixels[i] = 0xFFFFFFFFu;
}
}
