#pragma once

// Not a game function: library Alpha 4, RockPatch 1.07 to 1.07b (series
// RP-4; docs/LIBRARIES.md), what the series added to Alpha 3's changes
// (src/library/alpha3.h, which it kept but for [SpecialColors]). Written
// from RockPatch's own 1.07 help pages (feat.htm lists the version of each
// change).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AnimTypeClass;
class CCINIClass;
class CellClass;
class ConvertClass;
class HouseClass;
class INIClass;
class RadSiteClass;
class SuperClass;
class SuperWeaponTypeClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;
struct ColorStruct;

namespace Library {
namespace Alpha4 {

// The superweapon keys of 1.07, read at the end of
// SuperWeaponTypeClass::LoadFromINI and kept by the type's ID:
//
// - Type=Money (any case; moneysw.htm): a clone that gives its owner
//   Money= credits ("default is none": 0) when fired. Its Type= is not
//   gamemd's, so the type's kind stays none (-1), as Alpha 1's to 3's
//   clones.
// - Type=SpySat (any case; feat.htm, "a new RA1-like superweapon that
//   reveals the map"): a clone that uncovers the whole map for its owner
//   when fired, as gamemd's spy satellite uplink does when it comes
//   online (MapClass::Reveal), without its sound. Modelled: the help
//   names no sound or line.
// - AutoFire=yes (any superweapon; tags_swtypes.htm, "only senseful with
//   non-target SWs like Money or SpySat"): the weapon fires itself once
//   charged (Auto_Fire). Modelled: at the owner's base centre
//   (HouseClass::GetBaseCenter), through HouseClass::Fire_SW as the AI
//   fires, so every house's copy of the game fires it on the same frame.
//
// Another Type= (gamemd's kinds or another library's) on a later read
// ends the clone; a key not given keeps its value.
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);

// ParaDropUnits= (vehicle types) and ParaDropUnitsNum= (their numbers) on
// Alpha 1's Type=NewParaDrop clones (1.07, pdrops.htm: "YES, you can even
// have UnitTypes and InfantryTypes in one paradrop at the same time"),
// read with the other keys above; as ParaDropInf=, a name that makes no
// type is passed over and an empty piece ends the list.
//
// Drop_Units: after the clone's infantry planes, one plane (the clone's
// ParaDropPlane=) for each listed vehicle type that has an index,
// carrying its number of them (Reinforcements::Create_Paradrop with
// vehicles, Dropping_Units); lists of unequal length drop none, as the
// infantry lists. The planes drop the vehicles as gamemd's paradrop drops
// infantry (AircraftClass::Drop_Paratrooper; the help: ships dropped over
// land fall "beneath the next coast", not modelled apart).
void Drop_Units(HouseClass * house, int plane, CellClass * target, SuperWeaponTypeClass const * type);
// In Reinforcements::Create_Paradrop, for each plane put down: while
// Drop_Units sends its planes, `count` vehicles of type `kind` (an index
// of UnitTypeClass::Array) are made and put aboard an aircraft (as the
// infantry are: made, taken off the map, added as passengers; a count of
// 0 none), and true is answered, so gamemd's infantry passengers are not
// made. False otherwise.
bool Board_Units(TechnoClass * plane, HouseClass * house, int kind, int count);

// Whether a superweapon is a 1.07 clone (series 4 or later), and which.
bool Is_Clone(SuperWeaponTypeClass const * type);
bool Is_Money_Clone(SuperWeaponTypeClass const * type);
bool Is_Spy_Sat_Clone(SuperWeaponTypeClass const * type);
// A Money clone's Money=, 0 for another type.
int Money(SuperWeaponTypeClass const * type);
// Whether a superweapon has AutoFire=yes (series 4 or later).
bool Auto_Fires(SuperWeaponTypeClass const * type);

// For each of a house's superweapons every frame, after its charge is
// advanced (HouseClass::AI): an AutoFire weapon that is present, ready and
// not on hold is fired (HouseClass::Fire_SW, its index in the house's
// list) at the base centre. Answers whether it fired.
bool Auto_Fire(HouseClass * house, SuperClass * super);

// An animation's Palette= (1.07, tags_anims.htm: "Palette=test would
// load test.pal for the animation"), read from the art INI at the end of
// AnimTypeClass::LoadFromINI and kept by the animation's ID (a later read
// without the key keeps it). Anim_Palette: the drawer for an animation
// drawn with the animation palette (AnimClass::Draw's last case, ANIM.PAL
// or with AltPalette the first colour scheme's): the named file (on disk
// or in a mix) made a drawer as gamemd makes ANIM.PAL's (six-bit colours
// scaled, 0x35 shades, to the temperate palette on the primary surface),
// read when first asked and kept until Reset; null without the key, when
// the file cannot be read or outside series 4. Modelled: the key wins
// over AltPalette; animations drawn with a house's, a cell's or the
// veins' colours keep them.
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
ConvertClass * Anim_Palette(AnimTypeClass const * type);

// [General] DisableLoadScreenText=yes (1.07, tags_general.htm: "turn off
// the texts on Skirmish loadscreens"), read from the rules after
// RulesClass::Read_General (a later read without the key keeps it).
// Answers it for the series. Modelled: every text gamemd draws on a
// skirmish (not campaign) load screen is left out: the country's name,
// its unit, its briefing and "Loading".
void Read_General(CCINIClass * ini);
bool Load_Screen_Text_Disabled();

// Per-weapon radiation (1.07, radiation.htm: "All the tags of the
// [Radiation] section are available per-weapon", whose values "also define
// the defaults"): RadDurationMultiple, RadApplicationDelay, RadLevelMax,
// RadLevelDelay, RadLightDelay, RadLevelFactor, RadLightFactor,
// RadTintFactor, RadColor and RadSiteWarhead on a weapon, and UseRadColor
// (specialcolors.htm), read at the end of WeaponTypeClass::LoadFromINI and
// kept by the weapon's ID (a key not given keeps its value; one never
// given follows [Radiation] as it is when used). RadColor takes three
// numbers as the rules' Read3Bytes does.
//
// Modelled (the help names the keys only):
// - A weapon giving any of the ten radiation keys makes radiation of its
//   own kind. Apply_Radiation, in BulletClass::Detonate in place of
//   ApplyRadiationToCell: a site of the same kind (or, for a weapon
//   without the keys, a plain site) on the base cell takes the amount
//   (RadSiteClass::Add), else a site is made for it as gamemd makes one
//   (the cell keeps the site it holds; a cell holding none holds the new
//   one). False, and gamemd's code, while no kind is involved.
// - A site of a kind runs gamemd's site code with the kind's values in
//   [Radiation]'s place: Enter_Rad_Site and Leave_Rad_Site around each
//   RadSiteClass function that reads them swap the rules' ten values for
//   the kind's and back (nested calls keep the first swap).
// - Forget_Rad_Site, in ~RadSiteClass: a site's kind is forgotten; when
//   a site of a kind (or a plain site beside one) goes, the cell keeps the
//   other site it holds, or holds the other site on that base cell in
//   place of the one going (the answer; null: gamemd's clearing).
// - Damage: what a site of a kind left on a cell (its share there less
//   the RadLevelDelay steps taken off since it was set going) is the
//   kind's. Irradiate, after gamemd's radiation step in
//   FootClass::Update: for each kind, every RadApplicationDelay frames
//   of the kind, a techno on such a cell (on the ground, on the map, not
//   ImmuneToRadiation) takes the kind's level there (at most its
//   RadLevelMax) times its RadLevelFactor from its RadSiteWarhead, no
//   distance, no attacker, as gamemd's step does; true when it was hit.
//   Plain_Rad_Level: gamemd's step takes the rest of the cell's level
//   (the given level while there are no sites of a kind).
// - A saved game's sites load as plain radiation (the library saves
//   nothing).
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
bool Apply_Radiation(CellStruct const & cell, int spread, WeaponTypeClass const * weapon);
void Enter_Rad_Site(RadSiteClass const * site);
void Leave_Rad_Site();
RadSiteClass * Forget_Rad_Site(RadSiteClass const * site);
int Plain_Rad_Level(CellStruct const & cell, int level);
bool Irradiate(TechnoClass * techno);
// UseRadColor=yes (series 4): the weapon's RadColor (else [Radiation]'s)
// for its RadBeam or its RadEruption's beams, true. False otherwise.
bool Rad_Color(WeaponTypeClass const * weapon, ColorStruct * color);
// The ID of the weapon whose kind a site is (null: plain radiation).
char const * Rad_Site_Kind(RadSiteClass const * site);
// [Warhead] EMEffect=yes (1.07, tags_whs.htm: "This logic has been
// restored from Tiberian Sun"). Pulse, in BulletClass::Detonate in place
// of the damage: in series 4 an EMEffect warhead's blast makes gamemd's
// own EMPulseClass (Tiberian Sun's, kept in YR with nothing making one)
// on the blast's cell, the warhead's CellSpread (truncated) its spread in
// cells, the blast's damage (the weapon's Damage with the bullet's
// multipliers) its duration in frames and the firer its generator: true,
// and no damage is dealt (ModEnc on Tiberian Sun: the Damage is the
// duration). The pulse does what gamemd's code does (aircraft on the
// ground within reach crash; buildings are disabled; on each other cell
// a vehicle or soldier with a locomotor, not a visceroid, stops, locked
// for the duration, with EMPulseSparkles); LogicClass ends it. Modelled:
// gamemd's pulse takes soldiers too (Tiberian Sun's documented "infantry
// immune unless Cyborg" is not applied); the explosion animation is
// gamemd's (a random entry of the warhead's AnimList).
bool Pulse(WarheadTypeClass const * warhead, CoordStruct const & coords, int damage, TechnoClass * firer);

// [Warhead] CellSpread up to 100 (1.07, tags_whs.htm: "Limit increased
// from 11 to 100"; Alpha 1's 11 is gamemd's, whose ring table ends
// there). Spread_Cells, in MapClass::DamageArea for its ring of cells
// (CellSpread + 0.99, truncated): in series 4, for a ring past 11, the
// count and cells to walk, true. They are gamemd's 369 offsets, then
// rings 12 to 100 (a wider ring takes 100) of the cells whose longer side
// plus half the shorter (truncated) is the ring, the rule gamemd's table
// follows through ring 10, rows from the top, each row from the left;
// ring 12 also takes the eight cells of rings 10 and 11 gamemd's last
// ring lacks (it has (2, 11) and (3, 11) in place of (2, 10) and (3, 10)
// on each side, and one cell twice). False otherwise (gamemd's table).
bool Spread_Cells(int ring, int * count, CellStruct const ** cells);

// The 1.07 fixes (feat.htm) the series makes (alpha4fixes.cpp); the
// others are what the earlier series already model (docs/LIBRARIES.md).
//
// "SuperAnims now work for custom SWs": gamemd's building animations
// match a building's SuperWeapon (a type index) against each
// superweapon's kind (SuperWeaponTypeClass::Type), which a clone has as
// -1, so a clone's building never plays SuperAnim to SuperAnimFour.
// Super_Anim_Match: in series 4 a clone (any series' kind) matches by
// its index too.
bool Super_Anim_Match(SuperWeaponTypeClass const * type, int superWeapon);

// "Owner tag allows much more entries now (about 50 owners are possible
// now)": gamemd reads Owner= into 0x80 bytes (about 12 names). Read_Owners,
// in TechnoTypeClass::LoadFromINI in place of ReadHouseTypesList: in
// series 4 the same reading with 0x200 bytes, true (a missing key keeps
// the value); false otherwise. Modelled: the room (the help gives only
// "about 50"); RequiredHouses, ForbiddenHouses and SecretHouses keep
// gamemd's room.
bool Read_Owners(INIClass * ini, char const * section, unsigned * owners);

// The random map changes (rmgimprovements.htm, tags_rmg.htm):
// - Archipelago_Offered: in series 4 the dialog offers map type 0 (the
//   Archipelago, "formerly disabled") before gamemd's 1 to 4. Random
//   settings still draw 1 to 4 (modelled).
// - Urban_Withdrawn: "RMG does not allow Urban random maps anymore": in
//   series 4 the dialog offers temperate, snow and desert (Alpha 1 added
//   urban and desert); a kept urban choice shows as temperate. Modelled:
//   only the dialog (a settings file can still name urban).
// - Read_Generator_Rules (the end of MapSeedClass::ReadGeneratorRules):
//   rmgmd [General] PlaceUrbanAreas=. Place_Urban_Areas: in series 4 with
//   it on an inland map (map type 3; the help: "available only for inland
//   maps"), the generator runs gamemd's own town code
//   (MapSeedClass::CreateTowns, Tiberian Sun's, kept with nothing calling
//   it) at its empty 85% step, between the Tiberium and the hills.
//   Modelled: where it runs, and the civilians: gamemd's own lists (CITY01
//   to CITY18, CIV1 to CIV3, PICK, WINI, BUS, CAR), names the rules lack
//   passed over (1.07 had a list of its own, not published).
bool Archipelago_Offered();
bool Urban_Withdrawn();
void Read_Generator_Rules(CCINIClass * ini);
bool Place_Urban_Areas(int mapType);

// Forgets the radiation keys and kinds (Reset; alpha4radiation.cpp).
void Reset_Radiation();

// Forgets the keys (Library::Clear).
void Reset();

} // namespace Alpha4
} // namespace Library
