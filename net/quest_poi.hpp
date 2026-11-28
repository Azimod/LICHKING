// quest_poi.hpp — pure WotLK 3.3.5a quest POI wire types and helpers.
#pragma once

#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <utility>
#include <vector>

#include "wire.hpp"

namespace w3n {

namespace QuestPoiWire {
constexpr uint16_t CMSG_QUEST_POI_QUERY = 0x1E3;
constexpr uint16_t SMSG_QUEST_POI_QUERY_RESPONSE = 0x1E4;
}

struct QuestPoiPoint {
    int32_t x = 0, y = 0;  // canonical world axes (swapped from the wire's x/y order)
};

struct QuestPoi {
    uint32_t questId = 0, poiId = 0, mapId = 0, areaId = 0, floorId = 0;
    int32_t objectiveIndex = -1;  // -1 is the quest endpoint
    std::vector<QuestPoiPoint> points;
    float x = 0, y = 0;            // centroid for the marker
    bool hasPosition = false;
};

struct QuestPoiQuest {
    uint32_t questId = 0;
    std::vector<QuestPoi> pois;
};

struct QuestPoiResponse {
    std::vector<QuestPoiQuest> quests;
};

struct QuestPoiQuery {
    std::vector<uint32_t> questIds;  // sorted, unique IDs
    Bytes payload;                   // count + IDs, empty when unchanged or no IDs
    bool changed = false;
};

namespace quest_poi_detail {
constexpr uint32_t kMaxQuests = 25;
constexpr uint32_t kMaxPoisPerQuest = 256;
constexpr uint32_t kMaxPointsPerPoi = 1024;
constexpr uint32_t kMaxPointsTotal = 8192;

inline std::vector<uint32_t> canonicalQuestIds(const std::vector<uint32_t>& ids) {
    std::vector<uint32_t> out;
    out.reserve(ids.size());
    for (uint32_t id : ids) if (id) out.push_back(id);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
}  // namespace quest_poi_detail

inline bool parseQuestPoiResponse(const uint8_t* data, size_t size, QuestPoiResponse* out) {
    if (!out || (!data && size)) return false;
    Reader r(data, size);
    const uint32_t questCount = r.u32();
    if (r.bad || questCount > quest_poi_detail::kMaxQuests) return false;

    QuestPoiResponse parsed;
    parsed.quests.reserve(questCount);
    std::unordered_set<uint32_t> seenQuests;
    uint32_t totalPoints = 0;
    for (uint32_t qi = 0; qi < questCount; ++qi) {
        if (r.left() < 8) return false;
        QuestPoiQuest quest;
        quest.questId = r.u32();
        const uint32_t poiCount = r.u32();
        if (r.bad || !quest.questId || poiCount > quest_poi_detail::kMaxPoisPerQuest ||
            !seenQuests.insert(quest.questId).second) return false;
        quest.pois.reserve(poiCount);
        for (uint32_t pi = 0; pi < poiCount; ++pi) {
            if (r.left() < 32) return false;
            QuestPoi poi;
            poi.questId = quest.questId;
            poi.poiId = r.u32();
            poi.objectiveIndex = static_cast<int32_t>(r.u32());
            poi.mapId = r.u32();
            poi.areaId = r.u32();
            poi.floorId = r.u32();
            r.u32();  // unk1
            r.u32();  // unk2
            const uint32_t pointCount = r.u32();
            if (r.bad || pointCount > quest_poi_detail::kMaxPointsPerPoi ||
                pointCount > quest_poi_detail::kMaxPointsTotal - totalPoints ||
                pointCount > r.left() / 8) return false;
            totalPoints += pointCount;
            poi.points.reserve(pointCount);
            double sumX = 0, sumY = 0;
            for (uint32_t pt = 0; pt < pointCount; ++pt) {
                const int32_t wireX = static_cast<int32_t>(r.u32());
                const int32_t wireY = static_cast<int32_t>(r.u32());
                if (r.bad) return false;
                poi.points.push_back({wireY, wireX});
                sumX += wireY;
                sumY += wireX;
            }
            if (pointCount) {
                poi.x = static_cast<float>(sumX / pointCount);
                poi.y = static_cast<float>(sumY / pointCount);
                poi.hasPosition = true;
            }
            quest.pois.push_back(std::move(poi));
        }
        parsed.quests.push_back(std::move(quest));
    }
    if (r.bad || r.left()) return false;
    *out = std::move(parsed);
    return true;
}

inline QuestPoiQuery makeQuestPoiQuery(const std::vector<uint32_t>& questIds,
                                       const std::vector<uint32_t>& previousQuestIds) {
    QuestPoiQuery query;
    query.questIds = quest_poi_detail::canonicalQuestIds(questIds);
    query.changed = query.questIds != quest_poi_detail::canonicalQuestIds(previousQuestIds);
    if (!query.changed || query.questIds.empty()) return query;
    Writer w;
    w.u32(static_cast<uint32_t>(query.questIds.size()));
    for (uint32_t id : query.questIds) w.u32(id);
    query.payload = std::move(w.b);
    return query;
}

inline bool questPoiEndpointIsReward(bool complete, bool failed) {
    return complete && !failed;
}

}  // namespace w3n
