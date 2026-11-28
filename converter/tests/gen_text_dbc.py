"""Synthetic DBCs (1.12 layouts) for w3dconv --texts-only: FactionTemplate.dbc + Faction.dbc from a factions.txt
(the round trip -> factions.txt, stage 5.12), and a small Spell.dbc + SkillLineAbility.dbc with a trainer's teaching
spell (spells.txt names the teaching spell after the spell it teaches, stage 5.13b).
  gen_text_dbc.py factions.txt outdir [locale]
locale "esES" / "esMX" fills the matching Spanish DBC columns; the English ones stay."""
import struct, sys, os

src, out = sys.argv[1], sys.argv[2]
locale = sys.argv[3] if len(sys.argv) > 3 else "enUS"
locale_offset = 7 if locale == "esMX" else 6
T, F = [], []
for line in open(src):
    c = line.rstrip("\n").split("\t")
    if c[0] == "T": T.append([int(x) for x in c[1:15]])
    elif c[0] == "F": F.append(c[1:])

def dbc(fields, rows, strings):
    recs = b"".join(struct.pack("<" + "".join("f" if isinstance(v, float) else "i" if v < 0 else "I" for v in r), *r) for r in rows)
    return b"WDBC" + struct.pack("<IIII", len(rows), fields, fields * 4, len(strings)) + recs + strings

os.makedirs(os.path.join(out, "DBFilesClient"), exist_ok=True)
open(os.path.join(out, "DBFilesClient", "FactionTemplate.dbc"), "wb").write(dbc(14, T, b"\0"))
strings = b"\0"
rows = []
for f in F:
    vals = [int(x) for x in f[:18]]
    name = f[18].encode() if len(f) > 18 else b""
    off = len(strings)
    strings += name + b"\0"
    # 37 fields: 0-17 as in factions.txt, 18 parent, 19-26 names (enUS first), 27 flags, 28-35 descriptions, 36 flags
    row = vals + [0] + [off] + [0] * 7 + [0] + [0] * 8 + [0]
    if locale in ("esES", "esMX") and name:
        es = b"ES: " + name + b"\0"
        row[19 + locale_offset] = len(strings)
        strings += es
    rows.append(row)
open(os.path.join(out, "DBFilesClient", "Faction.dbc"), "wb").write(dbc(37, rows, strings))
print(f"{len(T)} templates, {len(F)} factions")

# Spell.dbc: WotLK 3.3.5a (234 fields), name 136, rank 153, Effect 71-73, EffectTriggerSpell 116-118
strings = b"\0"
def sref(t):
    global strings
    off = len(strings); strings += t.encode() + b"\0"; return off
spells = []
spell_text = {}   # 7.14: English texts to copy into the esES columns of the synthetic DBC
def spell(i, name, rank, effect=0, trigger=0, attr=0, targets=0, rng=0, implA=0, implB=0, radius=0, rec=0, cat=0, catRec=0, desc='', tip='', base=0, die=0, dur=0, cast=0, dmg=0, attr2=0, eqClass=-1, eqSub=0, eqInv=0, itemType=0, reagent=0):
    r = [0] * 234
    r[0] = i; r[136] = sref(name); r[153] = sref(rank) if rank else 0
    spell_text[i] = (name, rank, desc, tip)
    r[71] = effect; r[116] = trigger; r[4] = attr
    r[28] = cast                                                   # 6.64: CastingTimeIndex
    r[6] = attr2                                                   # AttributesExB
    r[68] = eqClass & 0xFFFFFFFF; r[69] = eqSub; r[70] = eqInv; r[107] = itemType
    r[52] = reagent; r[60] = 1 if reagent else 0                   # 6.90
    r[16] = targets; r[46] = rng; r[86] = implA; r[89] = implB; r[92] = radius
    r[29] = rec; r[1] = cat; r[30] = catRec                       # UI stage 12
    r[170] = sref(desc) if desc else 0; r[187] = sref(tip) if tip else 0   # 6.20: Description, AuraDescription
    r[80] = base & 0xFFFFFFFF; r[74] = die; r[40] = dur            # BasePoints, DieSides, DurationIndex
    spells.append(r)
