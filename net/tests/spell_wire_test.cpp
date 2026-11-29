#include <cmath>
#include <cstdio>

#include "spell_wire.hpp"

static int fails = 0, checks = 0;
#define CHECK(condition, ...) do { ++checks; if (!(condition)) { ++fails; std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); } } while (0)

int main() {
    const uint64_t caster = 0xF130000012345678ull;
    const uint64_t target = 0xF1300000ABCDEF01ull;
    const uint64_t miss = 0xF13000000000FEDCull;
    {
        w3n::Writer w;
        w.packedGuid(0);
        w.packedGuid(caster);
        w.u8(3);
        w.u32(133);
        w.u32(0x20);
        w.u32(2400);
        w.u32(0x42);  // unit plus destination
        w.packedGuid(target);
        w.packedGuid(0);  // transport
        w.f32(12.5f); w.f32(-3.25f); w.f32(8.0f);
        w3n::Reader r(w.b);
        w3n::spellwire::SpellStart packet;
        CHECK(w3n::spellwire::parseSpellStart(r, packet), "SMSG_SPELL_START parses");
        CHECK(packet.caster == caster && packet.spell == 133 && packet.castFlags == 0x20 && packet.castMs == 2400,
              "SMSG_SPELL_START fixed fields");
        CHECK(packet.targets.object == target && packet.targets.hasDestination &&
              std::fabs(packet.targets.destination[0] - 12.5f) < 0.001f &&
              std::fabs(packet.targets.destination[1] + 3.25f) < 0.001f,
              "SpellCastTargets object and destination are read in order");
    }
    {
        w3n::Writer w;
        w.packedGuid(0);
        w.packedGuid(caster);
        w.u8(4);
        w.u32(133);
        w.u32(0x20);  // cast flags
        w.u32(123456);  // server timestamp
        w.u8(1);
        w.u64(target);  // hit GUID is a full 64-bit value in WotLK
        w.u8(1);
        w.u64(miss);
        w.u8(11);  // reflect
        w.u8(2);   // reflect result
        w.u32(0x40);  // destination target
        w.packedGuid(0);
        w.f32(20.0f); w.f32(4.0f); w.f32(1.5f);
        w3n::Reader r(w.b);
        w3n::spellwire::SpellGo packet;
        CHECK(w3n::spellwire::parseSpellGo(r, packet), "SMSG_SPELL_GO parses");
        CHECK(packet.caster == caster && packet.spell == 133 && packet.castFlags == 0x20 && packet.timestamp == 123456,
              "SMSG_SPELL_GO fixed fields");
        CHECK(packet.nTargets == 1 && packet.targets[0] == target, "full hit GUID survives cast flags, miss and reflect data");
        CHECK(packet.castTargets.hasDestination && std::fabs(packet.castTargets.destination[0] - 20.0f) < 0.001f,
              "SpellCastTargets destination follows hit/miss lists");

        w3n::Bytes truncated = w.b;
        truncated.pop_back();
        w3n::Reader shortReader(truncated);
        CHECK(!w3n::spellwire::parseSpellGo(shortReader, packet), "truncated destination is rejected");
    }
    {
        w3n::Writer w;
        w.packedGuid(caster);
        w.u32(5143);
        w.u32(5000);
        w3n::Reader r(w.b);
        w3n::spellwire::ChannelStart packet;
        CHECK(w3n::spellwire::parseChannelStart(r, packet), "MSG_CHANNEL_START parses");
        CHECK(packet.caster == caster && packet.spell == 5143 && packet.durationMs == 5000,
              "channel spell and duration");

        w3n::Writer update;
        update.packedGuid(caster);
        update.u32(0);
        w3n::Reader updateReader(update.b);
        w3n::spellwire::ChannelUpdate stopped;
        CHECK(w3n::spellwire::parseChannelUpdate(updateReader, stopped), "MSG_CHANNEL_UPDATE parses");
        CHECK(stopped.caster == caster && stopped.remainingMs == 0, "zero remaining time ends the channel");
    }
    std::printf("SPELL WIRE: %d checks, %d failed -> %s\n", checks, fails, fails ? "FAILED" : "PASS");
    return fails ? 1 : 0;
}
