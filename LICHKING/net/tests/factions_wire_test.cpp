#include "../game.hpp"

#include <cassert>

int main() {
    using namespace w3n;

    GameSession game;
    FactionInfo faction;
    faction.id = 42;
    faction.repIndex = 3;
    faction.base[0] = -3500;
    faction.repFlags[0] = FactionStateFlag::PeaceForced;
    game.factions.add(faction);

    assert(!game.atWarWith(faction));
    FactionInfo hostileStart = faction;
    hostileStart.repFlags[0] = 0;
    assert(game.atWarWith(hostileStart));

    Writer initialize;
    initialize.u32(4);
    for (uint32_t i = 0; i < 4; ++i) {
        initialize.u8(i == 3 ? FactionStateFlag::Visible : 0);
        initialize.u32(0);
    }
    assert(game.handle(0x122, initialize.b, 100));

    Writer update;
    update.f32(0.0f);  // WotLK RAF bonus
    update.u8(1);      // showVisual
    update.u32(1);     // one reputation entry
    update.u32(3);     // ReputationListID
    update.u32(500);   // reputation earned over the DBC base
    assert(game.handle(0x124, update.b, 200));
    assert(game.rep.list[3].known);
    assert(game.rep.list[3].standing == 500);
    assert(game.standing(faction) == Rank::Unfriendly);

    WorldObject npc;
    npc.guid = 7;
    npc.type = ObjType::Unit;
    npc.hasPos = true;
    npc.fields.resize(UF::UNIT_NPC_FLAGS + 1);
    npc.fields[UF::UNIT_HEALTH] = 1;
    npc.fields[UF::UNIT_NPC_FLAGS] = 1;
    assert(game.reactionOf(npc) == Rank::Hostile);
    assert(game.hostileToPlayer(npc));
    assert(game.canAttack(npc));
    assert(game.enemyLike(npc));
}