spell(78, "Heroic Strike", "Rank 1", desc="A strike that increases melee damage by $s1.", base=10, die=1)
spell(284, "Heroic Strike", "Rank 2")
spell(6673, "Battle Shout", "Rank 1", desc="Increases attack power of party members within $a1 yards by $s1 for $d.", base=14, die=1, radius=13, dur=21)
spell(7380, "Heroic Strike", "Rank 2", effect=36, trigger=284)   # the trainer's spell teaching rank 2
spell(9999, "Some NPC Spell", "")                               # not learnable: filtered out
spell(1127, "Well Fed", "", effect=6, tip="Well Fed for $d.", dur=5)                           # an aura (food buff): named for the aura bar
spell(9998, "Passive Aura", "", effect=6, attr=0x40)            # passive: not on the aura bar
# UI stage 10: ground spells - Blizzard by its Targets mask, a bomb by its implicit target (28), a self-centred nova
# (range "self") is not one, nor an ordinary bolt
spell(10, "Blizzard", "Rank 1", effect=27, targets=0x40, rng=4, implA=28, radius=13)
spell(4064, "Rough Copper Bomb", "", effect=2, rng=5, implA=16, radius=8)
spell(122, "Frost Nova", "Rank 1", effect=2, rng=1, implA=22, radius=13)
spell(116, "Frostbolt", "Rank 1", effect=2, rng=4, implA=6)
# 5.48: no unit target - Thunder Clap hits the enemies around the caster (implicit 22: the source, 15: enemies there);
# the bolt above needs one (6)
spell(6343, "Thunder Clap", "Rank 1", effect=2, implA=22, implB=15)
# UI stage 12: cooldowns - Charge 15 s, a potion's spell (category 4, 2 min), an "on event" one (Stealth)
spell(100, "Charge", "Rank 1", effect=2, rec=15000)
spell(439, "Healing Potion", "", effect=10, cat=4, catRec=120000)
spell(1784, "Stealth", "Rank 1", effect=2, attr=0x02000000, rec=10000)
spell(133, "Fireball", "Rank 1", effect=2, rng=4, implA=6, cast=4, dmg=1)     # 6.64: 3.5 s cast
spell(2060, "Instant Thing", "", effect=2, rng=4, implA=6, cast=1)     # SpellCastTimes row 1 = 0 ms: no @cast line
# 6.87: auto-attack - a melee ability at the enemy (starts it), one that stops it (Gouge), a hunter's shot and Auto Shot
# (ranged), an NPC's Shoot (ranged, not learnable), Thunder Clap (melee class but around the caster: does not start it)
spell(1752, "Sinister Strike", "Rank 1", effect=2, implA=6, dmg=2)
spell(1776, "Gouge", "Rank 1", effect=2, implA=6, dmg=2, attr=0x100000)
spell(3044, "Arcane Shot", "Rank 1", effect=2, implA=6, dmg=3, attr=0x2, rng=35)
spell(75, "Auto Shot", "", effect=2, implA=6, dmg=3, attr=0x2, attr2=0x20)
spell(6660, "Shoot", "", effect=2, implA=6, dmg=3, attr=0x2)
spells[[r[0] for r in spells].index(6343)][164] = 2
# 6.90: recipes - an enchant for boots (armour class 4, inventory type 8 = feet) and a plain item (no requirement)
spell(7863, "Enchant Boots - Minor Stamina", "", effect=53, eqClass=4, eqInv=1 << 8, reagent=10940)
spell(2657, "Smelt Copper", "", effect=24, itemType=2840, reagent=2770)
# 7.16: an item used on another item - Shiny Bauble's spell: Targets 0x10 (an item), only a fishing pole (weapon class 2,
# subclass 20) and SPELL_ATTR_HELD_ITEM_ONLY (0x200: the original client takes the item from the main hand)
spell(8087, "Shiny Bauble", "", effect=6, targets=0x10, attr=0x200, eqClass=2, eqSub=1 << 20)
# ... and the older shape: Targets left 0, the main-hand attribute and the item class are what identify it (a weapon oil)
spell(2803, "Weapon Oil", "", effect=54, attr=0x200, eqClass=2, eqSub=1 << 7)
# Fishing also names the main hand, but it summons a bobber (not an enchant): it must NOT become an item-on-item spell
spell(7620, "Fishing", "", effect=76, attr=0x200, eqClass=2, eqSub=1 << 20)
spell(12345, "Test Mount", "", effect=6)
spells[-1][95] = 78   # EffectApplyAuraName: SPELL_AURA_MOUNTED
if locale in ("esES", "esMX"):
    for r in spells:
        name, rank, desc, tip = spell_text.get(r[0], ("", "", "", ""))
        if name: r[136 + locale_offset] = sref("ES: " + name)
        if rank: r[153 + locale_offset] = sref("ES: " + rank)
        if desc: r[170 + locale_offset] = sref("ES: " + desc)
        if tip: r[187 + locale_offset] = sref("ES: " + tip)
