// SMSG_LOOT_RESPONSE (3.3.5a): owner-loot eligibility and regular/quest item alignment.
#include <cstdio>
#include <algorithm>
#include <vector>

#include "../game.hpp"

using namespace w3n;

static int g_fail = 0, g_ok = 0;
#define CHECK(c, ...) do { if (c) ++g_ok; else { ++g_fail; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void writeLootItem(Writer& w, uint8_t slot, uint32_t itemId, uint32_t count, uint8_t slotType) {
    w.u8(slot);
    w.u32(itemId);
    w.u32(count);
    w.u32(0);          // display id
    w.u32(0);          // random suffix
    w.u32(0);          // random property id
    w.u8(slotType);
}

int main() {
    GameSession s;
    std::vector<std::pair<uint16_t, Bytes>> out;
    s.tap = [&](uint32_t, int dir, uint16_t op, const Bytes& data) {
        if (dir == 1) out.push_back({op, data});
    };

    constexpr uint64_t corpse = 0xF130000045000101ull;
    Writer packet;
    packet.u64(corpse);
    packet.u8(1);              // lootType
    packet.u32(0);             // no gold
    packet.u8(2);              // two regular items
    writeLootItem(packet, 0, 111, 2, kLootSlotOwner);
    writeLootItem(packet, 1, 333, 1, 1);  // roll ongoing: visible, not directly lootable
    packet.u8(1);              // one quest item
    writeLootItem(packet, 2, 222, 3, kLootSlotAllow);

    s.handle(0x160, packet.b, 1000);
    CHECK(s.lootWindow.open && s.lootWindow.guid == corpse, "loot window opens for the response");
    CHECK(s.lootWindow.money == 0, "zero copper stays zero");
    CHECK(s.lootWindow.items.size() == 3, "regular and quest items are both retained");
    if (s.lootWindow.items.size() == 3) {
        CHECK(s.lootWindow.items[0].slot == 0 && s.lootWindow.items[0].itemId == 111 &&
              s.lootWindow.items[0].count == 2 &&
              s.lootWindow.items[0].lootSlotType == kLootSlotOwner &&
              s.lootWindow.items[0].lootable(), "OWNER item is retained and lootable");
        CHECK(s.lootWindow.items[1].itemId == 333 && !s.lootWindow.items[1].lootable(),
              "locked regular item is retained but not lootable");
        CHECK(s.lootWindow.items[2].slot == 2 && s.lootWindow.items[2].itemId == 222 &&
              s.lootWindow.items[2].count == 3 &&
              s.lootWindow.items[2].lootSlotType == kLootSlotAllow &&
              s.lootWindow.items[2].lootable(), "quest item follows regular items without misalignment");
    }

    s.takeLoot(1, 1050);
    CHECK(out.empty(), "a locked item cannot be requested directly");
    s.takeAllLoot(1100);
    CHECK(out.size() == 2, "take all sends only the two lootable item requests");
    if (out.size() == 2) {
        CHECK(out[0].first == 0x108 && out[0].second.size() == 1 && out[0].second[0] == 0,
              "OWNER item uses its original loot slot");
        CHECK(out[1].first == 0x108 && out[1].second.size() == 1 && out[1].second[0] == 2,
              "quest item keeps its original loot slot");
    }

    out.clear();
    s.mover.setGuid(0x77);
    s.mover.reset(0, 0, 0, 0, 1200);
    s.mover.update(MoveFlag::Forward, 1, 0, 0, 0, 1200);
    s.update(1200);
    CHECK(!s.lootWindow.open && s.lootOpen() == 0,
          "movement closes the loot window and clears the loot GUID");
    CHECK(std::count_if(out.begin(), out.end(), [](const auto& p) { return p.first == 0x15F; }) == 1 &&
          std::find_if(out.begin(), out.end(), [](const auto& p) { return p.first == 0x15F; })->second.size() == 8,
          "movement sends CMSG_LOOT_RELEASE with the corpse GUID");

    Writer jumpPacket;
    jumpPacket.u64(corpse);
    jumpPacket.u8(1);
    jumpPacket.u32(0);
    jumpPacket.u8(0);
    s.handle(0x160, jumpPacket.b, 1300);
    s.mover.update(0, 1, 0, 0, 0, 1300);
    s.update(1300);
    out.clear();
    s.mover.jump(1310);
    s.update(1310);
    CHECK(!s.lootWindow.open && s.lootOpen() == 0,
          "jump closes the loot window");
    CHECK(std::count_if(out.begin(), out.end(), [](const auto& p) { return p.first == 0x15F; }) == 1,
          "jump sends CMSG_LOOT_RELEASE");

    std::printf("LOOT RESPONSE: %d checks, %d failed -> %s\n",
                g_ok + g_fail, g_fail, g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
