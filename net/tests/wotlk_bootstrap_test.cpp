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
    gossip.u32(5); gossip.u8(0); gossip.u8(1); gossip.u32(25);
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
    game.selectGossipQuest(0, 2150);
    {
        Reader query(sent);
        assert(sentOpcode == 0x186 && query.u64() == 0xF130000045000102ull && query.u32() == 123);
        assert(!query.bad && query.left() == 0);
    }
    Writer details;
    details.u64(0xF130000045000102ull);
    details.u64(0xF130000045000104ull);
    details.u32(123);
    details.cstr("Quest details");
    details.cstr("Description");
    details.cstr("Objectives");
    details.u8(0);
    details.u32(0x40);
    details.u32(2);
    details.u8(0);
    details.u32(0); details.u32(0);
    details.u32(77); details.u32(120); details.u32(15); details.f32(2.5f);
    details.u32(900); details.u32(901); details.u32(902); details.u32(3); details.u32(7); details.u32(0xAA);
    for (uint32_t i = 1; i <= 5; ++i) details.u32(i);
    for (int32_t i = -10; i >= -14; --i) details.u32(static_cast<uint32_t>(i));
    for (int32_t i = -20; i >= -24; --i) details.u32(static_cast<uint32_t>(i));
    details.u32(0);
    assert(game.handle(0x188, details.b, 2175));
    assert(game.questDialog.kind == QuestDialog::Kind::Details && game.questDialog.portraitGuid == 0xF130000045000104ull);
    assert(game.questDialog.questFlags == 0x40 && game.questDialog.suggestedPlayers == 2);
    assert(game.questDialog.money == 77 && game.questDialog.rewardXpDifficulty == 120);
    assert(game.questDialog.rewardTitleId == 902 && game.questDialog.rewardTalents == 3 &&
           game.questDialog.bonusArenaPoints == 7 && game.questDialog.rewardFactionFlags == 0xAA);
    assert(game.questDialog.rewardFactionId[4] == 5 && game.questDialog.rewardFactionValue[4] == -14 &&
           game.questDialog.rewardFactionOverride[0] == -20);

    assert(game.handle(0x17D, gossip.b, 2190));
    game.selectGossip(0, 2200);
    {
        Reader select(sent);
        assert(sentOpcode == 0x17C && select.u64() == 0xF130000045000102ull);
        assert(select.u32() == 77 && select.u32() == 5 && !select.bad && select.left() == 0);
    }
    game.gossip.options[0].icon = 1;
    game.selectGossip(0, 2250);
    {
        Reader listInventory(sent);
        assert(sentOpcode == 0x19E && listInventory.u64() == 0xF130000045000102ull);
        assert(!listInventory.bad && listInventory.left() == 0);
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

    game.loot(0xF130000045000105ull, 2400);
    {
        Reader request(sent);
        assert(sentOpcode == 0x15D && request.u64() == 0xF130000045000105ull && request.left() == 0);
    }
    Writer loot;
    loot.u64(0xF130000045000105ull);
    loot.u8(1);
    loot.u32(50);
    loot.u8(1);
    loot.u8(3); loot.u32(2589); loot.u32(2); loot.u32(781); loot.u32(0x1234);
    loot.u32(static_cast<uint32_t>(-2)); loot.u8(0);
    assert(game.handle(0x160, loot.b, 2450));
    assert(game.lootWindow.open && game.lootWindow.guid == 0xF130000045000105ull && game.lootWindow.money == 50);
    assert(game.lootWindow.items.size() == 1 && game.lootWindow.items[0].slot == 3 &&
           game.lootWindow.items[0].itemId == 2589 && game.lootWindow.items[0].count == 2);
    game.takeAllLoot(2475);
    assert(game.lootWindow.open && sentOpcode == 0x108);
    game.closeLoot(2500);
    {
        Reader release(sent);
        assert(sentOpcode == 0x15F && release.u64() == 0xF130000045000105ull && release.left() == 0);
    }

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

    const char* activityPath = "/tmp/w3d_activity_tables_test.txt";
    FILE* activityFile = std::fopen(activityPath, "wb");
    assert(activityFile);
    std::fputs("C\t1\t0\tGeneral\n"
               "A\t100\t1\t0\tFirst\tDescription\t10\t5\n"
               "A\t101\t1\t0\tSecond\tDescription\t5\t6\n"
               "K\t7001\t100\t4\tComplete four actions\n"
               "D\t258\tThe Nexus\t70\t72\t1\t576\n"
               "B\t1\tAlterac Valley\t51\t60\t30\n", activityFile);
    std::fclose(activityFile);

    GameSession activities;
    assert(activities.achievements.load(activityPath));
    assert(activities.lfgDungeons.load(activityPath));
    assert(activities.battlegrounds.load(activityPath));
    WorldClient offline;
    const uint64_t playerGuid = 0xF130000045000101ull;
    const float playerPos[3] = {0, 0, 0};
    offline.beginOffline(playerGuid, {}, 0, playerPos, 0);
    activities.attach(offline, 2500);

    Writer allAchievements;
    allAchievements.u32(100); allAchievements.u32(1234); allAchievements.u32(0xFFFFFFFFu);
    allAchievements.u32(7001); allAchievements.u64(4); allAchievements.packedGuid(playerGuid);
    allAchievements.u32(0); allAchievements.u32(1234); allAchievements.u32(5); allAchievements.u32(6);
    allAchievements.u32(0xFFFFFFFFu);
    assert(activities.handle(0x47D, allAchievements.b, 2600));
    assert(activities.completedAchievements.count(100) && activities.achievementCriteria[7001] == 4);
    Writer criteriaUpdate;
    criteriaUpdate.u32(7001); criteriaUpdate.u64(9); criteriaUpdate.packedGuid(playerGuid);
    criteriaUpdate.u32(0); criteriaUpdate.u32(1236); criteriaUpdate.u32(5); criteriaUpdate.u32(6);
    assert(activities.handle(0x46A, criteriaUpdate.b, 2650) && activities.achievementCriteria[7001] == 9);
    assert(activities.achievements.categoryName(1) == "General");
    assert(activities.achievements.criteria().size() == 1 && activities.achievements.criteria()[0].quantity == 4);

    Writer earnedAchievement;
    earnedAchievement.packedGuid(playerGuid); earnedAchievement.u32(101); earnedAchievement.u32(1235); earnedAchievement.u32(1);
    assert(activities.handle(0x468, earnedAchievement.b, 2700));
    assert(activities.completedAchievements.count(101) && activities.achievements.points(activities.completedAchievements) == 15);

    Bytes activitySent;
    uint16_t activityOpcode = 0;
    activities.tap = [&](uint32_t, int direction, uint16_t op, const Bytes& payload) {
        if (direction == 1) { activityOpcode = op; activitySent = payload; }
    };
    activities.lfgJoin(258, 8, 2800);
    assert(activityOpcode == 0x35C);
    {
        Reader join(activitySent);
        assert(join.u32() == 8 && join.u8() == 0 && join.u8() == 0 && join.u8() == 1);
        assert(join.u32() == 0x01000102 && join.u8() == 3);
        assert(join.u8() == 0 && join.u8() == 0 && join.u8() == 0 && join.cstr().empty());
        assert(!join.bad && !join.left());
    }

    Writer proposal;
    proposal.u32(0x01000102); proposal.u8(0); proposal.u32(77); proposal.u32(0); proposal.u8(0); proposal.u8(1);
    proposal.u32(8); proposal.u8(1); proposal.u8(0); proposal.u8(0); proposal.u8(0); proposal.u8(0);
    assert(activities.handle(0x361, proposal.b, 2900));
    assert(activities.lfg.proposal && activities.lfg.proposalId == 77 && activities.lfg.dungeonId == 258);
    activities.lfgProposalResult(true, 3000);
    assert(activityOpcode == 0x362);
    {
        Reader result(activitySent);
        assert(result.u32() == 77 && result.u8() == 1 && !result.bad && !result.left());
    }
    proposal.b[13] = 1;    // later updates for an existing group are silent
    assert(activities.handle(0x361, proposal.b, 3050));
    assert(!activities.lfg.proposal);
    activities.lfgLeave(3100);
    assert(activityOpcode == 0x35D && activitySent.empty());

    activities.joinBattleground(1, 3200);
    assert(activityOpcode == 0x2EE);
    {
        Reader join(activitySent);
        assert(join.u64() == 0 && join.u32() == 1 && join.u32() == 0 && join.u8() == 0);
        assert(!join.bad && !join.left());
    }

    Writer battlefieldReady;
    battlefieldReady.u32(0); battlefieldReady.u64(0x1020304050ull);
    battlefieldReady.u8(51); battlefieldReady.u8(60); battlefieldReady.u32(9); battlefieldReady.u8(0);
    battlefieldReady.u32(2); battlefieldReady.u32(30); battlefieldReady.u64(0); battlefieldReady.u32(120000);
    assert(activities.handle(0x2D4, battlefieldReady.b, 3300));
    assert(activities.battleground.ready && activities.battleground.mapId == 30);
    activities.battlefieldPort(true, 3400);
    assert(activityOpcode == 0x2D5);
    {
        Reader port(activitySent);
        assert(port.u64() == 0x1020304050ull && port.u8() == 1 && !port.bad && !port.left());
    }

    Writer battlefieldActive;
    battlefieldActive.u32(0); battlefieldActive.u64(0x1020304050ull);
    battlefieldActive.u8(51); battlefieldActive.u8(60); battlefieldActive.u32(9); battlefieldActive.u8(0);
    battlefieldActive.u32(3); battlefieldActive.u32(30); battlefieldActive.u64(0);
    battlefieldActive.u32(1000); battlefieldActive.u32(500); battlefieldActive.u8(1);
    assert(activities.handle(0x2D4, battlefieldActive.b, 3500));
    assert(!activities.battleground.ready && activities.battleground.mapId == 30);
    Writer battlefieldQueued;
    battlefieldQueued.u32(0); battlefieldQueued.u64(0x1020304050ull);
    battlefieldQueued.u8(51); battlefieldQueued.u8(60); battlefieldQueued.u32(0); battlefieldQueued.u8(0);
    battlefieldQueued.u32(1); battlefieldQueued.u32(0); battlefieldQueued.u32(0);
    assert(activities.handle(0x2D4, battlefieldQueued.b, 3550) && activities.battleground.queued);
    activities.battlefieldPort(false, 3600);
    assert(activityOpcode == 0x2D5 && !activities.battleground.queued);
    {
        Reader port(activitySent);
        assert(port.u64() == 0x1020304050ull && port.u8() == 0 && !port.bad && !port.left());
    }

    Writer lfgStatus;
    lfgStatus.u8(0); lfgStatus.u8(1); lfgStatus.u8(1); lfgStatus.u8(0); lfgStatus.u8(0); lfgStatus.u8(1);
    lfgStatus.u32(0x01000102); lfgStatus.cstr("");
    assert(activities.handle(0x360, lfgStatus.b, 3650) && activities.lfg.queued && activities.lfg.dungeonId == 258);
    Writer lfgLeft;
    lfgLeft.u8(0); lfgLeft.u8(0);
    assert(activities.handle(0x360, lfgLeft.b, 3700) && !activities.lfg.queued);
    std::remove(activityPath);
}
