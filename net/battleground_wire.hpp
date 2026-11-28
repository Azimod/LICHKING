// WotLK 3.3.5a LFG and battleground packet layouts.
#pragma once

#include <utility>
#include <vector>

#include "wire.hpp"

namespace w3n {

namespace BattlegroundWire {
constexpr uint16_t CMSG_BATTLEFIELD_LIST = 0x23C;
constexpr uint16_t SMSG_BATTLEFIELD_LIST = 0x23D;
constexpr uint16_t SMSG_BATTLEFIELD_STATUS = 0x2D4;
constexpr uint16_t CMSG_BATTLEFIELD_PORT = 0x2D5;
constexpr uint16_t SMSG_LFG_QUEUE_STATUS = 0x365;
constexpr uint32_t kMaxInstances = 256;
}

struct LfgQueueStatus {
    uint32_t dungeonEntry = 0;
    int32_t averageWaitSeconds = -1, roleWaitSeconds = -1;
    int32_t tankWaitSeconds = -1, healerWaitSeconds = -1, dpsWaitSeconds = -1;
    uint8_t tanksNeeded = 0, healersNeeded = 0, dpsNeeded = 0;
    uint32_t secondsQueued = 0;
};

struct LfgProposalMember {
    uint32_t role = 0;
    bool self = false, inDungeon = false, sameGroup = false, answered = false, accepted = false;
};

struct LfgProposalUpdate {
    uint32_t dungeonEntry = 0, proposalId = 0, completedEncounters = 0;
    uint8_t state = 0;
    bool silent = false;
    std::vector<LfgProposalMember> members;
};

struct BattlefieldList {
    uint32_t battlegroundId = 0, minLevel = 0, maxLevel = 0;
    bool registered = false, holiday = false;
    std::vector<uint32_t> instances;
};

struct BattlefieldStatus {
    uint32_t queueSlot = 0, battlegroundId = 0, minLevel = 0, maxLevel = 0, instanceId = 0, status = 0;
    uint8_t arenaType = 0;
    bool rated = false;
    uint32_t mapId = 0, averageWaitMs = 0, timeInQueueMs = 0, inviteTimeoutMs = 0;
};

inline bool parseLfgQueueStatus(const Bytes& data, LfgQueueStatus* out) {
    if (!out || data.size() != 31) return false;
    Reader r(data);
    LfgQueueStatus parsed;
    parsed.dungeonEntry = r.u32();
    parsed.averageWaitSeconds = static_cast<int32_t>(r.u32());
    parsed.roleWaitSeconds = static_cast<int32_t>(r.u32());
    parsed.tankWaitSeconds = static_cast<int32_t>(r.u32());
    parsed.healerWaitSeconds = static_cast<int32_t>(r.u32());
    parsed.dpsWaitSeconds = static_cast<int32_t>(r.u32());
    parsed.tanksNeeded = r.u8();
    parsed.healersNeeded = r.u8();
    parsed.dpsNeeded = r.u8();
    parsed.secondsQueued = r.u32();
    if (r.bad || r.left()) return false;
    *out = parsed;
    return true;
}

inline bool parseLfgProposalUpdate(const Bytes& data, LfgProposalUpdate* out) {
    if (!out || data.size() < 15) return false;
    Reader r(data);
    LfgProposalUpdate parsed;
    parsed.dungeonEntry = r.u32();
    parsed.state = r.u8();
    parsed.proposalId = r.u32();
    parsed.completedEncounters = r.u32();
    parsed.silent = r.u8() != 0;
    const uint8_t count = r.u8();
    constexpr size_t kMemberBytes = 9;
    if (r.bad || parsed.state > 2 || count > 5 || r.left() != static_cast<size_t>(count) * kMemberBytes) return false;
    parsed.members.reserve(count);
    for (uint8_t i = 0; i < count; ++i) {
        LfgProposalMember member;
        member.role = r.u32();
        member.self = r.u8() != 0;
        member.inDungeon = r.u8() != 0;
        member.sameGroup = r.u8() != 0;
        member.answered = r.u8() != 0;
        member.accepted = r.u8() != 0;
        parsed.members.push_back(member);
    }
    if (r.bad || r.left()) return false;
    *out = std::move(parsed);
    return true;
}

inline bool parseBattlefieldList(const Bytes& data, BattlefieldList* out) {
    if (!out || data.size() < 18) return false;
    Reader r(data);
    BattlefieldList parsed;
    parsed.battlegroundId = r.u32();
    parsed.registered = r.u8() != 0;
    parsed.holiday = r.u8() != 0;
    parsed.minLevel = r.u32();
    parsed.maxLevel = r.u32();
    const uint32_t count = r.u32();
    if (r.bad || count > BattlegroundWire::kMaxInstances ||
        r.left() != static_cast<size_t>(count) * sizeof(uint32_t)) return false;
    parsed.instances.reserve(count);
    for (uint32_t i = 0; i < count; ++i) parsed.instances.push_back(r.u32());
    if (r.bad || r.left()) return false;
    *out = std::move(parsed);
    return true;
}

inline bool parseBattlefieldStatus(const Bytes& data, BattlefieldStatus* out) {
    if (!out || data.size() < 23) return false;
    Reader r(data);
    BattlefieldStatus parsed;
    parsed.queueSlot = r.u32();
    parsed.arenaType = r.u8();
    r.u8(); // arena marker
    parsed.battlegroundId = r.u32();
    r.u16(); // WotLK marker 0x1F90
    parsed.minLevel = r.u8();
    parsed.maxLevel = r.u8();
    parsed.instanceId = r.u32();
    parsed.rated = r.u8() != 0;
    parsed.status = r.u32();
    switch (parsed.status) {
        case 0:
            break;
        case 1:
            if (r.left() != 8) return false;
            parsed.averageWaitMs = r.u32();
            parsed.timeInQueueMs = r.u32();
            break;
        case 2:
        case 3:
            if (r.left() != 16) return false;
            parsed.mapId = r.u32();
            r.u32(); // random queue id (low)
            r.u32(); // random queue id (high)
            parsed.inviteTimeoutMs = r.u32();
            break;
        case 4:
            break;
        default:
            return false;
    }
    if (r.bad || r.left()) return false;
    *out = parsed;
    return true;
}

} // namespace w3n
