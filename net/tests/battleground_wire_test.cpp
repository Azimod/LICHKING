#include "../battleground_wire.hpp"

#include <cassert>

using namespace w3n;

int main() {
    Writer queue;
    queue.u32(0x01000102);
    queue.u32(120); queue.u32(90); queue.u32(0xFFFFFFFFu); queue.u32(240); queue.u32(60);
    queue.u8(1); queue.u8(2); queue.u8(3); queue.u32(17);
    LfgQueueStatus queueStatus;
    assert(parseLfgQueueStatus(queue.b, &queueStatus));
    assert(queueStatus.dungeonEntry == 0x01000102);
    assert(queueStatus.averageWaitSeconds == 120 && queueStatus.roleWaitSeconds == 90);
    assert(queueStatus.tankWaitSeconds == -1 && queueStatus.healerWaitSeconds == 240);
    assert(queueStatus.dpsWaitSeconds == 60 && queueStatus.tanksNeeded == 1);
    assert(queueStatus.healersNeeded == 2 && queueStatus.dpsNeeded == 3);
    assert(queueStatus.secondsQueued == 17);
    LfgQueueStatus unchangedQueue;
    unchangedQueue.secondsQueued = 99;
    queue.b.pop_back();
    assert(!parseLfgQueueStatus(queue.b, &unchangedQueue) && unchangedQueue.secondsQueued == 99);

    Writer proposal;
    proposal.u32(0x01000102); proposal.u8(0); proposal.u32(77); proposal.u32(4);
    proposal.u8(0); proposal.u8(2);
    proposal.u32(2); proposal.u8(1); proposal.u8(0); proposal.u8(0); proposal.u8(1); proposal.u8(1);
    proposal.u32(8); proposal.u8(0); proposal.u8(1); proposal.u8(0); proposal.u8(0); proposal.u8(0);
    LfgProposalUpdate proposalUpdate;
    assert(parseLfgProposalUpdate(proposal.b, &proposalUpdate));
    assert(proposalUpdate.state == 0 && proposalUpdate.proposalId == 77);
    assert(proposalUpdate.completedEncounters == 4 && proposalUpdate.members.size() == 2);
    assert(proposalUpdate.members[0].role == 2 && proposalUpdate.members[0].self);
    assert(proposalUpdate.members[0].answered && proposalUpdate.members[0].accepted);
    for (uint8_t state = 1; state <= 2; ++state) {
        Bytes statePacket = proposal.b;
        statePacket[4] = state;
        LfgProposalUpdate parsedState;
        assert(parseLfgProposalUpdate(statePacket, &parsedState) && parsedState.state == state);
    }
    const uint32_t previousProposalId = proposalUpdate.proposalId;
    proposal.b.pop_back();
    assert(!parseLfgProposalUpdate(proposal.b, &proposalUpdate));
    assert(proposalUpdate.proposalId == previousProposalId && proposalUpdate.members.size() == 2);

    Writer list;
    list.u32(2); list.u8(1); list.u8(0); list.u32(10); list.u32(19);
    list.u32(2); list.u32(1001); list.u32(1002);
    BattlefieldList battlefieldList;
    assert(parseBattlefieldList(list.b, &battlefieldList));
    assert(battlefieldList.battlegroundId == 2 && battlefieldList.registered);
    assert(battlefieldList.minLevel == 10 && battlefieldList.maxLevel == 19);
    assert((battlefieldList.instances == std::vector<uint32_t>{1001, 1002}));
    list.b.pop_back();
    assert(!parseBattlefieldList(list.b, &battlefieldList));
    assert(battlefieldList.instances.size() == 2 && battlefieldList.instances[1] == 1002);
    Writer excessiveList;
    excessiveList.u32(2); excessiveList.u8(0); excessiveList.u8(0);
    excessiveList.u32(10); excessiveList.u32(19); excessiveList.u32(BattlegroundWire::kMaxInstances + 1);
    for (uint32_t i = 0; i <= BattlegroundWire::kMaxInstances; ++i) excessiveList.u32(i);
    assert(!parseBattlefieldList(excessiveList.b, &battlefieldList));
    assert(battlefieldList.instances.size() == 2);

    Writer status;
    status.u32(0); status.u8(0); status.u8(0); status.u32(2); status.u16(0x1F90);
    status.u8(10); status.u8(19); status.u32(5); status.u8(0); status.u32(1);
    status.u32(120000); status.u32(65000);
    BattlefieldStatus battlefieldStatus;
    assert(parseBattlefieldStatus(status.b, &battlefieldStatus));
    assert(battlefieldStatus.battlegroundId == 2 && battlefieldStatus.minLevel == 10);
    assert(battlefieldStatus.maxLevel == 19 && battlefieldStatus.status == 1);
    assert(battlefieldStatus.averageWaitMs == 120000 && battlefieldStatus.timeInQueueMs == 65000);

    Writer noQueue;
    noQueue.u32(0); noQueue.u8(0); noQueue.u8(0); noQueue.u32(2); noQueue.u16(0x1F90);
    noQueue.u8(10); noQueue.u8(19); noQueue.u32(0); noQueue.u8(0); noQueue.u32(0);
    assert(parseBattlefieldStatus(noQueue.b, &battlefieldStatus) && battlefieldStatus.status == 0);

    Writer invitation;
    invitation.u32(1); invitation.u8(0); invitation.u8(0); invitation.u32(3); invitation.u16(0x1F90);
    invitation.u8(20); invitation.u8(29); invitation.u32(7); invitation.u8(0); invitation.u32(2);
    invitation.u32(529); invitation.u32(0); invitation.u32(0); invitation.u32(80000);
    assert(parseBattlefieldStatus(invitation.b, &battlefieldStatus));
    assert(battlefieldStatus.status == 2 && battlefieldStatus.mapId == 529);
    assert(battlefieldStatus.inviteTimeoutMs == 80000);
    invitation.b.pop_back();
    assert(!parseBattlefieldStatus(invitation.b, &battlefieldStatus));

    Writer inProgress;
    inProgress.u32(1); inProgress.u8(0); inProgress.u8(0); inProgress.u32(3); inProgress.u16(0x1F90);
    inProgress.u8(20); inProgress.u8(29); inProgress.u32(7); inProgress.u8(0); inProgress.u32(3);
    inProgress.u32(529); inProgress.u32(0); inProgress.u32(0); inProgress.u32(0);
    assert(parseBattlefieldStatus(inProgress.b, &battlefieldStatus));
    assert(battlefieldStatus.status == 3 && battlefieldStatus.mapId == 529);

    Writer waitingToLeave;
    waitingToLeave.u32(1); waitingToLeave.u8(0); waitingToLeave.u8(0); waitingToLeave.u32(3);
    waitingToLeave.u16(0x1F90); waitingToLeave.u8(20); waitingToLeave.u8(29);
    waitingToLeave.u32(7); waitingToLeave.u8(0); waitingToLeave.u32(4);
    assert(parseBattlefieldStatus(waitingToLeave.b, &battlefieldStatus));
    assert(battlefieldStatus.status == 4);

    return 0;
}
