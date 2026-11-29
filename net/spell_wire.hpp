// WotLK 3.3.5a spell packet layouts shared by GameSession and focused tests.
#pragma once

#include <cmath>
#include <cstdint>

#include "wire.hpp"

namespace w3n::spellwire {

struct CastTargets {
    uint32_t flags = 0;
    uint64_t object = 0;
    bool hasDestination = false;
    float destination[3] = {0, 0, 0};
};

struct SpellStart {
    uint64_t caster = 0;
    uint32_t spell = 0, castFlags = 0, castMs = 0;
    CastTargets targets;
};

struct SpellGo {
    uint64_t castItem = 0, caster = 0;
    uint32_t spell = 0, castFlags = 0, timestamp = 0;
    uint64_t targets[4] = {0, 0, 0, 0};
    uint8_t nTargets = 0;
    CastTargets castTargets;
};

struct ChannelStart {
    uint64_t caster = 0;
    uint32_t spell = 0, durationMs = 0;
};

struct ChannelUpdate {
    uint64_t caster = 0;
    uint32_t remainingMs = 0;
};

inline bool readCastTargets(Reader& r, CastTargets& targets) {
    targets = CastTargets{};
    targets.flags = r.u32();
    auto readObject = [&](uint64_t* out) {
        const uint64_t guid = r.packedGuid();
        if (out) *out = guid;
    };
    auto readLocation = [&](float* out) {
        r.packedGuid();  // transport GUID
        const float x = r.f32(), y = r.f32(), z = r.f32();
        if (out) {
            out[0] = x;
            out[1] = y;
            out[2] = z;
        }
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    };

    // Object targets share one packed GUID in SpellCastTargets.
    if (targets.flags & (0x0002u | 0x0004u | 0x0400u | 0x0800u)) readObject(&targets.object);
    if (targets.flags & (0x0010u | 0x0100u)) readObject(nullptr);
    if (targets.flags & 0x0020u) readLocation(nullptr);
    if (targets.flags & 0x0040u) {
        targets.hasDestination = true;
        if (!readLocation(targets.destination)) r.bad = true;
    }
    if (targets.flags & 0x0200u) r.cstr();
    return !r.bad;
}

inline bool parseSpellStart(Reader& r, SpellStart& packet) {
    packet = SpellStart{};
    r.packedGuid();  // casting item
    packet.caster = r.packedGuid();
    r.u8();          // cast count
    packet.spell = r.u32();
    packet.castFlags = r.u32();
    packet.castMs = r.u32();
    if (r.bad || !readCastTargets(r, packet.targets)) return false;
    return true;
}

inline bool parseSpellGo(Reader& r, SpellGo& packet) {
    packet = SpellGo{};
    packet.castItem = r.packedGuid();
    packet.caster = r.packedGuid();
    r.u8();  // cast count
    packet.spell = r.u32();
    packet.castFlags = r.u32();
    packet.timestamp = r.u32();
    const uint8_t hitCount = r.u8();
    for (uint16_t i = 0; i < hitCount; ++i) {
        const uint64_t target = r.u64();  // WotLK hit GUIDs are full uint64 values, not packed GUIDs.
        if (packet.nTargets < 4) packet.targets[packet.nTargets++] = target;
    }
    const uint8_t missCount = r.u8();
    for (uint16_t i = 0; i < missCount; ++i) {
        r.u64();  // missed target
        const uint8_t reason = r.u8();
        if (reason == 11) r.u8();  // SPELL_MISS_REFLECT has a reflect result byte.
    }
    if (r.bad || !readCastTargets(r, packet.castTargets)) return false;
    return true;
}

inline bool parseChannelStart(Reader& r, ChannelStart& packet) {
    packet = ChannelStart{};
    packet.caster = r.packedGuid();
    packet.spell = r.u32();
    packet.durationMs = r.u32();
    return !r.bad;
}

inline bool parseChannelUpdate(Reader& r, ChannelUpdate& packet) {
    packet = ChannelUpdate{};
    packet.caster = r.packedGuid();
    packet.remainingMs = r.u32();
    return !r.bad;
}

}  // namespace w3n::spellwire
