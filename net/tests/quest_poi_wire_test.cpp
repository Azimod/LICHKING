#include "../quest_poi.hpp"

#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

using namespace w3n;

static void writePoi(Writer& w, uint32_t id, int32_t objectiveIndex, uint32_t mapId,
                     const std::vector<std::pair<int32_t, int32_t>>& points) {
    w.u32(id);
    w.u32(static_cast<uint32_t>(objectiveIndex));
    w.u32(mapId);
    w.u32(12);  // area
    w.u32(2);   // floor
    w.u32(0); w.u32(0);
    w.u32(static_cast<uint32_t>(points.size()));
    for (const auto& [x, y] : points) {
        w.u32(static_cast<uint32_t>(x));
        w.u32(static_cast<uint32_t>(y));
    }
}

int main() {
    static_assert(QuestPoiWire::CMSG_QUEST_POI_QUERY == 0x1E3);
    static_assert(QuestPoiWire::SMSG_QUEST_POI_QUERY_RESPONSE == 0x1E4);

    Writer packet;
    packet.u32(2);
    packet.u32(7); packet.u32(3);
    writePoi(packet, 10, 0, 0xFFFF, {});  // no points, and not the current map
    writePoi(packet, 11, -1, 0xFFFF, {{-30, 40}, {10, 20}});
    writePoi(packet, 12, 1, 0xFFFF, {{10, 20}, {30, 40}, {-10, 60}});
    packet.u32(8); packet.u32(1);
    writePoi(packet, 20, 2, 1, {{-100, -200}});

    QuestPoiResponse response;
    assert(parseQuestPoiResponse(packet.b.data(), packet.b.size(), &response));
    assert(response.quests.size() == 2);
    assert(response.quests[0].questId == 7 && response.quests[0].pois.size() == 3);
    assert(response.quests[1].questId == 8 && response.quests[1].pois.size() == 1);
    assert(!response.quests[0].pois[0].hasPosition);

    const QuestPoi& endpoint = response.quests[0].pois[1];
    assert(endpoint.objectiveIndex == -1 && endpoint.mapId == 0xFFFF && endpoint.hasPosition);
    assert(endpoint.points.size() == 2 && endpoint.points[0].x == 40 && endpoint.points[0].y == -30);
    assert(endpoint.x == 30.0f && endpoint.y == -10.0f);

    const QuestPoi& polygon = response.quests[0].pois[2];
    assert(polygon.objectiveIndex == 1 && polygon.points.size() == 3 && polygon.hasPosition);
    assert(polygon.points[0].x == 20 && polygon.points[0].y == 10);
    assert(polygon.x == 40.0f && polygon.y == 10.0f);

    const QuestPoi& point = response.quests[1].pois[0];
    assert(point.objectiveIndex == 2 && point.points.size() == 1);
    assert(point.points[0].x == -200 && point.points[0].y == -100);
    assert(point.x == -200.0f && point.y == -100.0f);

    QuestPoiResponse unchanged;
    unchanged.quests.push_back({99, {}});
    for (size_t size = 0; size < packet.b.size(); ++size) {
        assert(!parseQuestPoiResponse(packet.b.data(), size, &unchanged));
        assert(unchanged.quests.size() == 1 && unchanged.quests[0].questId == 99);
    }
    Writer trailing = packet;
    trailing.u8(0);
    assert(!parseQuestPoiResponse(trailing.b.data(), trailing.b.size(), &unchanged));

    Writer tooManyQuests;
    tooManyQuests.u32(26);
    assert(!parseQuestPoiResponse(tooManyQuests.b.data(), tooManyQuests.b.size(), &unchanged));

    Writer tooManyPois;
    tooManyPois.u32(1); tooManyPois.u32(7); tooManyPois.u32(257);
    assert(!parseQuestPoiResponse(tooManyPois.b.data(), tooManyPois.b.size(), &unchanged));

    Writer tooManyPoints;
    tooManyPoints.u32(1); tooManyPoints.u32(7); tooManyPoints.u32(1);
    writePoi(tooManyPoints, 1, 0, 0, {});
    const size_t countOffset = tooManyPoints.b.size() - 4;
    tooManyPoints.b[countOffset] = 1;  // replace pointCount 0 with 1025
    tooManyPoints.b[countOffset + 1] = 4;
    tooManyPoints.b[countOffset + 2] = 0;
    tooManyPoints.b[countOffset + 3] = 0;
    assert(!parseQuestPoiResponse(tooManyPoints.b.data(), tooManyPoints.b.size(), &unchanged));

    Writer excessiveTotalPoints;
    excessiveTotalPoints.u32(1); excessiveTotalPoints.u32(7); excessiveTotalPoints.u32(9);
    for (uint32_t i = 0; i < 8; ++i) {
        std::vector<std::pair<int32_t, int32_t>> points(1024, {0, 0});
        writePoi(excessiveTotalPoints, i, 0, 0, points);
    }
    writePoi(excessiveTotalPoints, 9, 0, 0, {{0, 0}});
    assert(!parseQuestPoiResponse(excessiveTotalPoints.b.data(), excessiveTotalPoints.b.size(), &unchanged));
    assert(unchanged.quests.size() == 1 && unchanged.quests[0].questId == 99);

    QuestPoiQuery query = makeQuestPoiQuery({7, 3, 7, 0}, {});
    assert(query.changed && query.questIds == std::vector<uint32_t>({3, 7}));
    Reader queryReader(query.payload);
    assert(queryReader.u32() == 2 && queryReader.u32() == 3 && queryReader.u32() == 7);
    assert(!queryReader.bad && queryReader.left() == 0);

    QuestPoiQuery duplicateQuery = makeQuestPoiQuery({3, 7, 3}, query.questIds);
    assert(!duplicateQuery.changed && duplicateQuery.payload.empty());
    QuestPoiQuery reducedQuery = makeQuestPoiQuery({7}, query.questIds);
    assert(reducedQuery.changed && reducedQuery.questIds == std::vector<uint32_t>({7}));
    QuestPoiQuery clearedQuery = makeQuestPoiQuery({}, query.questIds);
    assert(clearedQuery.changed && clearedQuery.questIds.empty() && clearedQuery.payload.empty());

    assert(questPoiEndpointIsReward(true, false));
    assert(!questPoiEndpointIsReward(false, false));
    assert(!questPoiEndpointIsReward(true, true));
}
