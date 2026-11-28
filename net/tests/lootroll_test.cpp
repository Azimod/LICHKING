// lootroll_test — WotLK SMSG_LOOT_START_ROLL (map, slot, item, optional item count, countdown and vote mask), the
// corresponding CMSG_LOOT_ROLL slot/vote, notifications, duplicate starts, and countdown expiry.
#include <cstdio>
#include <string>
#include <vector>

#include "../game.hpp"

using namespace w3n;

static int g_fail = 0, g_ok = 0;
#define CHECK(c, ...) do { if (c) ++g_ok; else { ++g_fail; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

int main() {
    GameSession s;
    std::vector<std::pair<uint16_t, Bytes>> out;
    s.tap = [&](uint32_t, int dir, uint16_t op, const Bytes& d) { if (dir == 1) out.push_back({op, d}); };
    const uint64_t me = 0x77, mate = 0x88, wolf = 0xF130000045000101ull;
    {   // ourselves: the session learns its own guid from the object created with the SELF flag
        Writer w;
        w.u32(1); w.u8(2); w.packedGuid(me); w.u8(4);
        w.u16(0x71); w.u32(0); w.u16(0); w.u32(0); for (int k = 0; k < 5; ++k) w.f32(0);
        for (int k = 0; k < 9; ++k) w.f32(7);
        w.u32(1);
        w.u8(1); w.u32(0x7); w.u32((uint32_t)me); w.u32(0); w.u32(0x19);
        s.handle(0x0A9, w.b, 1);
        s.update(2);
    }
    {   // Hogger's loot: the item's query answer so the lines carry its name
        ItemInfo i; i.entry = 1959; i.name = "Cold Iron Pick"; i.quality = 2; i.bonding = 2;
        s.testSetItemInfo(i);
    }
    auto start = [&](uint32_t slot, uint32_t item, bool itemCount, uint8_t voteMask, uint32_t ms) {
        Writer w;
        w.u64(wolf); w.u32(571); w.u32(slot); w.u32(item); w.u32(0); w.u32(0);
        if (itemCount) w.u32(1);
        w.u32(60000); w.u8(voteMask);
        s.handle(0x2A1, w.b, ms);
    };
    auto lastChat = [&]() { return s.chat.empty() ? std::string() : s.lineText(s.chat.back()); };
    start(17, 1959, false, 0x7, 1000);
    CHECK(s.lootRolls.size() == 1 && s.lootRolls[0].slot == 17 && s.lootRolls[0].itemId == 1959 &&
          s.lootRolls[0].voteMask == 7 && s.lootRolls[0].countdownMs == 60000,
          "WotLK packet without itemCount keeps map, slot, item and countdown aligned");
    start(17, 1959, false, 0x7, 1500);
    CHECK(s.lootRolls.size() == 1, "the same roll sent again is one window");
    start(18, 2000, true, 0x5, 2000);
    CHECK(s.lootRolls.size() == 2 && s.lootRolls[1].slot == 18 && s.lootRolls[1].itemId == 2000 &&
          s.lootRolls[1].voteMask == 5,
          "WotLK itemCount is consumed before countdown and vote mask");
    // our choice: Need on the first
    s.rollLoot(0, kRollNeed, 3000);
    CHECK(s.lootRolls.size() == 1 && s.lootRolls[0].slot == 18, "answered roll leaves the second roll");
    CHECK(!out.empty() && out.back().first == 0x2A0 && out.back().second.size() == 13 &&
          out.back().second[8] == 17 && out.back().second[12] == kRollNeed,
          "CMSG_LOOT_ROLL carries the real slot 17 and Need");
    {
        Reader r(out.back().second);
        CHECK(r.u64() == wolf && r.u32() == 17 && r.u8() == kRollNeed && !r.bad && !r.left(),
              "Need vote body is looted GUID + real slot + vote");
    }
    s.rollLoot(0, kRollGreed, 3100);
    CHECK(s.lootRolls.empty() && out.back().second.size() == 13 && out.back().second[8] == 18 &&
          out.back().second[12] == kRollGreed,
          "CMSG_LOOT_ROLL carries the real slot 18 and Greed");
    // the others: a mate chose Greed (number 0), then the throws, then the winner
    auto roll = [&](uint64_t who, uint8_t number, uint8_t type, uint32_t ms) {
        Writer w;
        w.u64(wolf); w.u32(17); w.u64(who); w.u32(1959); w.u32(0); w.u32(0); w.u8(number); w.u8(type);
        s.handle(0x2A2, w.b, ms);
    };
    roll(me, 0, kRollNeed, 3200);
    CHECK(lastChat() == "You have selected Need for: [Cold Iron Pick]", "own choice: '%s'", lastChat().c_str());
    roll(mate, 0, kRollPass, 3300);
    CHECK(lastChat().find("passed on: [Cold Iron Pick]") != std::string::npos, "a pass: '%s'", lastChat().c_str());
    roll(me, 87, kRollNeed, 4100);
    CHECK(lastChat() == "Need Roll - 87 for [Cold Iron Pick] by You", "the throw: '%s'", lastChat().c_str());
    {
        Writer w;
        w.u64(wolf); w.u32(17); w.u32(1959); w.u32(0); w.u32(0); w.u64(me); w.u8(87); w.u8(kRollNeed);
        s.handle(0x29F, w.b, 4200);
    }
    CHECK(lastChat() == "You won: [Cold Iron Pick] (Need 87)", "won: '%s'", lastChat().c_str());
    // everyone passed on the second item: its window goes
    {
        Writer w;
        w.u64(wolf); w.u32(18); w.u32(2000); w.u32(0); w.u32(0);
        s.handle(0x29E, w.b, 5300);
    }
    CHECK(s.lootRolls.empty() && lastChat() == "Everyone passed on: [Item 2000]", "all passed: '%s'", lastChat().c_str());
    // a roll nobody answers is gone when the countdown ends (the server passes for us)
    start(19, 1959, false, 0x7, 10000);
    s.update(69000);
    CHECK(s.lootRolls.size() == 1 && s.lootRolls[0].slot == 19 && s.lootRolls[0].leftMs(69000) == 1000,
          "still there 1 s before the end");
    s.update(70001);
    CHECK(s.lootRolls.empty(), "timed out");
    // a truncated packet is ignored
    { Writer w; w.u64(wolf); w.u32(3); s.handle(0x2A1, w.b, 71000); }
    CHECK(s.lootRolls.empty(), "short START_ROLL ignored");
    std::printf("LOOT ROLL: %d checks, %d failed -> %s\n", g_ok + g_fail, g_fail, g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
