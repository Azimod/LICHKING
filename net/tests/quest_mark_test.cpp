#include "../game.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <map>
#include <vector>

using namespace w3n;

int main() {
    struct ExpectedMark {
        const char* glyph;
        bool grey;
        bool questVerb;
    };
    const std::array<ExpectedMark, 11> expected = {{
        {"", false, false}, {"", false, false}, {"!", true, true}, {"?", true, true},
        {"!", true, true}, {"?", true, false}, {"?", false, true}, {"!", false, true},
        {"!", false, true}, {"?", false, true}, {"?", false, true},
    }};

    GameSession game;
    FactionTemplate playerFaction;
    playerFaction.id = 1;
    playerFaction.ourMask = FactionMask::Player;
    game.factions.add(playerFaction);
    FactionTemplate npcFaction;
    npcFaction.id = 2;
    npcFaction.friendlyMask = FactionMask::Player;
    game.factions.add(npcFaction);

    auto create = [&](uint64_t guid, uint8_t type, bool self, float x, std::map<uint16_t, uint32_t> fields) {
        Writer w;
        w.u32(1); w.u8(2); w.packedGuid(guid); w.u8(type);
        w.u16(self ? 0x71 : 0x70); w.u32(0); w.u16(0); w.u32(0);
        w.f32(x); w.f32(0); w.f32(0); w.f32(0); w.f32(0);
        for (int i = 0; i < 9; ++i) w.f32(7);
        w.u32(1);
        fields[0] = static_cast<uint32_t>(guid);
        fields[1] = static_cast<uint32_t>(guid >> 32);
        fields[2] = type == 4 ? 0x19u : 0x9u;
        uint16_t top = 0;
        for (const auto& [index, value] : fields) {
            (void)value;
            top = std::max(top, index);
        }
        const uint8_t blocks = static_cast<uint8_t>(top / 32 + 1);
        std::vector<uint32_t> masks(blocks, 0);
        for (const auto& [index, value] : fields) {
            (void)value;
            masks[index / 32] |= 1u << (index % 32);
        }
        w.u8(blocks);
        for (uint32_t mask : masks) w.u32(mask);
        for (const auto& [index, value] : fields) {
            (void)index;
            w.u32(value);
        }
        assert(game.handle(0x0A9, w.b, 1000));
    };

    constexpr uint64_t me = 0x77, npcGuid = 0xF130000045000102ull;
    create(me, 4, true, 0, {{UF::UNIT_HEALTH, 100}, {UF::UNIT_MAXHEALTH, 100},
                            {UF::UNIT_FACTIONTEMPLATE, 1}});
    game.objects.setSelf(me);
    create(npcGuid, 3, false, 5, {{UF::UNIT_HEALTH, 100}, {UF::UNIT_MAXHEALTH, 100},
                                  {UF::UNIT_NPC_FLAGS, 2}, {UF::UNIT_FACTIONTEMPLATE, 2}});
    const WorldObject* npc = game.objects.find(npcGuid);
    assert(npc);

    for (uint32_t status = 0; status < expected.size(); ++status) {
        Writer packet;
        packet.u64(npcGuid);
        packet.u8(static_cast<uint8_t>(status));
        assert(game.handle(0x183, packet.b, 1100 + status));
        assert(std::strcmp(questMarkGlyph(status), expected[status].glyph) == 0);
        assert(questMarkGrey(status) == expected[status].grey);
        const char* verb = game.useVerb(*npc);
        assert((verb && std::strcmp(verb, "Quest") == 0) == expected[status].questVerb);
    }

    uint32_t statusQueries = 0, poiQueries = 0;
    Bytes poiQueryBody;
    game.tap = [&](uint32_t, int direction, uint16_t op, const Bytes& body) {
        if (direction == 1 && op == 0x182) ++statusQueries;
        if (direction == 1 && op == QuestPoiWire::CMSG_QUEST_POI_QUERY) {
            ++poiQueries;
            poiQueryBody = body;
        }
    };
    game.update(2000);
    assert(statusQueries == 1);
    assert(game.stats.questLogSnapshots == 1);
    assert(game.stats.questStatusScans == 1);
    game.update(2001);
    assert(statusQueries == 1);
    assert(game.stats.questLogSnapshots == 1);
    assert(game.stats.questStatusScans == 1);

    game.questDialog.kind = QuestDialog::Kind::Details;
    game.questDialog.npc = npcGuid;
    game.questDialog.quest = 7;
    game.acceptQuest(2100);
    assert(game.questGiverStatus(npcGuid) == 0);
    WorldObject* player = game.objects.find(me);
    assert(player);
    player->fields.resize(UF::PLAYER_QUEST_LOG_1_1 + 1);
    player->fields[UF::PLAYER_QUEST_LOG_1_1] = 7;
    game.update(2100);
    assert(game.stats.questLogSnapshots == 2);
    assert(poiQueries == 1);
    Reader poiQueryReader(poiQueryBody);
    assert(poiQueryReader.u32() == 1 && poiQueryReader.u32() == 7 &&
           !poiQueryReader.bad && !poiQueryReader.left());

    Writer poiResponse;
    poiResponse.u32(1);                    // quest count
    poiResponse.u32(7); poiResponse.u32(1); // quest ID, POI count
    poiResponse.u32(12);                    // poi ID
    poiResponse.u32(1);                     // objective index
    poiResponse.u32(0);                     // map ID
    poiResponse.u32(1519);                  // WorldMapArea ID
    poiResponse.u32(0);                     // floor
    poiResponse.u32(0); poiResponse.u32(0); // unknown fields
    poiResponse.u32(3);                     // polygon point count
    poiResponse.u32(10); poiResponse.u32(20);
    poiResponse.u32(30); poiResponse.u32(40);
    poiResponse.u32(50); poiResponse.u32(60);
    assert(game.handle(QuestPoiWire::SMSG_QUEST_POI_QUERY_RESPONSE, poiResponse.b, 2100));
    const QuestPoiQuest* receivedPois = game.questPoiQuest(7);
    assert(receivedPois && receivedPois->pois.size() == 1);
    assert(receivedPois->pois[0].poiId == 12 && receivedPois->pois[0].objectiveIndex == 1 &&
           receivedPois->pois[0].mapId == 0 && receivedPois->pois[0].areaId == 1519 &&
           receivedPois->pois[0].floorId == 0);
    assert(receivedPois->pois[0].points.size() == 3 &&
           receivedPois->pois[0].points[0].x == 20 && receivedPois->pois[0].points[0].y == 10);
    game.update(2101);
    assert(game.stats.questLogSnapshots == 2);
    assert(poiQueries == 1);
    game.update(6999);
    assert(statusQueries == 1);
    assert(game.stats.questStatusScans == 1);
    game.update(7000);
    assert(statusQueries == 2);
    assert(game.stats.questStatusScans == 2);

    Writer kill;
    kill.u32(7); kill.u32(6); kill.u32(1); kill.u32(2); kill.u64(0);
    assert(game.handle(0x199, kill.b, 7100));
    game.update(7100);
    Writer item;
    item.u32(750); item.u32(1);
    assert(game.handle(0x19A, item.b, 7200));
    game.update(7200);
    Writer objectiveComplete;
    objectiveComplete.u32(7);
    assert(game.handle(0x198, objectiveComplete.b, 7300));
    game.update(7300);
    game.update(11999);
    assert(statusQueries == 2);
    game.update(12000);
    assert(statusQueries == 3);

    Writer delivery;
    delivery.u32(7); delivery.u32(0); delivery.u32(100); delivery.u32(0); delivery.u32(0);
    assert(game.handle(0x191, delivery.b, 12100));
    game.update(12100);
    game.update(17000);
    assert(statusQueries == 4);

    game.abandonQuest(0, 17100);
    game.update(17100);
    game.update(22000);
    assert(statusQueries == 5);

    Writer failed;
    failed.u32(7);
    assert(game.handle(0x196, failed.b, 22100));
    game.update(22100);
    game.update(27000);
    assert(statusQueries == 6);

    Writer giverFailed;
    giverFailed.u32(7); giverFailed.u32(2);
    assert(game.handle(0x192, giverFailed.b, 27100));
    game.update(27100);
    game.update(32000);
    assert(statusQueries == 7);

    Writer currentStatus;
    currentStatus.u64(npcGuid);
    currentStatus.u8(8);
    assert(game.handle(0x183, currentStatus.b, 32001));
    assert(game.questGiverStatus(npcGuid) == 8);

    Writer newWorld;
    newWorld.u32(1);
    newWorld.f32(0); newWorld.f32(0); newWorld.f32(0); newWorld.f32(0);
    assert(game.handle(0x03E, newWorld.b, 32002));
    assert(game.questGiverStatus(npcGuid) == 0);

    create(me, 4, true, 0, {{UF::UNIT_HEALTH, 100}, {UF::UNIT_MAXHEALTH, 100},
                            {UF::PLAYER_QUEST_LOG_1_1, 7},
                            {UF::UNIT_FACTIONTEMPLATE, 1}});
    game.objects.setSelf(me);
    create(npcGuid, 3, false, 5, {{UF::UNIT_HEALTH, 100}, {UF::UNIT_MAXHEALTH, 100},
                                  {UF::UNIT_NPC_FLAGS, 2}, {UF::UNIT_FACTIONTEMPLATE, 2}});
    game.update(32003);
    assert(statusQueries == 8);
}