open(os.path.join(out, "DBFilesClient", "SpellCastTimes.dbc"), "wb").write(dbc(4, [[1, 0, 0, 0], [4, 3500, 0, 0]], b"\0"))
open(os.path.join(out, "DBFilesClient", "Spell.dbc"), "wb").write(dbc(234, spells, strings))
# 7.16: item enchantment names for the item cards (SpellItemEnchantment.dbc, 30 fields, name columns 14..29).
# Shiny Bauble applies enchant 263, whose display name is "Fishing Lure +25".
_se = b"\0"
def _se_s(t):
    global _se
    off = len(_se); _se += t.encode() + b"\0"; return off
_se_row = [0] * 30
_se_row[0] = 263; _se_row[1] = 3; _se_row[10] = 8082; _se_row[14] = _se_s("Fishing Lure +25")
open(os.path.join(out, "DBFilesClient", "SpellItemEnchantment.dbc"), "wb").write(dbc(30, [_se_row], _se))
open(os.path.join(out, "DBFilesClient", "SpellDuration.dbc"), "wb").write(dbc(4, [[21, 120000, 0, 120000], [5, 15000, 0, 15000]], b"\0"))
open(os.path.join(out, "DBFilesClient", "SpellRange.dbc"), "wb").write(
    dbc(4, [[1, 0.0, 0, 0.0], [4, 0.0, 0, 30.0], [5, 0.0, 0, 15.0], [35, 8.0, 0, 35.0]], b"\0"))
open(os.path.join(out, "DBFilesClient", "SpellRadius.dbc"), "wb").write(dbc(4, [[13, 10.0, 0.0, 10.0], [8, 5.0, 0.0, 5.0]], b"\0"))
# 6.19: SkillLine.dbc (ID, Category, Costs, DisplayName[16], flags, Description[16], flags, Icon = 38 fields): Swords (weapon), Mining
# (profession) with a description, Common (language), and one row with no name that must be skipped
_sk = b"\0"
def _s(t):
    global _sk
    o = len(_sk); _sk += t.encode() + b"\0"; return o
_rows = []
for _id, _cat, _name, _desc in ((43, 6, "Swords", ""), (186, 11, "Mining", "Ore\tand\nrock"), (98, 10, "Language: Common", ""), (77, 12, "", "")):
    _row = [_id, _cat, 0] + [_s(_name) if _name else 0] + [0] * 15 + [0xFF] + [_s(_desc) if _desc else 0] + [0] * 15 + [0xFF, 1]
    if locale in ("esES", "esMX"):
        if _name: _row[3 + locale_offset] = _s("ES: " + _name)
        if _desc: _row[20 + locale_offset] = _s("ES: " + _desc)
    _rows.append(_row)
open(os.path.join(out, "DBFilesClient", "SkillLine.dbc"), "wb").write(dbc(38, _rows, _sk))
# SkillLineAbility: 12 fields (1.12; recipes.txt reads MinSkillLineRank 7, trivial high 10 / low 11)
open(os.path.join(out, "DBFilesClient", "SkillLineAbility.dbc"), "wb").write(
    dbc(12, [r + [0] * 9 for r in [[1, 26, 78], [2, 26, 284], [3, 26, 6673], [4, 38, 1752], [5, 38, 1776], [6, 51, 3044], [7, 51, 75], [8, 186, 7863], [9, 186, 2657], [10, 26, 12345]]], b"\0"))

# CurrencyTypes.dbc: ID, ItemID, CategoryID, Name[16], InventoryIcon[16].
_currency_strings = b"\0"
def _currency_s(t):
    global _currency_strings
    off = len(_currency_strings)
    _currency_strings += t.encode() + b"\0"
    return off
_currency = [22, 49426, 2] + [_currency_s("Emblem of Triumph")] + [0] * 15 + \
            [_currency_s("Interface\\Icons\\INV_Misc_Token_ArgentDawn3")] + [0] * 15
if locale in ("esES", "esMX"):
    _currency[3 + locale_offset] = _currency_s("Emblema de triunfo")
open(os.path.join(out, "DBFilesClient", "CurrencyTypes.dbc"), "wb").write(dbc(35, [_currency], _currency_strings))

# UI activities: localized labels and the WotLK 3.3.5a columns consumed by texts.cpp.
_ach = b"\0"
def _ach_s(t):
    global _ach
    o = len(_ach); _ach += t.encode() + b"\0"; return o
