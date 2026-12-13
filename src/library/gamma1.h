#pragma once

// Not game functions: library Gamma 1, Ares 0.1 to 0.1p1 (docs/LIBRARIES.md,
// "Gamma 1"), from the release's AresManual.html. Ares is a family of its
// own: it carries no RockPatch or NPatch change.

class AbstractClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class FootClass;
class HouseClass;
class InfantryClass;
class ObjectClass;
struct SHPStruct;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class WaveClass;
class WeaponTypeClass;
template<class T>
class DynamicVectorClass;

namespace Library {
namespace Gamma1 {

// Whether Gamma 1 is chosen (Library::Gamma_Series() >= 1).
bool In_Series();

// "Temporal Warheads Earn Experience By Killing Friendly Units" (Type 1):
// whether `owner` gains experience for erasing `target`; not for one of
// its own house or an ally's. True outside the series.
bool Temporal_Gains(TechnoClass const * owner, ObjectClass const * target);

// "'Absolute-Damage' Prism Support Modifier" (Type 1): the executable reads
// [General] PrismSupportModifier= as a percentage times 100 with the field
// as its default, so a map's or game mode's [General] without the key
// multiplies the rules' value by 100. In the series the field read from
// such an INI is put back (divided by 100); `present` is whether the INI
// gave the key. The value as the game keeps it.
int Prism_Support_Modifier(int read, bool present);

// "Frozen Mutation (MakeInfantry) Animations" (Type 1): whether a
// MakeInfantry animation whose infantryman could not be placed is deleted
// (with the infantryman) instead of waiting on its last frame.
bool Delete_Stuck_Mutation();

// "Misleading Veteran Naval Cameos" (Type 1) and "Initial Veteran Cameos"
// (Type 2): the cameo the player's sidebar shows for `type`, the veteran
// one (AltCameo, when there is one) for what the player builds veteran:
// infantry after a barracks was spied (Trainable), vehicles and buildings
// that undeploy after a war factory was spied (Trainable, not Naval: a
// naval yard's make no veterans), and anything of the player's country's
// VeteranInfantry, VeteranUnits or VeteranAircraft. Null outside the
// series (gamemd's choice is made then).
SHPStruct * Cameo(TechnoTypeClass const * type);

// "Secret Lab Boon Weighting" and "Too Many Secret Labs" (Type 1): every
// Secret Lab of BuildingClass::SecretLabs gets a boon drawn from the
// rules' SecretInfantry, SecretUnits and SecretBuildings together, each
// lab on its own (the same boon may come twice), however many labs there
// are, among those its owner cannot build (Draw_Boon). False outside the
// series (the executable's draw is made then).
bool Assign_Secret_Labs();

// "AI Targeting Cloaked Objects With Major Super Weapons" (Type 1): whether
// the AI's weather storm and nuke target pick passes over a cloaked object
// (and a fully translucent building) instead of giving it a random worth.
bool Skip_Cloaked_Targets();

// "Enemy Harvester Guard Mode Exploit" (Type 1): whether the guard order
// may go to `techno`, a harvester or slave miner gamemd lets through by its
// kind alone: in the series only to one of the player's own.
bool May_Guard(TechnoClass const * techno);

// "Parasites In Airborne Units" (Type 1): a parasite set down out of a
// victim in the air is raised to the victim's height and falls as a bomb
// (ObjectClass::DropAsBomb), dying on the ground. Nothing outside the
// series or for a victim on the ground.
void Drop_Parasite(FootClass * parasite, FootClass const * victim);

// "Warhead Verses' Special Values" (Type 1): 1% means no retaliation, 2%
// no passive acquisition; the executable compares the double value with
// the floats 0.01 and 0.02, which a value of exactly 1% or 2% passes, so
// they never worked. Whether `warhead` may be used against `armor` that
// way: the value above 0.01 (0.02) as a double.
bool Retaliates(WarheadTypeClass const * warhead, int armor);
bool Acquires(WarheadTypeClass const * warhead, int armor);

// "Unit Sounds Played At Inappropriate Times" (Type 1): whether `foot`'s
// MoveSound is held back, as while a Magnetron moves it
// (TechnoClass::IsBeingManipulated).
bool Hush_Move_Sound(FootClass const * foot);

// "Buildable Secret Labs" (Type 2) and the Secret Labs section's
// eligibility: a lab's boon is drawn among the boons its owner cannot
// build at that moment (HouseClass::CanBuild not Buildable; any boon for
// a lab without an owner); none when none is left. New_Secret_Lab: a lab
// placed outside the map's loading (Unsorted::ScenarioInit 0) without a
// boon draws its own as it is placed (BuildingClass::Unlimbo, before its
// owner lists it); a pre-placed one draws with the others
// (Assign_Secret_Labs).
void New_Secret_Lab(BuildingClass * lab);

// "Unit Sounds Played At Inappropriate Times" (Type 2): whether `infantry`
// rides in an open-topped transport, where it plays no Enter/
// LeaveWaterSound (its land-or-water state is still kept).
bool Riding(InfantryClass const * infantry);

// "Animation Damage Warheads" (Type 2): the warhead an animation deals its
// Damage= with: its own Warhead= when it has one, else gamemd's choice
// (`fallback`: C4Warhead for INVISO, FlameDamage2 otherwise).
WarheadTypeClass * Anim_Warhead(AnimTypeClass const * type, WarheadTypeClass * fallback);

// "Only InfantryTypes Can Overpower Buildings" (Type 2): whether `firer`'s
// ElectricAssault shot lists it on the building it hits: infantry
// (gamemd), and vehicles in the series.
bool Overpowers(TechnoClass const * firer);

// "OpenTopped Transports Do Not Decloak To Fire" (Type 2): a passenger of
// an open-topped transport firing a DecloakToFire weapon uncloaks the
// transport (TechnoClass::Uncloak, not silent).
void Decloak_Transport(TechnoClass * passenger, WeaponTypeClass const * weapon);

// "RadBeams And Waves Using The Wrong FLH" and "Sonic Wave Ambient Damage"
// (Type 2): the weapon that fired a beam or a wave, whose FLH it is drawn
// from (gamemd: always weapon 0) and whose Warhead= and AmbientDamage= a
// wave hurts with (gamemd: weapon 0's). Note_Beam just before
// TechnoClass::FireRadBeam, Note_Wave as Fire makes the wave, Forget_Wave
// as it goes; Beam_Weapon and Wave_Weapon answer 0 outside the series or
// for one not noted.
void Note_Beam(TechnoClass const * firer, int weapon);
int Beam_Weapon(TechnoClass const * firer);
void Note_Wave(WaveClass const * wave, int weapon);
int Wave_Weapon(WaveClass const * wave);
void Forget_Wave(WaveClass const * wave);

// "Ivan Bombs Can Only Be Fired By InfantryTypes" (Type 2): whether
// `planter` may plant an Ivan bomb: infantry (gamemd), anything in the
// series.
bool Plants_Bombs(TechnoClass const * planter);

// "BuildingType Upgrades Are Not Viable Prerequisites" (Type 2): whether
// one of `house`'s buildings carries an upgrade of `type` (the building
// placed, powered and not being sold, as gamemd asks of the one building
// it looks at). False outside the series. Upgrade_Listed: whether one of
// a generic prerequisite list's types (BuildingTypeClass indices) is such
// an upgrade.
bool Has_Upgrade(HouseClass const * house, BuildingTypeClass const * type);
bool Upgrade_Listed(HouseClass const * house, DynamicVectorClass<int> const & list);

// Draws `lab`'s boon as above (gamma1type2.cpp); false when none is open.
bool Draw_Boon(BuildingClass * lab);

// Forgets what the library keeps (Library::Clear); Reset_Type2 the Type 2
// fixes' part.
void Reset();
void Reset_Type2();

} // namespace Gamma1
} // namespace Library
