#include "../game.hpp"

#include <cassert>

using namespace w3n;

int main() {
    static_assert(UF::OBJECT_ENTRY == 3 && UF::UNIT_BYTES_0 == 23 && UF::UNIT_HEALTH == 24);
    static_assert(UF::UNIT_MAXHEALTH == 32 && UF::UNIT_LEVEL == 54 && UF::UNIT_FACTIONTEMPLATE == 55);
    static_assert(UF::UNIT_DISPLAYID == 67 && UF::UNIT_NATIVEDISPLAYID == 68 && UF::PLAYER_VISIBLE_ITEM_1_0 == 283);
    static_assert(UF::UNIT_DYNAMIC_FLAGS == 79 && UF::UNIT_DYNFLAG_DEAD == 0x20);
    GameSession game;
    Talent talent;
    talent.id = 9001;
    talent.tree = 1;
    talent.rankSpell[0] = 1001;
    talent.rankSpell[1] = 1002;
    talent.rankSpell[2] = 1003;
    game.talents.add({1, 1, 0, "Test tree"});
    game.talents.add(talent);

    Writer initial;
    initial.u8(0);
    initial.u16(2);
    initial.u32(0x12345678);
    initial.u16(1);
    initial.u32(0x87654321);
    initial.u16(2);
    initial.u16(1);
    initial.u32(0x12345678);
    initial.u16(0);
    initial.u16(5);
    initial.u32(3000);
    initial.u32(0);
    assert(game.handle(0x12A, initial.b, 1000));
    assert(game.spells.size() == 2);
    assert(game.spells[0] == 0x12345678 && game.spells[1] == 0x87654321);
    assert(game.barSpells() == game.spells);
    assert(game.cooldownLeftMs(0x12345678, 1000) == 3000);
    Writer staleBar;
    staleBar.u32(34049);
    for (int i = 1; i < 120; ++i) staleBar.u32(0);
    assert(game.handle(0x129, staleBar.b, 1000));
    assert(game.barSpells() == game.spells);

    Writer truncatedCooldowns;
    truncatedCooldowns.u8(0);
    truncatedCooldowns.u16(1);
    truncatedCooldowns.u32(99);
    truncatedCooldowns.u16(0);
    truncatedCooldowns.u16(1);
    truncatedCooldowns.u32(1000);
    assert(game.handle(0x12A, truncatedCooldowns.b, 1050));
    assert(game.spells.size() == 2 && game.spells[0] == 0x12345678);

    Writer truncatedSpells;
    truncatedSpells.u8(0);
    truncatedSpells.u16(1);
    truncatedSpells.u32(42);
    assert(game.handle(0x12A, truncatedSpells.b, 1100));
    assert(game.spells.size() == 2 && game.spells[0] == 0x12345678);

    Writer talents;
    talents.u8(0);
    talents.u32(7);
    talents.u8(2);
    talents.u8(1);
    talents.u8(1);
    talents.u32(9001);
    talents.u8(1);
    talents.u8(6);
    for (uint16_t glyph = 11; glyph < 17; ++glyph) talents.u16(glyph);
    talents.u8(1);
    talents.u32(9001);
    talents.u8(3);
    talents.u8(6);
    for (uint16_t glyph = 21; glyph < 27; ++glyph) talents.u16(glyph);
    assert(game.handle(0x4C0, talents.b, 1200));
    assert(game.talentPoints() == 7);
    assert(game.talentRank(talent) == 3);
    for (uint8_t slot = 0; slot < 6; ++slot) assert(game.glyphId(slot) == 21u + slot);

    Writer malformedTalents;
    malformedTalents.u8(0);
    malformedTalents.u32(0);
    malformedTalents.u8(1);
    malformedTalents.u8(0);
    malformedTalents.u8(1);
    malformedTalents.u32(9001);
    malformedTalents.u8(6);
    assert(game.handle(0x4C0, malformedTalents.b, 1300));
    assert(game.talentRank(talent) == 3 && game.glyphId(0) == 21);

    Writer petTalents;
    petTalents.u8(1);
    petTalents.u32(0);
    petTalents.u8(1);
    petTalents.u8(0);
    petTalents.u8(0);
    petTalents.u8(0);
    assert(game.handle(0x4C0, petTalents.b, 1400));
    assert(game.talentRank(talent) == 3 && game.glyphId(0) == 21);

    Bytes sent;
    uint16_t sentOpcode = 0;
    game.tap = [&](uint32_t, int direction, uint16_t op, const Bytes& payload) {
        if (direction == 1) { sentOpcode = op; sent = payload; }
    };
    game.setTarget(0xF130000045000101ull, 2000);
    assert(game.castSpell(0x87654321, 2000));
    assert(sentOpcode == 0x12E);
    {
        Reader cast(sent);
        assert(cast.u8() == 0);
        assert(cast.u32() == 0x87654321);
        assert(cast.u8() == 0);
        assert(cast.u32() == 0x2);
        assert(cast.packedGuid() == 0xF130000045000101ull);
        assert(!cast.bad && cast.left() == 0);
    }
    game.cast = CastState();
    const float destination[3] = {1.0f, 2.0f, 3.0f};
    assert(game.castSpellAt(0x87654321, destination, 2100));
    {
        Reader cast(sent);
        assert(cast.u8() == 1);
        assert(cast.u32() == 0x87654321);
        assert(cast.u8() == 0);
        assert(cast.u32() == 0x40);
        assert(cast.packedGuid() == 0);
        assert(cast.f32() == 1.0f && cast.f32() == 2.0f && cast.f32() == 3.0f);
        assert(!cast.bad && cast.left() == 0);
    }

    Writer gossip;
    gossip.u64(0xF130000045000102ull);
    gossip.u32(77); gossip.u32(88); gossip.u32(1);
    gossip.u32(5); gossip.u8(1); gossip.u8(1); gossip.u32(25);
    gossip.cstr("Browse wares"); gossip.cstr("Spend 25 copper?");
    gossip.u32(1);
    gossip.u32(123); gossip.u32(5); gossip.u32(static_cast<uint32_t>(-2)); gossip.u32(0x40); gossip.u8(1);
    gossip.cstr("A signed-level quest");
    assert(game.handle(0x17D, gossip.b, 2100));
    assert(game.gossip.open && game.gossip.menuId == 77 && game.gossip.textId == 88);
    assert(game.gossip.options.size() == 1 && game.gossip.options[0].coded && game.gossip.options[0].boxMoney == 25);
    assert(game.gossip.options[0].text == "Browse wares" && game.gossip.options[0].boxMessage == "Spend 25 copper?");
    assert(game.gossip.quests.size() == 1 && game.gossip.quests[0].level == -2 &&
           game.gossip.quests[0].flags == 0x40 && game.gossip.quests[0].repeatable);
    game.selectGossip(0, 2200);
    {
        Reader select(sent);
        assert(sentOpcode == 0x17C && select.u64() == 0xF130000045000102ull);
        assert(select.u32() == 77 && select.u32() == 5 && !select.bad && select.left() == 0);
    }

    Writer vendor;
    vendor.u64(0xF130000045000103ull);
    vendor.u8(1);
    vendor.u32(1); vendor.u32(159); vendor.u32(1234); vendor.u32(0xFFFFFFFFu);
    vendor.u32(25); vendor.u32(60); vendor.u32(5); vendor.u32(0xAABBCCDD);
    assert(game.handle(0x19F, vendor.b, 2300));
    assert(game.vendor.open && game.vendor.items.size() == 1);
    assert(game.vendor.items[0].unlimited() && game.vendor.items[0].buyCount == 5 &&
           game.vendor.items[0].extendedCost == 0xAABBCCDD);

    WorldObject deadUnit;
    deadUnit.type = ObjType::Unit;
    deadUnit.fields.resize(UF::UNIT_DYNAMIC_FLAGS + 1);
    deadUnit.fields[UF::UNIT_HEALTH] = 100;
    deadUnit.fields[UF::UNIT_DYNAMIC_FLAGS] = UF::UNIT_DYNFLAG_DEAD;
    assert(deadUnit.dead());
    deadUnit.fields[UF::UNIT_DYNAMIC_FLAGS] = 0;
    deadUnit.fields[UF::UNIT_HEALTH] = 0;
    assert(deadUnit.dead());

    Writer sync;
    sync.u32(0xAABBCCDD);
    sync.u32(0x01020304);
    assert(game.handle(0x390, sync.b, 4321));
    Reader response(sent);
    assert(sentOpcode == 0x391 && response.u32() == 0xAABBCCDD && response.u32() == 4321 && !response.bad &&
           response.left() == 0);

    Writer truncatedAccountTimes;
    truncatedAccountTimes.u32(0);
    truncatedAccountTimes.u8(0);
    truncatedAccountTimes.u32(0xFF);
    assert(game.handle(0x209, truncatedAccountTimes.b, 1500));

    Writer truncatedFactions;
    truncatedFactions.u32(2);
    truncatedFactions.u8(0);
    truncatedFactions.u32(0);
    assert(game.handle(0x122, truncatedFactions.b, 1600));
    assert(!game.rep.initialized);
}
