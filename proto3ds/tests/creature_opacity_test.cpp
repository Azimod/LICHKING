#include "../source/creature_view.hpp"
#include "../../net/objects.hpp"

#include <cmath>
#include <cstdio>

int main() {
    const uint32_t trainerFlags = 0x20 | 0x40;  // class + profession trainer
    const bool trainerIsSpirit = w3n::UF::unitHasSpiritNpcFlags(trainerFlags);
    const bool healerIsSpirit = w3n::UF::unitHasSpiritNpcFlags(w3n::UF::UNIT_NPC_FLAG_SPIRIT_HEALER);
    const bool guideIsSpirit = w3n::UF::unitHasSpiritNpcFlags(w3n::UF::UNIT_NPC_FLAG_SPIRIT_GUIDE);
    const float trainerOpacity = creatureFinalOpacity(1.0f, trainerIsSpirit);
    const float spiritOpacity = creatureFinalOpacity(1.0f, healerIsSpirit || guideIsSpirit);
    const bool ok = !trainerIsSpirit && healerIsSpirit && guideIsSpirit && trainerOpacity == 1.0f &&
                    std::fabs(spiritOpacity - 0.5f) < 1e-6f &&
                    std::fabs(creatureFinalOpacity(0.25f, true) - 0.25f) < 1e-6f;
    std::printf("CREATURE OPACITY: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
