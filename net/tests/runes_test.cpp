#include "../game.hpp"

#include <cassert>

int main() {
    w3n::GameSession game;
    w3n::Writer resync;
    resync.u32(6);
    for (uint8_t i = 0; i < 6; ++i) {
        resync.u8(i % 4);
        resync.u8((uint8_t)(i * 40));
    }
    assert(game.handle(0x487, resync.b, 100));
    for (size_t i = 0; i < game.runes.size(); ++i) {
        assert(game.runes[i].seen);
        assert(game.runes[i].type == i % 4);
        assert(game.runes[i].progress == i * 40);
    }

    w3n::Writer convert;
    convert.u8(2);
    convert.u8(3);
    assert(game.handle(0x486, convert.b, 200));
    assert(game.runes[2].type == 3);

    w3n::Writer talents;
    talents.u8(0); talents.u32(0); talents.u8(2); talents.u8(1);
    for (int i = 0; i < 2; ++i) { talents.u8(0); talents.u8(0); }
    assert(game.handle(0x4C0, talents.b, 350));
    assert(game.activeTalentGroup() == 1 && game.talentGroupCount() == 2);
    std::vector<uint16_t> outOps;
    game.tap = [&](uint32_t, int dir, uint16_t op, const w3n::Bytes&) { if (dir == 1) outOps.push_back(op); };
    assert(game.setActiveTalentGroup(0, 360));
    assert(outOps.size() == 1 && outOps[0] == 0x4C1);

    w3n::Writer combo;
    combo.u64(0x1234);
    combo.u8(4);
    assert(game.handle(0x39D, combo.b, 370));
    assert(game.comboTarget == 0x1234 && game.comboPoints == 4);

    w3n::Writer power;
    power.u32(0x15);
    assert(game.handle(0x488, power.b, 300));
    assert(game.runePowerMask == 0x15 && game.runePowerMs == 300);

    w3n::Writer malformed;
    malformed.u32(7);
    assert(game.handle(0x487, malformed.b, 400));
    assert(game.runes[2].type == 3);
}