_categories = [[0] * 20, [0] * 20]
_categories[1][0], _categories[1][1], _categories[1][2] = 92, -1, _ach_s("General")
if locale in ("esES", "esMX"): _categories[1][2 + locale_offset] = _ach_s("General ES")
_achievement = [0] * 62
_achievement[0], _achievement[38], _achievement[39], _achievement[42] = 6, 92, 10, 134
_achievement[4], _achievement[21] = _ach_s("Level 10"), _ach_s("Reach level 10")
if locale in ("esES", "esMX"):
    _achievement[4 + locale_offset], _achievement[21 + locale_offset] = _ach_s("Nivel 10"), _ach_s("Alcanza nivel 10")
_criterion = [0] * 30
_criterion[0], _criterion[1], _criterion[4], _criterion[9] = 7001, 6, 10, _ach_s("Reach level 10")
if locale in ("esES", "esMX"): _criterion[9 + locale_offset] = _ach_s("Alcanza nivel 10")
open(os.path.join(out, "DBFilesClient", "Achievement_Category.dbc"), "wb").write(dbc(20, _categories, _ach))
open(os.path.join(out, "DBFilesClient", "Achievement.dbc"), "wb").write(dbc(62, [_achievement], _ach))
open(os.path.join(out, "DBFilesClient", "Achievement_Criteria.dbc"), "wb").write(dbc(30, [_criterion], _ach))

_lfg = b"\0"
def _lfg_s(t):
    global _lfg
    o = len(_lfg); _lfg += t.encode() + b"\0"; return o
_dungeon = [0] * 49
_dungeon[0], _dungeon[1], _dungeon[18], _dungeon[19], _dungeon[23], _dungeon[26] = 258, _lfg_s("Loch Modan"), 70, 72, 576, 1
_dungeon[20], _dungeon[21], _dungeon[22], _dungeon[24], _dungeon[25] = 71, 70, 72, 2, 0x1234
if locale in ("esES", "esMX"): _dungeon[1 + locale_offset] = _lfg_s("El Nexo")
_random_dungeon = [0] * 49
_random_dungeon[0], _random_dungeon[1], _random_dungeon[18], _random_dungeon[19], _random_dungeon[23], _random_dungeon[26] = \
    259, _lfg_s("Random Dungeon"), 15, 80, 0, 3
_zone_dungeon = [0] * 49
_zone_dungeon[0], _zone_dungeon[1], _zone_dungeon[18], _zone_dungeon[19], _zone_dungeon[23], _zone_dungeon[26] = \
    260, _lfg_s("Elwynn Forest"), 1, 14, 0, 4
open(os.path.join(out, "DBFilesClient", "LFGDungeons.dbc"), "wb").write(
    dbc(49, [_dungeon, _random_dungeon, _zone_dungeon], _lfg))

_map = b"\0"
def _map_s(t):
    global _map
    o = len(_map); _map += t.encode() + b"\0"; return o
_map_row = [0] * 66
_map_row[0], _map_row[2], _map_row[5] = 576, 1, _map_s("The Nexus")
if locale in ("esES", "esMX"): _map_row[5 + locale_offset] = _map_s("El Nexo")
_world_map = [0] * 66
_world_map[0], _world_map[2], _world_map[5] = 0, 0, _map_s("Azeroth")
open(os.path.join(out, "DBFilesClient", "Map.dbc"), "wb").write(dbc(66, [_map_row, _world_map], _map))

_bg = b"\0"
def _bg_s(t):
    global _bg
    o = len(_bg); _bg += t.encode() + b"\0"; return o
_battlegrounds = []
for _id, _map_id, _name, _min, _max in [
    (1, 30, "Alterac Valley", 51, 60), (2, 489, "Warsong Gulch", 10, 19),
    (3, 529, "Arathi Basin", 20, 29), (7, 566, "Eye of the Storm", 61, 69),
    (9, 607, "Strand of the Ancients", 71, 79), (30, 628, "Isle of Conquest", 80, 80),
]:
    _row = [0] * 32
    _row[0], _row[1], _row[11] = _id, _map_id, _bg_s(_name)
    _row[30], _row[31] = _min, _max
    _battlegrounds.append(_row)
if locale in ("esES", "esMX"): _battlegrounds[0][11 + locale_offset] = _bg_s("Valle de Alterac")
open(os.path.join(out, "DBFilesClient", "BattlemasterList.dbc"), "wb").write(dbc(32, _battlegrounds, _bg))
