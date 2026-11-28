// Vendor packet layouts: sell count width, buyback slot range, inventory row variants, and whole-stack deletion.
#include <cstdio>
#include <vector>

#include "../game.hpp"

using namespace w3n;

static int g_fail = 0, g_ok = 0;
#define CHECK(c, ...) do { if (c) ++g_ok; else { ++g_fail; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static Bytes listInventory(uint64_t vendor, bool extendedCost) {
    Writer w;
    w.u64(vendor);
    w.u8(1);
    w.u32(1);             // visible vendor slot
    w.u32(1234);          // item entry
    w.u32(5678);          // display id
    w.u32(0xFFFFFFFFu);   // unlimited stock
    w.u32(90);            // price
    w.u32(0);              // max durability
    w.u32(1);              // buy count
    if (extendedCost) w.u32(0xAABBCCDD);
    return w.b;
}

int main() {
    GameSession s;
    std::vector<std::pair<uint16_t, Bytes>> out;
    s.tap = [&](uint32_t, int dir, uint16_t op, const Bytes& data) {
        if (dir == 1) out.push_back({op, data});
    };

    constexpr uint64_t vendorGuid = 0xF130000012340001ull;
    constexpr uint64_t itemGuid = 0x4000000000001234ull;
    s.vendor.open = true;
    s.vendor.npc = vendorGuid;

    InvItem sold;
    sold.bag = kBagSelf;
    sold.slot = kSlotBackpackFirst;
    sold.guid = itemGuid;
    sold.entry = 1234;
    sold.count = 300;
    CHECK(s.sellItem(sold, 1), "sell request is sent");
    CHECK(out.size() == 1 && out[0].first == 0x1A0 && out[0].second.size() == 20,
          "CMSG_SELL_ITEM body is 20 bytes");
    if (!out.empty()) {
        Reader r(out[0].second);
        CHECK(r.u64() == vendorGuid && r.u64() == itemGuid && r.u32() == 0 && !r.bad && !r.left(),
              "sell body is vendor GUID + item GUID + u32 zero");
    }

    out.clear();
    for (uint32_t slot = 74; slot <= 85; ++slot) {
        BuybackItem item;
        item.slot = slot;
        CHECK(s.buybackItem(item, slot), "buyback slot %u is accepted", slot);
    }
    CHECK(!s.buybackItem(BuybackItem{73}, 100) && !s.buybackItem(BuybackItem{86}, 101),
          "slots outside 74..85 are rejected");
    CHECK(out.size() == 12, "one request is sent for each buyback slot 74..85");
    if (out.size() == 12) {
        for (size_t i = 0; i < out.size(); ++i) {
            Reader r(out[i].second);
            CHECK(out[i].first == 0x290 && r.u64() == vendorGuid && r.u32() == 74 + i &&
                  !r.bad && !r.left(), "buyback request %zu carries wire slot %u", i, (unsigned)(74 + i));
        }
    }

    const uint64_t vendor28 = 0xF130000012340028ull;
    CHECK(s.handle(0x19F, listInventory(vendor28, false), 200),
          "28-byte SMSG_LIST_INVENTORY is handled");
    CHECK(s.vendor.open && s.vendor.npc == vendor28 && s.vendor.items.size() == 1 &&
          s.vendor.items[0].entry == 1234 && s.vendor.items[0].extendedCost == 0,
          "28-byte row parses with no extended cost");

    const uint64_t vendor32 = 0xF130000012340032ull;
    CHECK(s.handle(0x19F, listInventory(vendor32, true), 300),
          "32-byte SMSG_LIST_INVENTORY is handled");
    CHECK(s.vendor.open && s.vendor.npc == vendor32 && s.vendor.items.size() == 1 &&
          s.vendor.items[0].entry == 1234 && s.vendor.items[0].extendedCost == 0xAABBCCDD,
          "32-byte row parses extended cost at the correct offset");

    const uint64_t previousVendor = s.vendor.npc;
    Bytes truncated = listInventory(0xF130000012340099ull, true);
    truncated.pop_back();
    s.handle(0x19F, truncated, 400);
    CHECK(s.vendor.npc == previousVendor && s.vendor.items.size() == 1 &&
          s.vendor.items[0].extendedCost == 0xAABBCCDD,
          "truncated 32-byte row does not replace the current vendor state");

    out.clear();
    InvItem destroyed;
    destroyed.bag = 19;
    destroyed.slot = 3;
    destroyed.count = 300;
    s.destroyItem(destroyed, 500);
    CHECK(out.size() == 1 && out[0].first == 0x111 && out[0].second.size() == 6,
          "destroy packet keeps its six-byte WotLK body");
    if (!out.empty()) {
        Reader r(out[0].second);
        CHECK(r.u8() == 19 && r.u8() == 3 && r.u32() == 0 && !r.bad && !r.left(),
              "destroying a stack over 255 sends zero to remove the whole stack");
    }

    std::printf("VENDOR WIRE: %d checks, %d failed -> %s\n",
                g_ok + g_fail, g_fail, g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
