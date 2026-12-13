#pragma once

// Not game functions: library Gamma 1, Ares 0.1 to 0.1p1 (docs/LIBRARIES.md,
// "Gamma 1"), from the release's AresManual.html. Ares is a family of its
// own: it carries no RockPatch or NPatch change.

class AbstractClass;
class FootClass;
class HouseClass;
class ObjectClass;
struct SHPStruct;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;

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
// are. False outside the series (the executable's draw is made then).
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

// Forgets what the library keeps (Library::Clear).
void Reset();

} // namespace Gamma1
} // namespace Library
