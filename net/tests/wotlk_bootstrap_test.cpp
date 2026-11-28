#include "../game.hpp"

#include <cassert>

using namespace w3n;

static void setPlayerLevel(GameSession& game, uint64_t guid, uint32_t level) {
    WorldObject* player = game.objects.find(guid);
    assert(player && UF::UNIT_LEVEL < player->fields.size());
    player->fields[UF::UNIT_LEVEL] = level;
}

int main() {
    static_assert(UF::OBJECT_ENTRY == 3 && UF::UNIT_BYTES_0 == 23 && UF::UNIT_HEALTH == 24);
    static_assert(UF::UNIT_MAXHEALTH == 32 && UF::UNIT_LEVEL == 54 && UF::UNIT_FACTIONTEMPLATE == 55);
    static_assert(UF::UNIT_DISPLAYID == 67 && UF::UNIT_NATIVEDISPLAYID == 68 && UF::PLAYER_VISIBLE_ITEM_1_0 == 283);
    static_assert(UF::UNIT_DYNAMIC_FLAGS == 79 && UF::UNIT_DYNFLAG_DEAD == 0x20);
    GameSession game;
    LfgDungeonTable lfgFallback;
    lfgFallback.loadWotlkFallback();
    assert(lfgFallback.all().size() == 4 && lfgFallback.all()[0].id == 26);
    BattlegroundTable bgFallback;
    bgFallback.loadWotlkFallback();
    assert(bgFallback.all().size() == 6);
    assert(bgFallback.all()[0].id == 1 && bgFallback.all()[0].minLevel == 51 && bgFallback.all()[0].maxLevel == 60);
    assert(bgFallback.all()[1].id == 2 && bgFallback.all()[1].minLevel == 10 && bgFallback.all()[1].maxLevel == 19);
    assert(bgFallback.all()[2].id == 3 && bgFallback.all()[2].minLevel == 20 && bgFallback.all()[2].maxLevel == 29);
    assert(bgFallback.all()[3].id == 7 && bgFallback.all()[3].minLevel == 61 && bgFallback.all()[3].maxLevel == 69);
    assert(bgFallback.all()[4].id == 9 && bgFallback.all()[4].minLevel == 71 && bgFallback.all()[4].maxLevel == 79);
    assert(bgFallback.all()[5].id == 30 && bgFallback.all()[5].minLevel == 80 && bgFallback.all()[5].maxLevel == 80);
    {
        const uint64_t player = 0xF130000045000301ull;
        const uint64_t banker = 0xF130000045000302ull;
        const float pos[3] = {0, 0, 0};
        WorldClient world;
        world.beginOffline(player, {}, 0, pos, 0);
        GameSession vault;
        vault.attach(world, 100);
        Writer playerUpdate;
        playerUpdate.u32(1); playerUpdate.u8(3); playerUpdate.packedGuid(player); playerUpdate.u8(4);
        playerUpdate.u16(0x0001 | 0x0040);
        playerUpdate.f32(0); playerUpdate.f32(0); playerUpdate.f32(0); playerUpdate.f32(0);
        uint32_t masks[(UF::PLAYER_FIELD_COINAGE / 32) + 1] = {};
        const int top = (UF::PLAYER_FIELD_COINAGE / 32) + 1;
        masks[UF::PLAYER_GUILDID / 32] |= 1u << (UF::PLAYER_GUILDID % 32);
        masks[UF::PLAYER_FIELD_COINAGE / 32] |= 1u << (UF::PLAYER_FIELD_COINAGE % 32);
        playerUpdate.u8((uint8_t)top);
        for (int i = 0; i < top; ++i) playerUpdate.u32(masks[i]);
        for (int block = 0; block < top; ++block) for (int bit = 0; bit < 32; ++bit) {
            const int field = block * 32 + bit;
            if (field == UF::PLAYER_GUILDID) playerUpdate.u32(77);
            else if (field == UF::PLAYER_FIELD_COINAGE) playerUpdate.u32(5000);
        }
        assert(vault.objects.parseUpdate(playerUpdate.b.data(), playerUpdate.b.size(), 100));
        WorldObject* self = vault.objects.find(player);
        assert(self);
        vault.bank.open = true;
        vault.bank.npc = banker;
        vault.guild.id = 77;
        vault.guild.name = "Keep this roster";
        vault.guild.members.push_back({1, 1, "Member", "", 0, 0, 80, 1, 0});
        uint16_t sentOp = 0;
        Bytes sent;
        std::vector<std::pair<uint16_t, Bytes>> packets;
        vault.tap = [&](uint32_t, int direction, uint16_t op, const Bytes& payload) {
            if (direction == 1) { sentOp = op; sent = payload; packets.push_back({op, payload}); }
        };

        vault.openGuildBank(banker, 200);
        assert(packets.size() == 2 && packets[0].first == 0x3E6 && packets[1].first == 0x3E7);
        assert(!vault.guildBank.open && vault.guildBank.pending);
        {
            Reader r(packets[0].second);
            assert(r.u64() == banker && r.u8() == 1 && !r.bad && !r.left());
        }
        {
            Reader r(packets[1].second);
            assert(r.u64() == banker && r.u8() == 0 && r.u8() == 1 && !r.bad && !r.left());
        }

        Writer full;
        full.u64(9000); full.u8(0); full.u32(0xFFFFFFFFu); full.u8(1);
        full.u8(2); full.cstr("Main"); full.cstr("INV_Misc_Bag_08"); full.cstr("Other"); full.cstr("INV_Misc_Bag_09");
        full.u8((uint8_t)kGuildBankSlotCount);
        for (uint8_t slot = 0; slot < kGuildBankSlotCount; ++slot) {
            full.u8(slot);
            if (slot != 3) { full.u32(0); continue; }
            full.u32(1234); full.u32(5); full.u32(88); full.u32(0xAABBCCDD);
            full.u32(4); full.u32(9); full.u8(2); full.u8(2);
            full.u8(0); full.u32(101); full.u8(1); full.u32(202);
        }
        assert(vault.handle(0x3E8, full.b, 250));
        assert(vault.guildBank.open && !vault.guildBank.pending && vault.guildBank.tabsKnown);
        assert(vault.guildBank.money == 9000 && vault.guildBank.withdrawLimit == -1);
        assert(vault.guildBank.tabs.size() == 2 && vault.guildBank.tabs[1].name == "Other");
        const GuildBankItem& fullItem = vault.guildBank.slots[3];
        assert(fullItem.entry == 1234 && fullItem.count == 4 && fullItem.flags == 5 && fullItem.enchant == 9);
        assert(fullItem.randomProperty == 88 && fullItem.randomSeed == 0xAABBCCDD && fullItem.charges == 2);
        assert(fullItem.socketEnchants.size() == 2 && fullItem.socketEnchants[0] == 101 && fullItem.socketEnchants[1] == 202);

        vault.queryGuildBankTab(1, 300);
        assert(sentOp == 0x3E7 && vault.guildBank.pending);
        {
            Reader r(sent);
            assert(r.u64() == banker && r.u8() == 1 && r.u8() == 1 && !r.bad && !r.left());
        }

        Writer partial;
        partial.u64(3000); partial.u8(1); partial.u32(500); partial.u8(0); partial.u8(2);
        partial.u8(0); partial.u32(0);
        partial.u8(4); partial.u32(5678); partial.u32(0); partial.u32(0);
        partial.u32(2); partial.u32(0); partial.u8(0); partial.u8(0);
        assert(vault.handle(0x3E8, partial.b, 350));
        assert(vault.guildBank.tabs.size() == 2 && vault.guildBank.tabs[0].name == "Main");
        assert(vault.guildBank.tab == 1 && vault.guildBank.money == 3000 && vault.guildBank.withdrawLimit == 500);
        assert(vault.guildBank.slots[3].entry == 0 && vault.guildBank.slots[4].entry == 5678);

        const uint64_t unchangedMoney = vault.guildBank.money;
        Writer truncated;
        truncated.u64(1); truncated.u8(1); truncated.u32(1); truncated.u8(1);
        truncated.u8(1); truncated.cstr("Truncated"); truncated.cstr("Icon");
        assert(vault.handle(0x3E8, truncated.b, 400));
        assert(vault.guildBank.money == unchangedMoney && vault.guildBank.tabs[0].name == "Main");

        Writer excessiveTabs;
        excessiveTabs.u64(1); excessiveTabs.u8(0); excessiveTabs.u32(0); excessiveTabs.u8(1); excessiveTabs.u8(9);
        assert(vault.handle(0x3E8, excessiveTabs.b, 410));
        Writer excessiveSlots;
        excessiveSlots.u64(1); excessiveSlots.u8(1); excessiveSlots.u32(0); excessiveSlots.u8(0); excessiveSlots.u8(99);
        assert(vault.handle(0x3E8, excessiveSlots.b, 420));
        assert(vault.guildBank.money == unchangedMoney && vault.guildBank.tabs.size() == 2);

        InvItem item;
        item.guid = 0x400000001ull; item.entry = 2222; item.bag = 0xFF; item.slot = 25;
        vault.depositGuildBankItem(item, 5, 500);
        assert(sentOp == 0x3E9);
        {
            Reader r(sent);
            assert(r.u64() == banker && r.u8() == 0 && r.u8() == 1 && r.u8() == 5 && r.u32() == 0);
            assert(r.u8() == 0 && r.u8() == 0xFF && r.u8() == 25 && r.u8() == 0 && r.u32() == 0);
            assert(!r.bad && !r.left());
        }
        assert(vault.guildBank.slots[5].entry == 0);
        vault.withdrawGuildBankItem(4, 510);
        assert(sentOp == 0x3E9);
        {
            Reader r(sent);
            assert(r.u64() == banker && r.u8() == 0 && r.u8() == 1 && r.u8() == 4 && r.u32() == 0);
            assert(r.u8() == 1 && r.u32() == 0 && r.u8() == 1 && r.u32() == 0 && !r.bad && !r.left());
        }
        assert(vault.guildBank.slots[4].entry == 5678);

        assert(!vault.depositGuildBankMoney(5001, 520));
        assert(vault.depositGuildBankMoney(1000, 530) && sentOp == 0x3EC);
        {
            Reader r(sent);
            assert(r.u64() == banker && r.u32() == 1000 && !r.bad && !r.left());
        }
        assert(!vault.withdrawGuildBankMoney(501, 540));
        assert(!vault.withdrawGuildBankMoney(3001, 550));
        assert(vault.withdrawGuildBankMoney(500, 560) && sentOp == 0x3ED);
        {
            Reader r(sent);
            assert(r.u64() == banker && r.u32() == 500 && !r.bad && !r.left());
        }
        assert(vault.bank.open && vault.bank.npc == banker && vault.guild.name == "Keep this roster");
        assert(vault.guild.members.size() == 1 && vault.guild.members[0].name == "Member");

        Writer empty;
        empty.u64(3000); empty.u8(1); empty.u32(500); empty.u8(0); empty.u8(0);
        assert(vault.handle(0x3E8, empty.b, 570));
        assert(vault.guildBank.open && vault.guildBank.tabs.size() == 2);
        for (const GuildBankItem& slot : vault.guildBank.slots) assert(slot.entry == 0);

        Writer eightTabs;
        eightTabs.u64(0); eightTabs.u8(7); eightTabs.u32(0xFFFFFFFFu); eightTabs.u8(1); eightTabs.u8(8);
        for (int i = 0; i < 8; ++i) { eightTabs.cstr("Tab"); eightTabs.cstr("Icon"); }
        eightTabs.u8(0);
        assert(vault.handle(0x3E8, eightTabs.b, 580));
        assert(vault.guildBank.tabs.size() == 8 && vault.guildBank.tab == 7);
    }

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
        assert(sentOpcode == 0x186 && query.u64() == 0xF130000045000102ull && query.u32() == 123 && query.u8() == 0);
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
    game.acceptQuest(2180);
    {
        Reader accept(sent);
        assert(sentOpcode == 0x189 && accept.u64() == 0xF130000045000102ull && accept.u32() == 123);
        assert(accept.u32() == 0 && !accept.bad && !accept.left());
    }

    Writer status;
    status.u64(0xF130000045000102ull);
    status.u8(5);
    assert(game.handle(0x183, status.b, 2185) && game.questGiverStatus(0xF130000045000102ull) == 5);

    Writer questList;
    questList.u64(0xF130000045000102ull);
    questList.cstr("Greeting");
    questList.u32(0); questList.u32(0); questList.u8(1);
    questList.u32(234); questList.u32(5); questList.u32(static_cast<uint32_t>(-1));
    questList.u32(0x80); questList.u8(1); questList.cstr("Available quest");
    assert(game.handle(0x185, questList.b, 2190));
    assert(game.questDialog.kind == QuestDialog::Kind::List && game.questDialog.list.size() == 1);
    assert(game.questDialog.list[0].level == -1 && game.questDialog.list[0].flags == 0x80 &&
           game.questDialog.list[0].autoComplete);

    Writer requestItems;
    requestItems.u64(0xF130000045000102ull);
    requestItems.u32(123); requestItems.cstr("Turn in"); requestItems.cstr("Bring the items.");
    requestItems.u32(10); requestItems.u32(11); requestItems.u32(0);
    requestItems.u32(0x40); requestItems.u32(2); requestItems.u32(55);
    requestItems.u32(1); requestItems.u32(100); requestItems.u32(2); requestItems.u32(200);
    requestItems.u32(1); requestItems.u32(1); requestItems.u32(1); requestItems.u32(1);
    assert(game.handle(0x18B, requestItems.b, 2195));
    assert(game.questDialog.kind == QuestDialog::Kind::RequestItems && game.questDialog.questFlags == 0x40 &&
           game.questDialog.suggestedPlayers == 2 && game.questDialog.requiredMoney == 55 &&
           game.questDialog.required.size() == 1 && game.questDialog.completable);

    Writer offerReward;
    offerReward.u64(0xF130000045000102ull);
    offerReward.u32(123); offerReward.cstr("Reward"); offerReward.cstr("Choose wisely.");
    offerReward.u8(0); offerReward.u32(0x40); offerReward.u32(3);
    offerReward.u32(1); offerReward.u32(5); offerReward.u32(6);
    offerReward.u32(1); offerReward.u32(300); offerReward.u32(1); offerReward.u32(301);
    offerReward.u32(0);
    offerReward.u32(77); offerReward.u32(88); offerReward.u32(89); offerReward.f32(1.5f); offerReward.u32(0);
    offerReward.u32(9); offerReward.u32(10); offerReward.u32(11); offerReward.u32(12);
    offerReward.u32(13); offerReward.u32(14);
    for (uint32_t i = 21; i <= 25; ++i) offerReward.u32(i);
    for (int32_t i = -1; i >= -5; --i) offerReward.u32(static_cast<uint32_t>(i));
    for (int32_t i = -11; i >= -15; --i) offerReward.u32(static_cast<uint32_t>(i));
    assert(game.handle(0x18D, offerReward.b, 2200));
    assert(game.questDialog.kind == QuestDialog::Kind::OfferReward && game.questDialog.questFlags == 0x40 &&
           game.questDialog.suggestedPlayers == 3 && game.questDialog.rewardXpDifficulty == 88 &&
           game.questDialog.rewardHonor == 89 && game.questDialog.rewardKillHonor == 1.5f &&
           game.questDialog.rewardDisplaySpell == 9 && game.questDialog.rewardSpell == 10 &&
           game.questDialog.rewardTitleId == 11 && game.questDialog.rewardFactionFlags == 14 &&
           game.questDialog.rewardFactionId[4] == 25 &&
           game.questDialog.rewardFactionValue[0] == -1 && game.questDialog.rewardFactionOverride[4] == -15);

    Writer questQuery;
    questQuery.u32(501); questQuery.u32(1); questQuery.u32(20); questQuery.u32(10); questQuery.u32(42);
    questQuery.u32(7); questQuery.u32(3);
    for (uint32_t i = 0; i < 4; ++i) questQuery.u32(i + 1);
    questQuery.u32(502); questQuery.u32(4); questQuery.u32(5); questQuery.u32(6);
    questQuery.u32(7); questQuery.u32(8); questQuery.u32(9); questQuery.f32(1.25f);
    questQuery.u32(10); questQuery.u32(0x40); questQuery.u32(11); questQuery.u32(12);
    questQuery.u32(13); questQuery.u32(14); questQuery.u32(15);
    for (uint32_t i = 0; i < 4; ++i) { questQuery.u32(600 + i); questQuery.u32(i + 1); }
    for (uint32_t i = 0; i < 6; ++i) { questQuery.u32(700 + i); questQuery.u32(i + 2); }
    for (uint32_t i = 0; i < 15; ++i) questQuery.u32(i + 1);
    questQuery.u32(1); questQuery.f32(2.0f); questQuery.f32(3.0f); questQuery.u32(4);
    questQuery.cstr("Log title"); questQuery.cstr("Log objectives"); questQuery.cstr("Description");
    questQuery.cstr("Area description"); questQuery.cstr("Completion log");
    for (uint32_t i = 0; i < 4; ++i) {
        questQuery.u32(800 + i); questQuery.u32(i + 1);
        questQuery.u32(900 + i); questQuery.u32(i + 2);
    }
    for (uint32_t i = 0; i < 6; ++i) { questQuery.u32(1000 + i); questQuery.u32(i + 3); }
    for (uint32_t i = 0; i < 4; ++i) questQuery.cstr("Objective");
    assert(game.handle(0x05D, questQuery.b, 2205));
    const QuestInfo* qi = game.questInfoIfKnown(501);
    assert(qi && qi->type == 7 && qi->zoneOrSort == 42 && qi->rewardXpDifficulty == 4 &&
           qi->money == 5 && qi->sourceItem == 10 && qi->flags == 0x40);
    assert(qi->title == "Log title" && qi->areaDescription == "Area description" &&
           qi->endText == "Completion log" && qi->obj[0].creatureOrGo == 800 &&
           qi->obj[0].item == 900 && qi->requiredItem[5].item == 1005 && qi->requiredItem[5].count == 8);

    GameSession logGame;
    const uint64_t logPlayerGuid = 0x0000000000000077ull;
    Writer player;
    player.u32(1); player.u8(2); player.packedGuid(logPlayerGuid); player.u8(4);
    player.u16(0x71); player.u32(0); player.u16(0); player.u32(0);
    for (int i = 0; i < 5; ++i) player.f32(0);
    for (int i = 0; i < 9; ++i) player.f32(7);
    player.u32(1); player.u8(1); player.u32(0xF);
    player.u32(static_cast<uint32_t>(logPlayerGuid)); player.u32(0); player.u32(0x19); player.u32(0);
    assert(logGame.handle(0x0A9, player.b, 1));
    assert(logGame.selfGuid() == logPlayerGuid);
    WorldObject* playerObject = logGame.objects.find(logPlayerGuid);
    assert(playerObject);
    const uint16_t lastQuest = UF::PLAYER_QUEST_LOG_1_1 + 24 * 5;
    playerObject->fields.resize(lastQuest + 5);
    playerObject->fields[UF::PLAYER_QUEST_LOG_1_1] = 601;
    playerObject->fields[UF::PLAYER_QUEST_LOG_1_1 + 1] = 3;
    playerObject->fields[UF::PLAYER_QUEST_LOG_1_1 + 2] = 0x23451234;
    playerObject->fields[UF::PLAYER_QUEST_LOG_1_1 + 3] = 0x45673456;
    playerObject->fields[UF::PLAYER_QUEST_LOG_1_1 + 4] = 123456;
    playerObject->fields[lastQuest] = 625;
    playerObject->fields[lastQuest + 2] = 0x00010002;
    const auto parsedLog = logGame.questLog();
    assert(parsedLog.size() == 2 && parsedLog[0].slot == 0 && parsedLog[0].complete && parsedLog[0].failed &&
           parsedLog[0].kills[0] == 0x1234 && parsedLog[0].kills[1] == 0x2345 &&
           parsedLog[0].kills[2] == 0x3456 && parsedLog[0].kills[3] == 0x4567 &&
           parsedLog[0].timer == 123456 && parsedLog[1].slot == 24 && parsedLog[1].id == 625);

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
    vendor.u32(7); vendor.u32(159); vendor.u32(1234); vendor.u32(0xFFFFFFFFu);
    vendor.u32(0); vendor.u32(60); vendor.u32(5); vendor.u32(0xAABBCCDD);
    assert(game.handle(0x19F, vendor.b, 2300));
    assert(game.vendor.open && game.vendor.items.size() == 1);
    assert(game.vendor.items[0].unlimited() && game.vendor.items[0].buyCount == 5 &&
           game.vendor.items[0].extendedCost == 0xAABBCCDD && game.vendor.items[0].slot == 7);
    std::vector<std::pair<uint16_t, Bytes>> vendorBuys;
    game.tap = [&](uint32_t, int direction, uint16_t op, const Bytes& payload) {
        if (direction == 1) {
            sentOpcode = op;
            sent = payload;
            if (op == 0x1A2) vendorBuys.push_back({op, payload});
        }
    };
    for (uint32_t count : {1u, 5u}) assert(game.buyItem(0, count, 2301 + count));
    assert(vendorBuys.size() == 2);
    const uint32_t expectedCounts[] = {1, 5};
    for (size_t i = 0; i < vendorBuys.size(); ++i) {
        assert(vendorBuys[i].first == 0x1A2 && vendorBuys[i].second.size() == 21);
        Reader buy(vendorBuys[i].second);
        assert(buy.u64() == 0xF130000045000103ull);
        assert(buy.u32() == 159 && buy.u32() == 7 && buy.u32() == expectedCounts[i]);
        assert(buy.u8() == 0 && !buy.bad && !buy.left());
    }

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

    Writer questLoot;
    questLoot.u64(0xF130000045000106ull);
    questLoot.u8(1);
    questLoot.u32(75);
    questLoot.u8(1);
    questLoot.u8(4); questLoot.u32(1111); questLoot.u32(1); questLoot.u32(781); questLoot.u32(0);
    questLoot.u32(0); questLoot.u8(0);
    questLoot.u8(1);
    questLoot.u8(5); questLoot.u32(2222); questLoot.u32(3); questLoot.u32(782); questLoot.u32(0);
    questLoot.u32(0); questLoot.u8(0);
    assert(game.handle(0x160, questLoot.b, 2550));
    assert(game.lootWindow.open && game.lootWindow.money == 75 && game.lootWindow.items.size() == 2);
    assert(game.lootWindow.items[0].itemId == 1111 && game.lootWindow.items[1].itemId == 2222 &&
           game.lootWindow.items[1].count == 3);

    Writer truncatedQuestLoot;
    truncatedQuestLoot.u64(0xF130000045000107ull);
    truncatedQuestLoot.u8(1);
    truncatedQuestLoot.u32(90);
    truncatedQuestLoot.u8(1);
    truncatedQuestLoot.u8(6); truncatedQuestLoot.u32(3333); truncatedQuestLoot.u32(2);
    truncatedQuestLoot.u32(783); truncatedQuestLoot.u32(0); truncatedQuestLoot.u32(0); truncatedQuestLoot.u8(0);
    truncatedQuestLoot.u8(1);
    assert(game.handle(0x160, truncatedQuestLoot.b, 2600));
    assert(game.lootWindow.open && game.lootWindow.money == 90 && game.lootWindow.items.size() == 1 &&
           game.lootWindow.items[0].itemId == 3333 && game.lootWindow.items[0].count == 2);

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
               "D\t300\tElwynn Forest\t1\t14\t4\t0\n"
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
    Writer activityPlayerUpdate;
    activityPlayerUpdate.u32(1); activityPlayerUpdate.u8(3); activityPlayerUpdate.packedGuid(playerGuid);
    activityPlayerUpdate.u8(4); activityPlayerUpdate.u16(0x0001 | 0x0040);
    activityPlayerUpdate.f32(0); activityPlayerUpdate.f32(0); activityPlayerUpdate.f32(0); activityPlayerUpdate.f32(0);
    const uint8_t levelMaskCount = (UF::UNIT_LEVEL / 32) + 1;
    activityPlayerUpdate.u8(levelMaskCount);
    for (uint8_t block = 0; block < levelMaskCount; ++block)
        activityPlayerUpdate.u32(block == UF::UNIT_LEVEL / 32 ? 1u << (UF::UNIT_LEVEL % 32) : 0);
    for (uint8_t block = 0; block < levelMaskCount; ++block)
        if (block == UF::UNIT_LEVEL / 32) activityPlayerUpdate.u32(70);
    assert(activities.objects.parseUpdate(activityPlayerUpdate.b.data(), activityPlayerUpdate.b.size(), 2500));
    assert(activities.selfObject() && activities.selfObject()->level() == 70);
    assert(activities.lfgDungeons.all().size() == 1 && activities.lfgDungeons.all()[0].id == 258);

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
    setPlayerLevel(activities, playerGuid, 14);
    activityOpcode = 0;
    activities.lfgJoin(258, 8, 2750);
    assert(activityOpcode == 0);
    setPlayerLevel(activities, playerGuid, 70);
    activities.lfgJoin(258, 8, 2800);
    assert(activityOpcode == 0x35C);
    {
        Reader join(activitySent);
        assert(join.u32() == 8 && join.u8() == 0 && join.u8() == 0 && join.u8() == 1);
        assert(join.u32() == 0x01000102 && join.u8() == 3);
        assert(join.u8() == 0 && join.u8() == 0 && join.u8() == 0 && join.cstr().empty());
        assert(!join.bad && !join.left());
    }

    Writer lfgQueueStatus;
    lfgQueueStatus.u32(0x01000102);
    lfgQueueStatus.u32(120); lfgQueueStatus.u32(90); lfgQueueStatus.u32(60);
    lfgQueueStatus.u32(45); lfgQueueStatus.u32(30);
    lfgQueueStatus.u8(1); lfgQueueStatus.u8(2); lfgQueueStatus.u8(3); lfgQueueStatus.u32(17);
    assert(activities.handle(BattlegroundWire::SMSG_LFG_QUEUE_STATUS, lfgQueueStatus.b, 2850));
    assert(activities.lfg.queued && activities.lfg.queueStatusKnown && activities.lfg.secondsQueued == 17);
    assert(activities.lfg.averageWaitSeconds == 120 && activities.lfg.roleWaitSeconds == 90);
    assert(activities.lfg.tanksNeeded == 1 && activities.lfg.healersNeeded == 2 && activities.lfg.dpsNeeded == 3);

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

    setPlayerLevel(activities, playerGuid, 9);
    activityOpcode = 0;
    activities.joinBattleground(1, 3150);
    activities.requestBattlefieldList(1, 3175);
    assert(activityOpcode == 0);
    setPlayerLevel(activities, playerGuid, 55);
    activities.requestBattlefieldList(1, 3200);
    assert(activityOpcode == BattlegroundWire::CMSG_BATTLEFIELD_LIST);
    {
        Reader listRequest(activitySent);
        assert(listRequest.u32() == 1 && listRequest.u8() == 0 && listRequest.u8() == 1);
        assert(!listRequest.bad && !listRequest.left());
    }
    Writer listResponse;
    listResponse.u32(1); listResponse.u8(1); listResponse.u8(0);
    listResponse.u32(51); listResponse.u32(60); listResponse.u32(2);
    listResponse.u32(10); listResponse.u32(20);
    assert(activities.handle(BattlegroundWire::SMSG_BATTLEFIELD_LIST, listResponse.b, 3225));
    assert(activities.battlefieldList.instances.size() == 2 && activities.battlefieldList.instances[1] == 20);
    activities.joinBattleground(1, 3250, 20);
    assert(activityOpcode == 0x2EE);
    {
        Reader join(activitySent);
        assert(join.u64() == 0 && join.u32() == 1 && join.u32() == 20 && join.u8() == 0);
        assert(!join.bad && !join.left());
    }

    Writer battlefieldReady;
    battlefieldReady.u32(0); battlefieldReady.u8(0); battlefieldReady.u8(0);
    battlefieldReady.u32(1); battlefieldReady.u16(0x1F90);
    battlefieldReady.u8(51); battlefieldReady.u8(60); battlefieldReady.u32(9); battlefieldReady.u8(0);
    battlefieldReady.u32(2); battlefieldReady.u32(30); battlefieldReady.u32(0); battlefieldReady.u32(0);
    battlefieldReady.u32(120000);
    assert(activities.handle(0x2D4, battlefieldReady.b, 3300));
    assert(activities.battleground.ready && activities.battleground.mapId == 30);
    activities.battlefieldPort(true, 3400);
    assert(activityOpcode == 0x2D5);
    {
        Reader port(activitySent);
        assert(port.u8() == 0 && port.u8() == 0 && port.u32() == 1);
        assert(port.u16() == 0 && port.u8() == 1 && !port.bad && !port.left());
    }

    Writer battlefieldInvitedAgain;
    battlefieldInvitedAgain.u32(0); battlefieldInvitedAgain.u8(0); battlefieldInvitedAgain.u8(0);
    battlefieldInvitedAgain.u32(1); battlefieldInvitedAgain.u16(0x1F90);
    battlefieldInvitedAgain.u8(51); battlefieldInvitedAgain.u8(60); battlefieldInvitedAgain.u32(9);
    battlefieldInvitedAgain.u8(0); battlefieldInvitedAgain.u32(2);
    battlefieldInvitedAgain.u32(30); battlefieldInvitedAgain.u32(0); battlefieldInvitedAgain.u32(0);
    battlefieldInvitedAgain.u32(120000);
    assert(activities.handle(0x2D4, battlefieldInvitedAgain.b, 3450));
    assert(activities.battleground.ready && activities.battleground.queued);
    activities.battlefieldPort(false, 3475);
    assert(activityOpcode == 0x2D5 && !activities.battleground.queued);
    {
        Reader port(activitySent);
        assert(port.u8() == 0 && port.u8() == 0 && port.u32() == 1);
        assert(port.u16() == 0 && port.u8() == 0 && !port.bad && !port.left());
    }

    Writer battlefieldActive;
    battlefieldActive.u32(0); battlefieldActive.u8(0); battlefieldActive.u8(0);
    battlefieldActive.u32(1); battlefieldActive.u16(0x1F90);
    battlefieldActive.u8(51); battlefieldActive.u8(60); battlefieldActive.u32(9); battlefieldActive.u8(0);
    battlefieldActive.u32(3); battlefieldActive.u32(30); battlefieldActive.u32(0); battlefieldActive.u32(0);
    battlefieldActive.u32(1000);
    assert(activities.handle(0x2D4, battlefieldActive.b, 3500));
    assert(!activities.battleground.ready && activities.battleground.mapId == 30);
    Writer battlefieldQueued;
    battlefieldQueued.u32(0); battlefieldQueued.u8(0); battlefieldQueued.u8(0);
    battlefieldQueued.u32(1); battlefieldQueued.u16(0x1F90);
    battlefieldQueued.u8(51); battlefieldQueued.u8(60); battlefieldQueued.u32(0); battlefieldQueued.u8(0);
    battlefieldQueued.u32(1); battlefieldQueued.u32(0); battlefieldQueued.u32(0);
    assert(activities.handle(0x2D4, battlefieldQueued.b, 3550) && activities.battleground.queued);
    activities.battlefieldPort(false, 3600);
    assert(activityOpcode == 0x2D5 && !activities.battleground.queued);
    {
        Reader port(activitySent);
        assert(port.u8() == 0 && port.u8() == 0 && port.u32() == 1);
        assert(port.u16() == 0 && port.u8() == 0 && !port.bad && !port.left());
    }
    activities.battlegrounds.loadWotlkFallback();
    setPlayerLevel(activities, playerGuid, 80);
    activities.joinBattleground(2, 3650);
    assert(activityOpcode == 0x2EE);

    Writer lfgStatus;
    lfgStatus.u8(0); lfgStatus.u8(1); lfgStatus.u8(1); lfgStatus.u8(0); lfgStatus.u8(0); lfgStatus.u8(1);
    lfgStatus.u32(0x01000102); lfgStatus.cstr("");
    activities.lfg.queued = false;
    activities.lfg.active = true;
    activities.lfg.dungeonId = 777;
    assert(activities.handle(0x360, lfgStatus.b, 3650));
    assert(!activities.lfg.queued && activities.lfg.active && activities.lfg.dungeonId == 777);
    assert(activities.handle(0x367, lfgStatus.b, 3675));
    assert(activities.lfg.queued && !activities.lfg.active && activities.lfg.dungeonId == 258);
    Writer lfgLeft;
    lfgLeft.u8(0); lfgLeft.u8(0);
    assert(activities.handle(0x367, lfgLeft.b, 3700) && !activities.lfg.queued && !activities.lfg.active);

    Writer lfgGroupStatus;
    lfgGroupStatus.u8(1); lfgGroupStatus.u8(1); lfgGroupStatus.u8(0);
    lfgGroupStatus.u8(0); lfgGroupStatus.u8(0); lfgGroupStatus.u8(1);
    lfgGroupStatus.u32(0x01000102); lfgGroupStatus.cstr("");
    assert(activities.handle(0x367, lfgGroupStatus.b, 3750));
    assert(activities.lfg.active && !activities.lfg.queued && activities.lfg.dungeonId == 258);
    activities.lfgTeleport(false, 3800);
    assert(activityOpcode == 0x370);
    {
        Reader teleport(activitySent);
        assert(teleport.u8() == 0 && !teleport.bad && !teleport.left());
    }
    activities.lfgTeleport(true, 3850);
    assert(activityOpcode == 0x370);
    {
        Reader teleport(activitySent);
        assert(teleport.u8() == 1 && !teleport.bad && !teleport.left());
    }
    std::remove(activityPath);
}
