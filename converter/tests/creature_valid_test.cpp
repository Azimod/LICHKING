// creature_valid_test — 6.35: w3d_creature_valid accepts every CMDL the converter writes and refuses a damaged one.
//   creature_valid_test <pack.w3dp>...
#include "w3d_format.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

static const W3dEntry* findEntry(const std::vector<uint8_t>& pack, const W3dPackHeader& h, uint32_t type, uint32_t id) {
    if ((uint64_t)h.indexOffset + (uint64_t)h.entryCount * sizeof(W3dEntry) > pack.size()) return nullptr;
    const W3dEntry* entries = (const W3dEntry*)(pack.data() + h.indexOffset);
    for (uint32_t i = 0; i < h.entryCount; ++i)
        if (entries[i].type == type && entries[i].id == id) return &entries[i];
    return nullptr;
}

int main(int argc, char** argv) {
    int models = 0, bad = 0, refusedDamaged = 0;
    for (int a = 1; a < argc; ++a) {
        std::ifstream f(argv[a], std::ios::binary);
        std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
        if (b.size() < sizeof(W3dPackHeader)) continue;
        W3dPackHeader ph;
        std::memcpy(&ph, b.data(), sizeof ph);
        if ((uint64_t)ph.indexOffset + (uint64_t)ph.entryCount * sizeof(W3dEntry) > b.size()) { ++bad; continue; }
        const W3dEntry* e = (const W3dEntry*)(b.data() + ph.indexOffset);
        for (uint32_t i = 0; i < ph.entryCount; ++i) {
            if (e[i].type != W3D_ENTRY_CREATURE) continue;
            std::vector<uint8_t> blob(b.begin() + e[i].offset, b.begin() + e[i].offset + e[i].size);
            ++models;
            if (!w3d_creature_valid(blob.data(), (uint32_t)blob.size())) { ++bad; std::printf("refused: entry %08x\n", e[i].id); continue; }
            const W3dCreatureHeader* h = (const W3dCreatureHeader*)blob.data();
            if (h->paletteCount) {   // a damaged palette: 25 bones
                W3dBonePalette* p = (W3dBonePalette*)(blob.data() + h->offPalettes);
                p[0].count = W3D_PALETTE_BONES + 1;
                refusedDamaged += !w3d_creature_valid(blob.data(), (uint32_t)blob.size());
                p[0].count = 0xFFFF;
                refusedDamaged += !w3d_creature_valid(blob.data(), (uint32_t)blob.size());
                refusedDamaged -= 1;   // (two checks per model count once)
            }
        }

        const W3dEntry* displayEntry = findEntry(b, ph, W3D_ENTRY_DISPLAY, 1003);
        if (!displayEntry) continue;  // packs without the synthetic humanoid fixture
        if ((uint64_t)displayEntry->offset + displayEntry->size > b.size() || displayEntry->size < sizeof(W3dDisplay)) {
            ++bad;
            continue;
        }
        const W3dDisplay* display = (const W3dDisplay*)(b.data() + displayEntry->offset);
        const W3dEntry* modelEntry = findEntry(b, ph, W3D_ENTRY_CREATURE, display->modelId);
        const W3dEntry* bodyEntry = display->tex[3] ? findEntry(b, ph, W3D_ENTRY_TEXTURE, display->tex[3]) : nullptr;
        bool hasScalp = false, hasBaldScalp = false, hasAlphaKey = false, bakeOpaque = false, validModel = false;
        bool validDisplay = display->geosetCount > 0 && display->geosetCount <= W3D_DISPLAY_GEOSETS && bodyEntry &&
                            modelEntry && (uint64_t)modelEntry->offset + modelEntry->size <= b.size();
        if (validDisplay && bodyEntry->size >= sizeof(W3dTexHeader)) {
            W3dTexHeader tex{};
            std::memcpy(&tex, b.data() + bodyEntry->offset, sizeof tex);
            bakeOpaque = (tex.flags & W3D_TEXF_HAS_ALPHA) == 0;
            validDisplay = bakeOpaque;  // synthetic baked skin is opaque
        } else {
            validDisplay = false;
        }
        if (validDisplay) {
            std::vector<uint8_t> model(b.begin() + modelEntry->offset, b.begin() + modelEntry->offset + modelEntry->size);
            if (!(validModel = w3d_creature_valid(model.data(), (uint32_t)model.size()))) {
                validDisplay = false;
            } else {
                const W3dCreatureHeader* mh = (const W3dCreatureHeader*)model.data();
                const W3dSkinSubmesh* submeshes = (const W3dSkinSubmesh*)(model.data() + mh->offSubmeshes);
                for (uint16_t i = 0; i < display->geosetCount; ++i) {
                    hasScalp |= display->geosets[i] == 5;
                    hasBaldScalp |= display->geosets[i] == 1;
                    for (uint32_t j = 0; j < mh->submeshCount; ++j)
                        if (submeshes[j].geoset == display->geosets[i] && submeshes[j].blend == W3D_BLEND_ALPHAKEY)
                            hasAlphaKey = true;
                }
            }
        }
        validDisplay = validDisplay && hasScalp && !hasBaldScalp && hasAlphaKey;
        if (!validDisplay) {
            ++bad;
            std::printf("FAIL humanoid display: geosets=%u scalp=%d bald=%d body=%u opaque=%d model=%u valid=%d alphaKey=%d\n",
                        display->geosetCount, hasScalp, hasBaldScalp, display->tex[3], bakeOpaque,
                        display->modelId, validModel, hasAlphaKey);
        }
    }
    const bool ok = models > 0 && bad == 0 && refusedDamaged == models;
    std::printf("creature models: %d, refused %d; damaged palettes refused in %d\nCREATURE VALID: %s\n", models, bad, refusedDamaged, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
