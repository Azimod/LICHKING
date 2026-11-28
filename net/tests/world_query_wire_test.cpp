// WotLK 3.3.5a name and creature query response layouts, including truncated payloads.
#include <cstdio>

#include "../game.hpp"

using namespace w3n;

static int g_fail = 0, g_ok = 0;
#define CHECK(c, ...) do { if (c) ++g_ok; else { ++g_fail; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void createCreature(GameSession& game, uint64_t guid, uint32_t entry) {
    Writer w;
    w.u32(1); w.u8(2); w.packedGuid(guid); w.u8(3);
    w.u16(0x70); w.u32(0); w.u16(0); w.u32(0);
    w.f32(0); w.f32(0); w.f32(0); w.f32(0); w.f32(0);
    for (int i = 0; i < 9; ++i) w.f32(7);
    w.u32(1);
    w.u8(1); w.u32(0xF);
    w.u32((uint32_t)guid); w.u32((uint32_t)(guid >> 32)); w.u32(0x9); w.u32(entry);
    game.handle(0x0A9, w.b, 1);
}

static Bytes creatureResponse(uint32_t entry, const char* iconName, uint32_t creatureType, uint32_t rank) {
    Writer w;
    w.u32(entry);
    w.cstr("Test Creature");
    w.cstr(""); w.cstr(""); w.cstr("");
    w.cstr("Test Subname");
    w.cstr(iconName);
    w.u32(0x1234);          // type flags
    w.u32(creatureType);
    w.u32(1);               // family
    w.u32(rank);
    for (int i = 0; i < 6; ++i) w.u32(0);  // kill credits and display ids
    return w.b;
}

static Bytes shortCreatureResponse(uint32_t entry) {
    Writer w;
    w.u32(entry);
    w.cstr("Test Creature");
    w.cstr(""); w.cstr(""); w.cstr("");
    w.cstr("Test Subname");
    w.cstr("rare_icon");
    return w.b;
}

int main() {
    GameSession s;
    constexpr uint64_t foundGuid = 0xF130000045000101ull;
    constexpr uint64_t missingGuid = 0xF130000045000102ull;
    constexpr uint64_t truncatedGuid = 0xF130000045000103ull;

    Writer found;
    found.packedGuid(foundGuid);
    found.u8(0);            // found
    found.cstr("WotlkPlayer");
    found.cstr("Realm");
    found.u8(1); found.u8(0); found.u8(8);   // race, gender, class
    CHECK(s.handle(0x051, found.b, 10), "found-name response is handled");
    CHECK(s.objects.nameOf(foundGuid) == "WotlkPlayer" && s.objects.stats.nameAnswers == 1,
          "packed GUID and name are associated with the correct player");

    Writer missing;
    missing.packedGuid(missingGuid);
    missing.u8(1);           // not found
    CHECK(s.handle(0x051, missing.b, 20), "not-found response is handled");
    CHECK(s.objects.nameOf(missingGuid).empty() && s.objects.stats.nameAnswers == 1,
          "not-found response does not cache a name");

    Writer shortPackedGuid;
    shortPackedGuid.u8(0x80);   // says one GUID byte follows, but it is absent
    s.handle(0x051, shortPackedGuid.b, 30);
    CHECK(s.objects.nameOf(truncatedGuid).empty(), "truncated packed GUID is ignored");

    Writer shortName;
    shortName.packedGuid(truncatedGuid);
    shortName.u8(0);
    shortName.cstr("Partial");
    shortName.cstr("");
    shortName.u8(1);            // missing gender and class
    s.handle(0x051, shortName.b, 40);
    CHECK(s.objects.nameOf(truncatedGuid).empty() && s.objects.stats.nameAnswers == 1,
          "truncated found-name response does not cache partial data");

    constexpr uint32_t creatureEntry = 123456;
    constexpr uint64_t creatureGuid = 0xF130000045000201ull;
    createCreature(s, creatureGuid, creatureEntry);
    s.handle(0x061, creatureResponse(creatureEntry, "wolf_icon", 1, 2), 50);
    const WorldObject* creature = s.objects.find(creatureGuid);
    CHECK(creature && creature->name == "Test Creature" && creature->subname == "Test Subname",
          "creature name and subname are retained with a non-empty iconName");
    CHECK(creature && creature->creatureType == 1 && creature->rank == 2,
          "iconName is consumed before type and elite rank fields");

    constexpr uint32_t shortCreatureEntry = 123457;
    constexpr uint64_t shortCreatureGuid = 0xF130000045000202ull;
    createCreature(s, shortCreatureGuid, shortCreatureEntry);
    s.handle(0x061, shortCreatureResponse(shortCreatureEntry), 60);
    creature = s.objects.find(shortCreatureGuid);
    CHECK(creature && creature->name.empty() && creature->rank == 0,
          "response without the required creature fields does not update cached state");

    std::printf("WORLD QUERY WIRE: %d checks, %d failed -> %s\n",
                g_ok + g_fail, g_fail, g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
