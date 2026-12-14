#pragma once
// Not game functions: library Gamma 6, Ares 0.6 (2014-04-03), 0.7
// (2014-07-03) and 0.8, series A6, from the releases' documentation each
// diffed against the one before (docs/LIBRARIES.md, "Gamma 6"). Gamma 6
// carries Gamma 5 to 1: `Gamma5::In_Series()` and the earlier ones hold
// for it, and what 0.6 to 0.8 changed asks for the series here.

class AbstractClass;
class BuildingClass;
class CCINIClass;
class FactoryClass;
class INIClass;
class InfantryClass;
class ObjectClass;
class TechnoTypeClass;

namespace Library {
namespace Gamma6 {

// Whether a Gamma series of 6 or later is chosen.
bool In_Series();

// Read with the techno type and the rules' (a game mode's, a map's)
// [General], after Gamma 5's (Library's readers).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_General(CCINIClass * ini);

// Forgets what was read (Library::Clear).
void Reset();

// 0.6's fixes (bugfixes/type1, bugfixes/type2; gamma6fixes.cpp). Each
// answers gamemd's way outside the series.
// - Red_Refuses (BuildingClass::CanBeOccupiedBy's red-health test): a
//   building that keeps its occupants at red health (TechLevel other than
//   -1, a Battle Bunker) takes new ones too; the neutral ones that throw
//   them out (BuildingClass::UpdateGarrisonOwner) still refuse.
// - Ivan_Grinder_Action (InfantryClass::MouseOverObject, before the
//   Grinder test): an Ivan's IvanBomb action over a Grinder of a friend,
//   without force fire, is Select, which that test turns into gamemd's
//   Grinder answer (the player's own: enter; an ally's: no entry). An
//   enemy's Grinder keeps the bomb.
// - Factory_Shelters (UnitClass::ReceiveDamage): a vehicle on the cell of
//   the weapons factory it is linked to takes no damage, except on a
//   UnitRepair one (the shipyard) that is repairing (Mission::Repair).
// - Engineer_Anim_Down (BuildingClass::PlayAnim): an animation that
//   replaces one of a NeedsEngineer building without its engineer stops
//   as DisableStuff stopped it (a Powered slot), when the type's own
//   Powered= did not stop it already (the damaged art at yellow health).
// - Counted_Twice (HouseClass::IsAtBuildLimit): 1 for the vehicle or
//   soldier in the factory when the house already counts it as owned (a
//   BuildLimit above zero); the queue counts once.
// - Only_Cloaking (TechnoClass::PointerExpired and the bomb list in
//   AbstractClass::AnnounceExpiredPointer): a techno that disappears as
//   it cloaks (Gamma5::Is_Disappearing, not removed) keeps its spawns,
//   its spawns their carrier, and the bomb it planted its owner.
// - Retaliation_Target (BuildingClass::ReceiveDamage): a building hit by
//   a passenger firing from an open-topped transport takes the transport
//   as its target.
// Modelled: the open-topped exploit read as the defence taking the
// passenger (in the transport, no target) at each hit, the page naming
// no mechanism; the shipyard's repair is its Repair mission; the loose
// shapes need nothing (FileSystem::Free_Pip_Shapes frees a plain block,
// as the carbon copy reads the executable's intent).
bool Red_Refuses(BuildingClass const * building);
int Ivan_Grinder_Action(InfantryClass const * infantry, ObjectClass const * object, int action, bool forceFire);
bool Factory_Shelters(BuildingClass const * link);
bool Engineer_Anim_Down(BuildingClass const * building, int slot);
int Counted_Twice(FactoryClass const * factory, TechnoTypeClass const * type);
bool Only_Cloaking(AbstractClass const * object, bool removed);
ObjectClass * Retaliation_Target(ObjectClass * attacker);

} // namespace Gamma6
} // namespace Library
