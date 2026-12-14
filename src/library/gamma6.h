#pragma once
// Not game functions: library Gamma 6, Ares 0.6 (2014-04-03), 0.7
// (2014-07-03) and 0.8, series A6, from the releases' documentation each
// diffed against the one before (docs/LIBRARIES.md, "Gamma 6"). Gamma 6
// carries Gamma 5 to 1: `Gamma5::In_Series()` and the earlier ones hold
// for it, and what 0.6 to 0.8 changed asks for the series here.

#include "core/basicstructures.h"

class AbstractClass;
class BuildingClass;
class CCINIClass;
class FactoryClass;
class INIClass;
class InfantryClass;
class ObjectClass;
class FootClass;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma6 {

// Whether a Gamma series of 6 or later is chosen.
bool In_Series();

// Read with the techno type and the rules' (a game mode's, a map's)
// [General], after Gamma 5's (Library's readers).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_General(CCINIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);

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

// 0.6's small tags (gamma6tags.cpp), read by Read_Techno_Type
// (Read_Tag_Keys) and Read_Warhead_Type.
// - Air_Rate (FootClass::Update, after the walk and idle frames):
//   [TechnoType] AirRate= (0 off) of a foot in the air, which then steps
//   its frame every AirRate frames, over WalkRate= and IdleRate=.
// - No_Crash_Spin (FootClass::Crash, after the tumble's draws): an
//   aircraft with [AircraftType] CrashSpin=no glides down, no tumble.
// - Driver_Spared (Gamma2::Kill_Driver): [Warhead]
//   KillDriver.KillBelowPercent= (100%); a vehicle above it only takes the
//   damage.
// - Protect_Duration (Gamma2::Protect): the super weapon's protection
//   times the type's [BuildingType] ForceShield.Modifier= (100%) for
//   Type=ForceShield, IronCurtain.Modifier= (Gamma 2's) for
//   Type=IronCurtain; 0% or less: none.
// - Max_Affect (MapClass::DamageArea, before the damage): [Warhead]
//   CellSpread.MaxAffect= (-1 no limit), the most hits one object takes
//   from one blast; its nearest are kept (the earlier of two as near).
// - Local_Drain (HouseClass::UpdatePower, for a drained building that
//   gives power): -1 unless the drainer's or the building's [TechnoType]
//   Drain.Local= (no) says yes (gamemd: the house's whole output goes);
//   else the power taken from the house: the building's output, limited by
//   the drainer's Drain.Amount= (0), then the building's (positive: the
//   most; negative: the least). The house is then not drained; its output
//   stops at 0. Modelled: the start is the building's output as it
//   stands (Ares says its Power=).
// Modelled: KillBelowPercent as 0.7 words it (at the level the driver
// dies; 0.6's "below" would spare a whole unit at the 100% default); the
// Iron Curtain super weapon's IronCurtain.Modifier= from 0.6's super
// weapon page.
void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini);
int Air_Rate(FootClass const * foot);
bool No_Crash_Spin(FootClass const * foot);
bool Driver_Spared(UnitClass const * vehicle, WarheadTypeClass const * warhead);
int Protect_Duration(TechnoClass const * techno, int duration, bool shield);
int Max_Affect(WarheadTypeClass const * warhead);
int Local_Drain(BuildingClass const * building);
void Reset_Tags();

// CellSpread past 11 (new/cellspread; gamma6spread.cpp). Spread_Cells, in
// MapClass::DamageArea for its ring (CellSpread + 0.99, truncated), after
// Alpha 4's: in the series, for a ring past 10, the count and cells to
// walk, true. They are gamemd's offsets through ring 10, then rings 11 to
// Widest_Ring (255; a wider ring takes it) of the cells whose longer side
// plus half the shorter (truncated) is the ring, the rule gamemd's table
// follows through ring 10, rows from the top, each row from the left. Ares
// replaced the table, whose ring 11 has errors (Alpha 4's note): ring 11
// is the rule's here too. False otherwise (gamemd's table). Modelled: the
// widest ring is the library's (Ares names none); the library's own area
// effects measure a circle over the technos already, with no limit.
bool Spread_Cells(int ring, int * count, CellStruct const ** cells);
int Widest_Ring();

// Tech structures return to neutral (new/techstructures;
// gamma6return.cpp). [General] ReturnStructures= (no) and [BuildingType]
// Returnable= (ReturnStructures=; 0.6's page labels it [General], 0.7's
// [BuildingType]). Note_Owner (BuildingClass::SetOwningHouse, as it
// changes hands) notes the first MultiplayPassive=yes house a building
// leaves; Return_Building (HouseClass::DestroyAll, before the damage)
// gives such a Returnable building of the defeated house back to it,
// outside campaigns (its occupants die with their house), and the walk
// spares it. Forget_Techno (~TechnoClass) drops the note. Modelled: the
// initial owner is the passive house it was first taken from (captured or
// garrisoned); skirmish counts as multiplayer.
void Read_Return_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Return_General(CCINIClass * ini);
void Note_Owner(TechnoClass const * building, HouseClass const * from);
bool Return_Building(TechnoClass * techno, HouseClass const * defeated);
void Forget_Techno(TechnoClass const * techno);
void Reset_Return();

} // namespace Gamma6
} // namespace Library
