#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/alpha3.h"
#include "library/beta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/weapontypeclass.h"

#include <initializer_list>

namespace {

// The missions on which an aircraft takes no other (QueueMission,
// ForceMission): Retreat, the two paradrop and the two spy plane missions.
bool IsRunMission(Mission mission)
{
	switch (mission) {
	case Mission::Retreat:
	case Mission::ParadropApproach:
	case Mission::ParadropOverfly:
	case Mission::SpyplaneApproach:
	case Mission::SpyplaneOverfly:
		return true;
	default:
		return false;
	}
}

// One of the two missile types of the rules (V3Rocket, DMisl). A null
// type is compared too (the game has none): it is a missile when one of
// the rules' types is null.
bool IsRulesMissile(AircraftTypeClass const * type)
{
	RulesClass const * const rules = RulesClass::Instance;
	return type == rules->V3Rocket.Type || type == rules->DMisl.Type; // +0x4E0, +0x514
}

// The cell a lepton position is in (the sign-biased shift of the
// executable: a division by 256 toward zero).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The eight neighbour directions KickOutUnit tries, in order, and the
// table after it (vt_entry_304's), which KickOutUnit reads one past its
// end (index 8 is that table's first entry, 4) when no cell is free.
constexpr int KickOutDirections[16] = {4, 5, 3, 7, 1, 0, 6, 2, 4, 5, 3, 6, 2, 7, 1, 0}; // 0x817A58, 0x817A78

// The tail of the three runs (Retreat, the two spy plane missions): a cell
// on `edge` picked for a Winged object (MapClass::PickCellOnEdge with the
// zero cell as the place and the fallback, reachability checked, zone 0);
// unless that is the zero cell the aircraft heads for it (slot 288).
void HeadForEdge(AircraftClass * aircraft, int edge)
{
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
	CellStruct buffer{0, 0};
	CellStruct const cell
		= *MapClass::Instance.PickCellOnEdge(&buffer, edge, none, none, 4, true, MovementZone::Normal); // 0x4AA440
	if (cell.X == none.X && cell.Y == none.Y) {
		return;
	}
	aircraft->SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0
}

// Whether a spy plane `distance` leptons from its target takes the
// picture: within its first weapon's Range (slot 254), read unchecked
// (defined below Mission_SpyPlaneApproach).
bool InCameraRange(AircraftClass * aircraft, int distance);

// The picture: the sight taken back (slot 291) and given anew with the
// first weapon's Damage as the range (slot 290; the weapon read again,
// slot 254), the area around the aircraft redrawn (from 0 to
// LastSightRange + 3).
void TakePicture(AircraftClass * aircraft)
{
	aircraft->vt_entry_48C(false, false, false, nullptr);
	WeaponTypeClass const * const weapon = aircraft->GetWeapon(0)->WeaponType;
	int const range = weapon->Damage; // +0xA4, unchecked (InCameraRange read one)
	aircraft->UpdateSight(false, false, false, nullptr, range);
	CoordStruct const here = aircraft->Location; // +0x9C
	MapClass::Instance.RevealArea3(&here, 0, aircraft->LastSightRange + 3, false); // 0x567DA0; +0x260
}

} // namespace

// gamemd 0x414A20 AircraftClass::MissionSuits(Mission) const (?)
bool AircraftClass::MissionSuits(Mission mission) const
{
	// The mission less 4 above 0x1B (unsigned) is the default case: true.
	if (IsRunMission(mission)) {
		return Airstrike != nullptr; // +0x294
	}
	return true;
}

// gamemd 0x41BA90 AircraftClass::QueueMission(Mission, bool)
void AircraftClass::QueueMission(Mission mission, bool start)
{
	if (IsRunMission(CurrentMission) && Airstrike == nullptr && !IsRunMission(mission)) { // +0xAC; +0x294
		return;
	}
	MissionClass::QueueMission(mission, start); // 0x5B35E0
}

// gamemd 0x41B9F0 AircraftClass::ForceMission(Mission)
void AircraftClass::ForceMission(Mission mission)
{
	if (IsRunMission(CurrentMission) && Airstrike == nullptr && !IsRunMission(mission)) { // +0xAC; +0x294
		return;
	}
	MissionClass::ForceMission(mission); // 0x5B2FD0
}

// gamemd 0x41B980 AircraftClass::IsOnFloor() const
bool AircraftClass::IsOnFloor() const
{
	bool missile = false;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMissileNoType: the executable compares a null type
		// with the rules' V3Rocket and DMisl types (in IsOnFloor and
		// IsInAir), so an aircraft without a type is a missile when one of
		// them is null; this makes it no missile, the rules not read.
		missile = Type != nullptr && IsRulesMissile(Type);
	} else {
		missile = IsRulesMissile(Type); // +0x6C4
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Missile.Custom (0.3): a missile of its own too.
		missile = missile || Library::Gamma3::Is_Custom_Missile(Type);
	}
	if (!missile) {
		return ObjectClass::IsOnFloor(); // 0x5F6B60
	}
	if (Locomotor == nullptr) { // +0x674
		if constexpr (Fixes::Enabled) {
			// FIX AircraftFloorNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missile without a locomotor;
			// this counts it as standing.
			return true;
		}
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return !Locomotor->Is_Moving_Now(); // ILocomotion slot 32
}

// gamemd 0x41B920 AircraftClass::IsInAir() const
bool AircraftClass::IsInAir() const
{
	bool missile = false;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMissileNoType (as in IsOnFloor).
		missile = Type != nullptr && IsRulesMissile(Type);
	} else {
		missile = IsRulesMissile(Type); // +0x6C4
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Missile.Custom (0.3): a missile of its own too.
		missile = missile || Library::Gamma3::Is_Custom_Missile(Type);
	}
	if (!missile) {
		return ObjectClass::IsInAir(); // 0x5F6B90, through its thunk
	}
	if (Locomotor == nullptr) { // +0x674
		if constexpr (Fixes::Enabled) {
			// FIX AircraftAirNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missile without a locomotor;
			// this counts it as not in the air.
			return false;
		}
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return Locomotor->Is_Moving_Now(); // ILocomotion slot 32
}

// gamemd 0x41B6A0 AircraftClass::Landing_Altitude()
int OPENYR_SYSTEM_CALL AircraftClass::Landing_Altitude()
{
	if (Type->Carryall && Passengers.FirstPassenger == nullptr) { // +0x6C4, +0xDFC; +0x118
		if (HasAnyLink()) { // 0x65AE30
			TechnoClass * const link = GetNthLink(0); // 0x65AD40
			if (GetCurrentMission() == Mission::Enter && link != nullptr // slot 97
				&& link->WhatAmI() == AbstractType::Building) { // slot 11
				BuildingTypeClass const * const type = static_cast<BuildingClass *>(link)->Type; // +0x520
				if (type->UnitRepair || type->Helipad) { // +0x16A9, +0x16CB
					return 0;
				}
			}
		}
	}
	if ((!HasAnyLink() || !Type->Carryall) && (Passengers.FirstPassenger == nullptr || !Type->Carryall)) {
		return 0;
	}
	return 100;
}

// gamemd 0x41B760 AircraftClass::Landing_Direction()
int OPENYR_SYSTEM_CALL AircraftClass::Landing_Direction()
{
	DirStruct facing;
	if (HasAnyLink()) { // 0x65AE30
		// The first link is not checked for null.
		facing = GetNthLink(0)->PrimaryFacing.Current(); // 0x65AD40; +0x388; 0x4C93D0
	} else if (Passengers.FirstPassenger != nullptr) { // +0x118
		facing = SecondaryFacing.Current(); // +0x3A0
	} else {
		return RulesClass::Instance->PoseDir; // +0x44
	}
	// The direction word (read as a dword with its padding, which the
	// mask drops) to one of eight, rounded.
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7);
}

// gamemd 0x41B7D0 AircraftClass::Is_Loaded()
long OPENYR_SYSTEM_CALL AircraftClass::Is_Loaded()
{
	return Passengers.FirstPassenger != nullptr ? 1 : 0; // +0x118
}

// gamemd 0x41B7F0 AircraftClass::Is_Strafe()
long OPENYR_SYSTEM_CALL AircraftClass::Is_Strafe()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Strafing= (Phobos 0.4); none with a Trajectory=.
		int const strafe = Library::Delta4::Strafe_Override(this);
		if (strafe >= 0) {
			return strafe;
		}
	}
	WeaponStruct const * const weapon = GetWeapon(0); // slot 254
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return 0;
	}
	BulletTypeClass const * const projectile = weapon->WeaponType->Projectile; // +0xA0, read unchecked
	if (projectile->ROT > 1) { // +0x2DC
		return 0;
	}
	return projectile->Inviso ? 0 : 1; // +0x29E
}

// gamemd 0x41B840 AircraftClass::Is_Fighter()
long OPENYR_SYSTEM_CALL AircraftClass::Is_Fighter()
{
	return Type->Fighter ? 1 : 0; // +0x6C4; +0xE0E
}

// gamemd 0x41B860 AircraftClass::Is_Locked()
long OPENYR_SYSTEM_CALL AircraftClass::Is_Locked()
{
	return IsLocked; // +0x6D2
}

// gamemd 0x41B890 AircraftClass::IsLeavingMap() const
bool AircraftClass::IsLeavingMap() const
{
	if ((Target == nullptr || CurrentMission == Mission::SpyplaneOverfly) && IsInPlayfield) { // +0x2B4; +0xAC; +0x3D5
		Mission const current = GetCurrentMission(); // slot 97, asked twice
		if (current != Mission::ParadropApproach && GetCurrentMission() != Mission::ParadropOverfly) {
			bool const leaving = Team == nullptr ? Spawned : Team->IsMovingOffMap(); // +0x5D4; +0x3D4; 0x6EC300
			if (leaving) {
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x414A80 AircraftClass::Mission_Hunt()
int AircraftClass::Mission_Hunt()
{
	if (Ammo == 0) { // +0x2FC
		if (Team != nullptr) { // +0x5D4
			Team->LiberateMember(this, -1, false); // 0x6EA870
		}
		EnterIdleMode(false, true); // slot 289
		// Rate * 900.0 (0x7E27F8), _ftol (0x7C5F00).
		int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
		return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
	}
	if (Target == nullptr) { // +0x2B4
		CoordStruct where;
		if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
			where = Location; // +0x9C
			SetTarget(GreatestThreat(0x40, &where, false)); // slots 241, 242
		}
		if (Target == nullptr) {
			where = Location;
			SetTarget(GreatestThreat(0, &where, false));
		}
		if (Target == nullptr) {
			EnterIdleMode(false, true); // slot 289
			return 1;
		}
	}
	QueueMission(Mission::Attack, false); // slot 122
	return 1;
}

// gamemd 0x41A940 AircraftClass::Mission_AreaGuard()
int AircraftClass::Mission_AreaGuard()
{
	if (GetHeight() == Type->GetFlightLevel()) { // slot 114; +0x6C4, type slot 47
		// At its flight level: idle unless a team holds it.
		if (Team == nullptr) { // +0x5D4
			EnterIdleMode(false, true); // slot 289
		}
		return 1;
	}
	if (Ammo == 0 && IsArmed() && !HasAnyLink()) { // +0x2FC; slot 171; 0x65AE30
		// Armed, out of ammunition and docked nowhere: idle (and on below).
		EnterIdleMode(false, true); // slot 289
	}
	if (Target != nullptr) { // +0x2B4
		QueueMission(Mission::Attack, false); // slot 122
		return 1;
	}
	return FootClass::Mission_AreaGuard(); // 0x4D6AA0
}

// gamemd 0x4158E0 AircraftClass::Mission_ParaDropApproach()
int AircraftClass::Mission_ParaDropApproach()
{
	AbstractClass * const target = Target; // +0x2B4
	if (target == nullptr) {
		SetDestination(nullptr, true);              // slot 288
		QueueMission(Mission::Retreat, false);      // slot 122
		return 3;
	}
	if (Destination == nullptr) { // +0x5A4
		SetDestination(target, true);
		return 3;
	}
	if (DistanceFrom(target) <= RulesClass::Instance->ParadropRadius) { // 0x5F6440; +0x54C
		QueueMission(Mission::ParadropOverfly, false);
		--NumParadropsLeft; // +0x6D3
	}
	return 3;
}

// gamemd 0x415960 AircraftClass::Mission_ParaDropOverfly()
int AircraftClass::Mission_ParaDropOverfly()
{
	IsLocked = true; // +0x6D2
	if (Target != nullptr && Passengers.FirstPassenger != nullptr) { // +0x2B4; +0x118 (the list)
		if (DistanceFrom(Target) <= RulesClass::Instance->ParadropRadius) { // 0x5F6440; +0x54C
			CoordStruct const here = Location; // +0x9C
			if (MapClass::Instance.IsWithinUsableArea(here)) { // 0x5785F0
				Drop_Paratrooper(); // 0x415C60
			}
			// LIBRARY Delta6 ParadropDelay=, ParadropEndDelay= (Phobos 0.5).
			return Library::Points ? Library::Delta6::Paradrop_Delay(this, Passengers.FirstPassenger == nullptr, 5) : 5;
		}
		IsLocked = false;
		if (NumParadropsLeft > 0) { // +0x6D3
			QueueMission(Mission::ParadropApproach, false); // slot 122
			return 5;
		}
	} else {
		IsLocked = false;
	}
	SetTarget(nullptr);                     // slot 242
	SetDestination(nullptr, true);          // slot 288
	QueueMission(Mission::Retreat, false);  // slot 122
	return 5;
}

// gamemd 0x415A50 AircraftClass::Mission_Retreat()
int AircraftClass::Mission_Retreat()
{
	if (Destination == nullptr) { // +0x5A4
		int edge = Owner->StartingEdge; // +0x21C, +0x1E0
		if (edge < 0 || edge > 3) {
			edge = Owner->GetEdge(); // 0x50DA80
		}
		HeadForEdge(this, edge);
		return 3;
	}
	if (Destination == GetCell()) { // slot 111
		SetDestination(nullptr, true); // slot 288
	}
	return 3;
}

// gamemd 0x4155F0 AircraftClass::Mission_SpyPlaneApproach()
int AircraftClass::Mission_SpyPlaneApproach()
{
	// 0 without a target (0x5F6440).
	int const distance = DistanceFrom(Target); // +0x2B4
	if (Target == nullptr) {
		// Quirk kept: the distance of 0 then queues SpyplaneOverfly below
		// as well, after Retreat (the queue holds one mission).
		SetDestination(nullptr, true);         // slot 288
		QueueMission(Mission::Retreat, false); // slot 122
	} else if (Destination == nullptr) { // +0x5A4
		SetDestination(Target, true);
	} else if (InCameraRange(this, distance)) {
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 IsAirstrike (1.06): an airstrike's plane fires
			// once in the picture's place. LIBRARY Delta4 (Phobos 0.4): no
			// more pictures than the first weapon's Strafing.Shots=.
			if (!Library::Alpha3::Airstrike_Strike(this) && Library::Delta4::Picture_Allowed(this)) {
				TakePicture(this);
				CoordStruct const here = Location;
				VocClass::PlayAt(RulesClass::Instance->SpyPlaneCamera, here, nullptr);
			}
		} else {
			TakePicture(this);
			CoordStruct const here = Location; // +0x9C
			VocClass::PlayAt(RulesClass::Instance->SpyPlaneCamera, here, nullptr); // 0x7509E0; +0x280
		}
	}
	if (distance <= 0x300) {
		QueueMission(Mission::SpyplaneOverfly, false);
		IsLocked = true; // +0x6D2
		HeadForEdge(this, Owner->GetOppositeEdge()); // +0x21C; 0x50DAC0
	}
	return RulesClass::Instance->SpyPlaneCameraFrames; // +0x290
}

namespace {

bool InCameraRange(AircraftClass * aircraft, int distance)
{
	WeaponTypeClass const * const weapon = aircraft->GetWeapon(0)->WeaponType;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftCameraNoWeapon: the executable reads the Range of a
		// null first weapon type (a fault) in both spy plane missions;
		// this takes no picture then.
		if (weapon == nullptr) {
			return false;
		}
	}
	return distance <= weapon->Range; // +0xB4
}

} // namespace

// gamemd 0x4157C0 AircraftClass::Mission_SpyPlaneOverfly()
int AircraftClass::Mission_SpyPlaneOverfly()
{
	// 0 without a target (0x5F6440).
	int const distance = DistanceFrom(Target); // +0x2B4
	if (InCameraRange(this, distance)) {
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 IsAirstrike (1.06): an airstrike's plane fires
			// once in the picture's place. LIBRARY Delta4 (Phobos 0.4): no
			// more pictures than the first weapon's Strafing.Shots=.
			if (!Library::Alpha3::Airstrike_Strike(this) && Library::Delta4::Picture_Allowed(this)) {
				TakePicture(this);
			}
		} else {
			TakePicture(this);
		}
	}
	if (Destination == nullptr) { // +0x5A4
		HeadForEdge(this, Owner->GetOppositeEdge()); // +0x21C; 0x50DAC0
	}
	return 3;
}

// gamemd 0x4151E0 AircraftClass::Mission_Unload()
int AircraftClass::Mission_Unload()
{
	// A missing locomotor (+0x674) raises E_POINTER (0x7DC720) at each ask
	// (ILocomotion slot 4, twice below).
	auto const moving = [this] {
		if constexpr (Fixes::Enabled) {
			// FIX AircraftUnloadNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missing locomotor; this counts
			// it as not moving.
			if (Locomotor == nullptr) {
				return false;
			}
		}
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		return Locomotor->Is_Moving();
	};
	switch (MissionStatus) { // +0xBC
	case 0: {
		// Landed: on the ground, the pitch 0 (compared with the double 0.0
		// at 0x7E2800; a NaN counts as equal, as fcomp's C3 flag does) and,
		// with a destination, on its coordinates (slot 18).
		bool landed = GetHeight() == 0 && !(PitchAngle < 0.0f || PitchAngle > 0.0f); // slot 114; +0x2E8
		if (landed && Destination != nullptr) { // +0x5A4
			CoordStruct there;
			Destination->GetCoords(&there);
			landed = Location.X == there.X && Location.Y == there.Y && Location.Z == there.Z; // +0x9C
		}
		if (landed) {
			MissionStatus = 3;
			break;
		}
		if (Destination == nullptr && Type->IsDropship && GetHeight() > 0) { // +0x6C4 +0xC95
			BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0); // slot 330; +0x3E8
			if (dock != nullptr) {
				SetDestination(dock, true); // slot 288
			} else {
				SetDestination(Nearby_Dock_Spot(), true); // 0x41A160
			}
			break;
		}
		if (Destination == nullptr) {
			MissionStatus = 2;
			break;
		}
		if (!IsLandZoneClear(Destination)) { // slot 340
			int const level = Type->GetFlightLevel(); // type slot 47
			MissionStatus = GetHeight() != level ? 4 : 1;
			break;
		}
		CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
		FootClass * const first = Passengers.GetFirstPassenger(); // +0x114; 0x473450
		if (first != nullptr && first->Team != nullptr) { // +0x5D4
			CellStruct waypoint;
			first->Team->Type->GetWaypoint(&waypoint); // +0x24; 0x6F18A0
			if (waypoint.X != none.X || waypoint.Y != none.Y) {
				// The waypoint is asked again for the spot.
				CellStruct again;
				first->Team->Type->GetWaypoint(&again);
				SetDestination(Good_Landing_Spot(MapClass::Instance.GetCellAt(again)), true); // 0x5657A0; 0x418E20
				break;
			}
		}
		CellStruct waypoint;
		ScenarioClass::Instance->GetWaypointCoords(&waypoint, 700); // 0xA8B230; 0x68BCC0
		SetDestination(Good_Landing_Spot(MapClass::Instance.GetCellAt(waypoint)), true);
		if (Team != nullptr) { // +0x5D4
			Team->AssignMissionTarget(Destination); // 0x6E9050
		}
		break;
	}
	case 1:
		if (!moving()) {
			MissionStatus = 2;
		}
		if (!IsLandZoneClear(Destination)) { // slot 340
			MissionStatus = 0;
		}
		break;
	case 2:
		if (!moving()) {
			MissionStatus = 3;
		}
		return 1;
	case 3: {
		if (IsTether) { // +0x418
			break;
		}
		if (Passengers.FirstPassenger == nullptr) { // +0x118 (the list, not the count)
			EnterIdleMode(false, true); // slot 289
			break;
		}
		if (Type->Carryall) { // +0xDFC
			Mark(MarkType::Up); // slot 73
			Drop_Off_Cargo();   // 0x416AF0
			Mark(MarkType::Down);
			break;
		}
		// Never null: the list was found above.
		FootClass * const passenger = Passengers.RemoveFirstPassenger(); // 0x473430
		CellStruct cell;
		MapClass::Instance.RemoveContentAt(GetMapCoords(&cell), this); // slot 110; 0x5687F0
		CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
		if (KickOutUnit(passenger, none) != 0) { // slot 64
			passenger->IsOnCarryall = false; // +0x424
		}
		MapClass::Instance.AddContentAt(GetMapCoords(&cell), this); // 0x5683C0
		// The aircraft's own team (+0x5D4) is asked unchecked.
		if (!passenger->IsOnCarryall && passenger->Team != nullptr) { // +0x5D4
			bool add = true;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftUnloadNoTeam: the executable calls AddMember
				// through the aircraft's null team (a fault) when the
				// passenger has one and the aircraft none; this adds nobody.
				add = Team != nullptr;
			}
			if (add) {
				Team->AddMember(passenger, false); // 0x6EA500
			}
		}
		if (Passengers.FirstPassenger == nullptr) { // +0x118
			EnterIdleMode(false, true);
		}
		break;
	}
	case 4:
		MissionStatus = 0;
		return 1;
	default:
		break;
	}
	// Rate * 900.0 (0x7E27F8), _ftol (0x7C5F00).
	int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
	return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
}

// gamemd 0x415B10 AircraftClass::KickOutUnit(TechnoClass *, CellStruct)
int AircraftClass::KickOutUnit(TechnoClass * techno, CellStruct cell)
{
	(void)cell;
	// The cell the passenger is sent to: never filled in (quirk kept).
	CellStruct const destination{0, 0};
	int index = 0;
	for (; index < 8; ++index) {
		CellStruct here;
		GetMapCoords(&here); // slot 110
		CellStruct const offset = Unsorted::AdjacentCell[KickOutDirections[index] & 7]; // 0x89F688
		CellStruct const next{static_cast<short>(here.X + offset.X), static_cast<short>(here.Y + offset.Y)};
		if (techno->IsCellOccupied(MapClass::Instance.GetCellAt(next), static_cast<FacingType>(-1), -1, nullptr, true) == 0) { // 0x5657A0; slot 107
			break;
		}
	}
	// The facing is the direction's word (shl 13) rounded to a DirType;
	// with no free cell the entry after the table (4) is read.
	unsigned const raw = (static_cast<unsigned>(KickOutDirections[index]) << 13) & 0xFFFFu;
	DirType const facing = static_cast<DirType>((((raw >> 7) + 1) >> 1) & 0xFF);
	if (!techno->Unlimbo(Location, facing)) { // +0x9C; slot 54
		return 0;
	}
	techno->QueueMission(Mission::Move, false); // slot 122
	techno->SetDestination(MapClass::Instance.GetCellAt(destination), true); // slot 288
	if (SendCommand(RadioCommand::RequestLink, techno) == RadioCommand::AnswerPositive) { // slot 158
		SendToFirstLink(RadioCommand::RequestUnload); // slot 157
	}
	return 1;
}

// gamemd 0x41ADF0 AircraftClass::See(unsigned, unsigned)
void AircraftClass::See(unsigned unknown1, unsigned unknown2)
{
	bool const outerRingsOnly = (unknown1 & 0xFFu) != 0;
	bool const unused = (unknown2 & 0xFFu) != 0;
	int radius = Type->Sight; // +0x6C4; +0x5E8
	if (GetHeight() == 0) { // slot 114
		radius = 1;
	} else if (radius == 0) {
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) == 0) { // 0xA8B230
			return;
		}
		int const fogRadius = RulesClass::Instance->AircraftFogReveal; // +0xF4
		for (bool const increase : {false, true}) {
			CoordStruct const where = Location; // +0x9C
			bool const lowFlight = GetHeight() < RulesClass::Instance->FlightLevel / 2; // slot 114; +0x7B4
			MapClass::Instance.RevealArea2(&where, fogRadius, Owner, false, false, true, lowFlight, increase); // 0x5678E0
		}
		return;
	}
	for (bool const increase : {false, true}) {
		CoordStruct const where = Location; // +0x9C
		MapClass::Instance.RevealArea2(&where, radius, Owner, outerRingsOnly, unused, false, true, increase); // 0x5678E0
	}
}

// gamemd 0x4196B0 AircraftClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int AircraftClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	(void)facing;
	(void)level;
	(void)source;
	(void)alt;
	if (Team != nullptr && Team->IsMovingOffMap() // +0x5D4; 0x6EC300
		&& !MapClass::Instance.IsWithinUsableArea(destination, true)) { // 0x578540
		return 0;
	}
	ObjectClass * const first = destination->FirstObject; // +0xE4
	bool mustBeClear = true;
	if (first != nullptr && (first->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
		TechnoClass * const techno = static_cast<TechnoClass *>(first);
		if (!techno->Owner->IsAlliedWith(Owner)) { // +0x21C; 0x4F9A50
			if (techno->CloakState == 2 || Unsorted::ScenarioInit != 0 // +0x220; 0xA8E7AC
				|| (techno->WhatAmI() == AbstractType::Building // slot 11
					&& static_cast<BuildingClass *>(techno)->Type->Invisible)) { // +0x520; +0xC9A
				mustBeClear = false;
			}
		}
	}
	if (mustBeClear && !destination->IsClearToMove(4, false, false, -1, static_cast<MovementZone>(0), -1, true)) { // 0x4834A0
		return 7;
	}
	if (SessionClass::Instance.GameMode == 0 && IsOwnedByCurrentPlayer && !Spawned) { // 0xA8B238; +0x41A; +0x3D4
		CoordStruct coords;
		destination->GetCoords(&coords); // slot 18
		if (MapClass::Instance.IsLocationShrouded(coords)) { // 0x586360
			return 7;
		}
	}
	return 0;
}

// gamemd 0x41A9E0 AircraftClass::GetFireError(AbstractClass *, int, bool)
int AircraftClass::GetFireError(AbstractClass * target, int weaponIndex, bool checkRange)
{
	int const error = TechnoClass::GetFireError(target, weaponIndex, checkRange); // 0x6FC0B0
	if (error != 0) {
		return error;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta6 FireWhileMoving= (NPSE 2.0): for aircraft too.
		WeaponStruct const * const weapon = GetWeapon(weaponIndex); // slot 254
		if (Library::Beta4::Must_Stop(this, weapon != nullptr ? weapon->WeaponType : nullptr)) {
			return 7; // MOVING
		}
	}
	if (HasPassengers && Passengers.FirstPassenger == nullptr) { // +0x6C9; +0x118
		return 1; // AMMO
	}
	DirStruct const facing = SecondaryFacing.Current(); // +0x3A0; 0x4C93D0
	if (Is_Fighter() == 0) { // IFlyControl slot 7
		DirStruct toward;
		GetTargetDirection(&toward, target); // 0x5F3DB0
		int const off = static_cast<short>(static_cast<unsigned short>(facing.Raw - toward.Raw));
		if ((off < 0 ? -off : off) > 0x800) {
			return 2; // FACING
		}
	}
	return 0;
}

// gamemd 0x414080 AircraftClass::~AircraftClass()
// gamemd 0x41C210 AircraftClass::~AircraftClass() (deleting)
AircraftClass::~AircraftClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 IsAirstrike (1.06): an airstrike's tag goes with
		// its plane.
		Library::Alpha3::Untag_Airstrike(this);
	}
	if (Game::IsActive && Type != nullptr) { // 0xA8E9A0; +0x6C4
		// The owner is not checked for null here.
		if (Owner->CanBuild(Type, false, false) == CanBuildResult::TemporarilyUnbuildable) { // +0x21C; 0x4F7870
			Owner->RecheckTechTree = true; // +0x1FC
		}
		KillPassengers(nullptr); // 0x707CB0
		if (Team != nullptr) { // +0x5D4
			Team->LiberateMember(this, -1, false); // 0x6EA870
			Team = nullptr;
		}
		Owner->RemoveTracking(this); // 0x4FF550
		FootClass::Limbo(); // 0x4DB260, called directly
		Type = nullptr;
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The removal is inlined: the index through slot 4, and when it is
	// found (not -1, below Count) the items after it move down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840), the
	// table sorted first when it is not (qsort, 0x7C8B48).
	TargetIndex.Remove_Index(Fetch_ID()); // 0x410220
	IsAlive = false; // +0x90
	// FootClass's destructor (0x4D3590) follows.
}

// The growth of TargetIndex's table has a copy of its own for the object
// loaders (AircraftClass, BuildingClass, InfantryClass, TerrainClass and
// UnitClass Load); the template body of runtime/indexclass.h.
// gamemd 0x41C500 IndexClass<AbstractClass *>::Increase_Table_Size(int)
template bool IndexClass<AbstractClass *>::Increase_Table_Size(int);

// gamemd 0x419B00 AircraftClass::Is_Landing_Spot_Free(CellStruct const &, bool) const (?)
// (From the disassembly.)
bool AircraftClass::Is_Landing_Spot_Free(CellStruct const & cell, bool includeSelf) const
{
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
		return true;
	}
	if (Type->Spawned) { // +0x6C4; +0xD54
		CellClass const * const there = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		// LIBRARY Delta4 (Phobos 0.4): over a bridge head with no one
		// below, the one on the deck.
		ObjectClass * nearest = there->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
		if constexpr (Library::Points) {
			nearest = Library::Delta4::Deck_Occupant(there, nearest);
		}
		TechnoClass const * const found = static_cast<TechnoClass const *>(nearest);
		if (found != nullptr) {
			if (found->SpawnManager != nullptr) { // +0x2D0
				return true;
			}
			if (found->GetTechnoType()->Spawned) { // slot 33
				return true;
			}
		}
	}
	if (Type->AirportBound) { // +0xE0D
		return true;
	}
	// A Carryall heading for a unit leaves that unit out.
	bool const carrying = Type->Carryall && Destination != nullptr // +0xDFC; +0x5A4
		&& Destination->WhatAmI() == AbstractType::Unit; // slot 11
	CellClass * const there = MapClass::Instance.GetCellAt(cell);
	for (int i = 0; i < FootClass::Array.Count; ++i) { // 0x8B3DC0
		FootClass * const foot = FootClass::Array.Items[i];
		if (foot == nullptr) {
			continue;
		}
		if (carrying && Destination == foot) {
			continue;
		}
		if (!includeSelf && foot == this) {
			continue;
		}
		if (foot->InLimbo || !foot->IsOnMap) { // +0x81, +0x74
			continue;
		}
		CellStruct mapCoords;
		foot->GetMapCoords(&mapCoords); // slot 110
		if (mapCoords.X == cell.X && mapCoords.Y == cell.Y) {
			return false;
		}
		if (foot->Destination == there) { // +0x5A4
			return false;
		}
	}
	return true;
}

// gamemd 0x418E20 AircraftClass::Good_Landing_Spot(AbstractClass *) (?)
// (From the disassembly; the pseudocode loses the cell arithmetic.)
AbstractClass * AircraftClass::Good_Landing_Spot(AbstractClass * target)
{
	if (target == nullptr) {
		return target;
	}
	if (Team != nullptr && Team->IsMovingOffMap()) { // +0x5D4; 0x6EC300
		return target;
	}
	if (IsLandZoneClear(target)) { // slot 340
		CoordStruct spot;
		target->GetDestination(&spot, nullptr); // slot 19
		if (Is_Landing_Spot_Free(CellOf(spot), false)) { // 0x419B00
			return target;
		}
	}
	CoordStruct centre;
	target->GetCoords(&centre); // slot 18
	if (Unsorted::ScenarioInit != 0) { // 0xA8E7AC
		return target;
	}
	int const rings = RulesClass::Instance->LandingSearchRange / 256; // +0x1478, toward zero
	double const centreX = static_cast<double>(static_cast<short>(centre.X / 256));
	double const centreY = static_cast<double>(static_cast<short>(centre.Y / 256));
	double const step = -0x1.9222d989f5e57p-14; // 0x7E2810
	for (int ring = 0; ring < rings; ++ring) {
		int const start = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0xA8B230 +0x218; 0x65C7E0
		double const radius = static_cast<double>(static_cast<short>(ring));
		CellStruct previous{0, 0};
		for (int k = 0; k < 8; ++k) {
			// An eighth of a turn (0x2000) per direction, the 16-bit
			// direction less 0x3FFF, in radians.
			int const units = static_cast<int>(static_cast<short>((start + k) << 13)) - 0x3FFF;
			double const angle = FPU::Chop_Multiply(static_cast<double>(units), step);
			int const y = FPU::Ftol(FPU::Chop_Subtract(centreY, FPU::Chop_Multiply(Math::sin(angle), radius))); // 0x4CACB0
			int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), radius), centreX)); // 0x4CAD00
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (!MapClass::Instance.IsWithinUsableArea(cell, true)) {
				continue;
			}
			CellClass * const there = MapClass::Instance.GetCellAt(cell);
			if ((cell.X != previous.X || cell.Y != previous.Y)
				&& IsLandZoneClear(there) && Is_Landing_Spot_Free(cell, false)) {
				return there;
			}
			previous = cell;
		}
	}
	return target;
}

// gamemd 0x41A160 AircraftClass::Nearby_Dock_Spot() (?)
AbstractClass * AircraftClass::Nearby_Dock_Spot()
{
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68: "nothing found"
	CellStruct found{0, 0};
	int best = -1;
	DynamicVectorClass<BuildingTypeClass *> const & docks = Type->Dock; // +0x6C4; +0x3E8
	if (docks.Count > 0) { // +0x3F8
		DynamicVectorClass<BuildingClass *> const & buildings = Owner->Buildings; // +0x21C; +0x68
		int const count = buildings.Count; // read once
		for (int i = 0; i < count; ++i) {
			BuildingClass * const building = buildings.Items[i];
			if (building == nullptr || building->InLimbo) { // +0x81
				continue;
			}
			CoordStruct there;
			building->GetCoords(&there); // slot 18
			CoordStruct here;
			GetCoords(&here);
			Vector3D<int> const offset{here.X - there.X, here.Y - there.Y, here.Z - there.Z}; // 0x41C230
			int distance = Math::Length(offset); // 0x41C380
			if (building->Type == docks.Items[0]) { // +0x520: the type's first dock counts four times nearer
				distance /= 4;
			}
			if (best != -1 && distance >= best) {
				continue;
			}
			CellStruct cell;
			building->GetMapCoords(&cell); // slot 110
			CellStruct result;
			int const zone = MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(0), false); // 0x56D230
			MapClass::Instance.NearByLocation(result, cell, 0, zone, static_cast<MovementZone>(0), false, 3, 3,
				false, false, false, true, CellStruct{0, 0}, false, false); // 0x56DC20
			if (result.X != none.X || result.Y != none.Y) {
				best = distance;
				found = result;
			}
		}
		if (best != -1) {
			if (best < 0x100) {
				// Within a cell of the dock: a free cell beside the aircraft
				// itself, taken as it comes (not checked against "nothing
				// found").
				CellStruct own;
				GetMapCoords(&own); // slot 110
				int const zone = MapClass::Instance.GetMovementZoneType(own, static_cast<MovementZone>(0), false);
				CellStruct again;
				GetMapCoords(&again); // asked twice
				CellStruct result;
				MapClass::Instance.NearByLocation(result, again, 0, zone, static_cast<MovementZone>(0), false,
					1, 1, false, false, false, true, CellStruct{0, 0}, false, false);
				return MapClass::Instance.GetCellAt(result); // 0x5657A0
			}
			return MapClass::Instance.GetCellAt(found);
		}
	}
	// No dock: the nearest other aircraft of the same house on the map.
	for (int i = 0; i < AircraftClass::Array.Count; ++i) { // 0xA8E364, re-read each pass
		TechnoClass * const other = AbstractClass::AsTechno(AircraftClass::Array.Items[i]); // 0x40DD70
		if (other == nullptr || other->InLimbo || other->Owner != Owner || other == this) { // +0x81, +0x21C
			continue;
		}
		CoordStruct there;
		other->GetCoords(&there); // slot 18
		CoordStruct here;
		GetCoords(&here);
		int const dx = here.X - there.X;
		int const dy = here.Y - there.Y;
		int const dz = here.Z - there.Z;
		// The squares summed on the x87 stack in this order (exact for map
		// coordinates), then the table root (0x4CAC40) truncated (0x7C5F00).
		double const sum = (static_cast<double>(dx) * dx + static_cast<double>(dz) * dz) + static_cast<double>(dy) * dy;
		int const distance = FPU::Ftol(Math::sqrt(sum));
		if (best != -1 && distance >= best) {
			continue;
		}
		CellStruct cell;
		other->GetMapCoords(&cell); // slot 110
		CellStruct result;
		int const zone = MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(0), false);
		MapClass::Instance.NearByLocation(result, cell, 0, zone, static_cast<MovementZone>(0), false, 1, 1, false,
			false, false, true, CellStruct{0, 0}, false, false);
		if (result.X != none.X || result.Y != none.Y) {
			best = distance;
			found = result;
		}
	}
	if (best != -1) {
		return MapClass::Instance.GetCellAt(found);
	}
	return MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // +0x9C; 0x565730
}

// gamemd 0x41BBD0 AircraftClass::TryNearestDockBuilding(TypeList<BuildingTypeClass *> *, int, int)
BuildingClass * AircraftClass::TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
	int unknown3)
{
	(void)unknown2; // FootClass's search is asked with 0 (quirk kept)
	if (Type->AirportBound && DockNowHeadingTo != nullptr) { // +0x6C4 +0xE0D; +0x6CC
		if (SendCommand(RadioCommand::QueryCanEnter, DockNowHeadingTo) == RadioCommand::AnswerPositive) { // slot 158
			return DockNowHeadingTo;
		}
		DockNowHeadingTo = nullptr;
	}
	DockNowHeadingTo = FootClass::TryNearestDockBuilding(types, 0, unknown3); // 0x4DF040
	return DockNowHeadingTo;
}

// gamemd 0x41C2E0 Vector3D<double>::Pitch_Facing(DirStruct *) const (?)
// (The squares and their sum on the x87 stack, each rounded as the game's
// precision control does.)
DirStruct * AircraftClass::Pitch_Facing(DirStruct * result, Vector3D<double> const & vector)
{
	double const across = FPU::Chop_Add(FPU::Chop_Multiply(vector.X, vector.X), FPU::Chop_Multiply(vector.Y, vector.Y)); // +0x00, +0x08
	double const horizontal = Math::sqrt(across); // 0x4CAC40
	double const angle = Math::atan2(vector.Z, horizontal); // +0x10; 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	result->Raw = static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian))); // 0x7C5F00
	return result;
}

// gamemd 0x41BB30 AircraftClass::Override_Mission(Mission, AbstractClass *, AbstractClass *)
void AircraftClass::Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination)
{
	if (IsRunMission(CurrentMission) && Airstrike == nullptr && !IsRunMission(mission)) { // +0xAC, +0x294
		return;
	}
	FootClass::Override_Mission(mission, target, destination); // 0x4D8F40
}

// gamemd 0x4195A0 AircraftClass::vt_entry_304(ObjectClass *, CellStruct *)
int AircraftClass::vt_entry_304(ObjectClass * object, CellStruct * cell)
{
	// The directions tried, in order (0x817A78).
	static int const Order[8] = {4, 5, 3, 6, 2, 7, 1, 0};
	*cell = CellStruct{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
	CoordStruct here;
	GetCoords(&here); // slot 18
	short const x = static_cast<short>(here.X / 256);
	short const y = static_cast<short>(here.Y / 256);
	for (int const direction : Order) {
		CellStruct const offset = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		*cell = CellStruct{static_cast<short>(x + offset.X), static_cast<short>(y + offset.Y)};
		if (!MapClass::Instance.CoordinatesLegal(*cell)) { // 0x568300
			continue;
		}
		bool ask = true;
		if constexpr (Fixes::Enabled) {
			// FIX AircraftNeighbourNoObject: the executable asks a null
			// object for its coordinates (slot 18, a fault); this skips the
			// own-cell test then.
			ask = object != nullptr;
		}
		if (ask) {
			CoordStruct there;
			object->GetCoords(&there); // slot 18, unchecked
			if (static_cast<short>(there.X / 256) == cell->X && static_cast<short>(there.Y / 256) == cell->Y) {
				return 0;
			}
		}
		if (MapClass::Instance.GetCellAt(*cell)->IsClearToMove(0, false, false, -1, MovementZone::Normal, -1, true)) { // 0x5657A0; 0x4834A0
			return 0;
		}
	}
	return 0;
}

// gamemd 0x417F80 AircraftClass::MouseOverCell(CellStruct const *, bool, bool) const
int AircraftClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return 0;
	}
	int const action = FootClass::MouseOverCell(cell, checkFog, ignoreForce); // 0x4DDDE0
	if (action == 5 && const_cast<AircraftClass *>(this)->GetWeapon(0)->WeaponType == nullptr) { // Attack; slot 254
		return 0;
	}
	return action;
}

// gamemd 0x417CC0 AircraftClass::MouseOverObject(ObjectClass const *, bool) const
int AircraftClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	int action = FootClass::MouseOverObject(object, ignoreForce); // 0x4DDED0
	if (action == 8) { // ToggleSelect
		return action;
	}
	// A null object (FootClass answered None for it) is read through on
	// the paths below.
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMouseNoObject: the executable reads a null object's
		// vtable on every path below (a fault); this answers FootClass's
		// action for it.
		if (object == nullptr) {
			return action;
		}
	}
	AircraftClass * const self = const_cast<AircraftClass *>(this);
	if (action == 26 && Type->AirportBound) { // GuardArea; +0x6C4, +0xE0D
		action = 0;
	}
	bool tote = false;
	if (Type->Carryall && Owner->IsControlledByCurrentPlayer() && (action == 7 || action == 0) // +0xDFC; Select
		&& Owner->IsAlliedWith(object)) { // 0x4F9A90
		bool const ally = (object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Techno)) == 0 // +0x14
			|| object->GetOwningHouse()->IsAlliedWith(this); // slot 15
		bool refused = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Carryall.SizeLimit, Carryall.Allowed (Ares 0.2).
			refused = !Library::Gamma2::May_Tote(this, object);
		}
		if (ally && Passengers.FirstPassenger == nullptr && object->WhatAmI() == AbstractType::Unit // +0x118
			&& !refused) {
			action = 17; // Tote
			tote = true;
		}
	}
	if (!tote) {
		if (action == 0) {
			CoordStruct where;
			object->GetCoords(&where); // slot 18
			CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			action = MouseOverCell(&cell, false, ignoreForce); // slot 28
		}
		if (action == 4) { // Self_Deploy
			if (Passengers.NumPassengers == 0) { // +0x114
				action = 0;
			}
		} else if (action == 5 && self->GetWeapon(0)->WeaponType == nullptr) { // Attack; slot 254
			action = 0;
		}
	}
	if (Owner->IsControlledByCurrentPlayer() && action == 7 && object->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(const_cast<ObjectClass *>(object));
		BuildingTypeClass * const dockType = building->Type; // +0x520
		// LIBRARY Gamma7 (Ares 0.A): any building of its Dock= list.
		if (Library::Points ? Library::Gamma7::Dock_Cursor(Type, dockType, dockType->UnitRepair)
							: dockType->UnitRepair) { // +0x16A9
			action = 31; // NoEnter
			DynamicVectorClass<BuildingTypeClass *> const & docks = Type->Dock; // +0x3E8
			for (int i = 0; i < docks.Count; ++i) {
				if (docks.Items[i] == dockType) {
					if (building->HasFreeLink(this) && building->Passengers.FirstPassenger == nullptr // 0x65ADF0; +0x118
						&& self->SendCommand(RadioCommand::QueryCanEnter, building) == RadioCommand::AnswerPositive) { // slot 158
						action = 3; // Enter
					}
					break;
				}
			}
		}
	}
	if (Type->Carryall && action == 17) {
		CellStruct cell;
		object->GetMapCoords(&cell); // slot 110
		CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
		if (cell.X != none.X || cell.Y != none.Y) {
			ObjectClass * const there = MapClass::Instance.GetCellAt(cell)->GetBuilding(); // 0x5657A0; 0x47C520
			if (there != nullptr && static_cast<BuildingClass *>(there)->Type->WeaponsFactory) { // +0x520, +0x16BD
				return 0;
			}
		}
		return action;
	}
	if (action == 2) { // NoMove
		if (object->IsDisguised() && object->GetDisguiseHouse(true) == nullptr) { // slots 49, 52
			ObjectTypeClass const * const disguise = object->GetDisguise(true); // slot 51, unchecked
			bool overlay = false;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftMouseNoDisguise: the executable asks a null
				// disguise its kind (a fault); this takes it as no overlay
				// type.
				overlay = disguise != nullptr && disguise->WhatAmI() == AbstractType::OverlayType;
			} else {
				overlay = disguise->WhatAmI() == AbstractType::OverlayType;
			}
			if (overlay) {
				return 1; // Move
			}
		}
		return action;
	}
	if (action == 5 && object->GetType()->Immune) { // slot 34; +0x233
		return 2; // NoMove
	}
	return action;
}

// gamemd 0x4165C0 AircraftClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState AircraftClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	DamageState const result = FootClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse); // 0x4D7330
	if (result == DamageState::PostMortem) {
		return DamageState::PostMortem;
	}
	if (result == DamageState::NowDead) {
		Destroyed(nullptr); // slot 238
		DynamicVectorClass<AnimTypeClass *> const & explosion = Type->Explosion; // +0x6C4; +0x72C
		if (explosion.Count > 0) {
			// The draw divided unsigned (divl).
			unsigned const pick = static_cast<unsigned>(ScenarioClass::Instance->Random.Random())
				% static_cast<unsigned>(explosion.Count); // +0x218; 0x65C780
			CoordStruct coords;
			GameNew<AnimClass>(explosion.Items[pick], *GetTargetCoords(&coords), 0, 1, 0x600u, 0, false); // slot 41; 0x421EA0
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 PreventCrewEscape=, PreventPassengerEscape=
			// (Phobos 0.5): no crew, no pilots; no passenger out.
			bool const crewless = preventPassengerEscape
				|| Library::Delta6::Escape_Prevented(warhead, Library::Delta6::EscapeCrew);
			// LIBRARY Beta2 Crewed= aircraft (NPatch SE): one of its crew
			// down by parachute.
			Library::Beta2::Aircraft_Crew(this, crewless);
			// LIBRARY Gamma1 Survivor.* (Ares 0.1): the passengers by
			// their chance and the pilots, down by parachute.
			if (!ignoreDefenses && !Library::Delta6::Escape_Prevented(warhead, Library::Delta6::EscapePassenger)) {
				Library::Gamma1::Passengers_Escape(this, attacker, false);
			}
			if (!crewless) {
				Library::Gamma1::Pilots(this, attacker, false);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 Crashable= on aircraft (Ares 0.4): no, gone
			// in the air. LIBRARY Beta4 Explodes=yes (NPatch Extended).
			if (Library::Gamma4::Explodes_In_Air(Type) || Library::Beta4::Explodes_In_Air(Type)) {
				UnInit(); // slot 62
				return result;
			}
		}
		if (!Crash(attacker)) { // slot 247
			UnInit(); // slot 62
		}
	}
	return result;
}


// gamemd 0x417CA0 AircraftClass::ClickedMission(Mission, ObjectClass *, CellClass *, CellClass *)
bool AircraftClass::ClickedMission(Mission mission, AbstractClass * target, AbstractClass * targetCell, AbstractClass * nearestCell)
{
	return TechnoClass::ClickedMission(mission, target, targetCell, nearestCell); // 0x6FFBE0
}

// gamemd 0x41BC30 AircraftClass::Receive_Notice(int, int) (?)
bool AircraftClass::Receive_Notice(int code, int value)
{
	// The executable never reads its two stack arguments.
	(void)code;
	(void)value;
	if (!IsAttackedByLocomotor) { // +0x6AD
		return false;
	}
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	int const strength = rules->CurrentStrengthDamage ? Health : Type->Strength; // +0xF68; +0x6C; +0x6C4, +0xA0
	// fild, fmul DWORD (the float multiplier), _ftol.
	int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(strength), rules->FallingDamageMultiplier)); // +0xF64
	if (damage < 0) {
		damage = 0;
	}
	TechnoClass * const firer = BeingManipulatedBy != nullptr ? BeingManipulatedBy : this; // +0x428
	// The first bullet (CreateBullet takes the target in EDX: the
	// aircraft; the projectile of DeathWeapon, +0xFDC, +0xA0, is read
	// unchecked).
	BulletClass * bullet = rules->DeathWeapon->Projectile->CreateBullet(this, firer, damage, rules->C4Warhead, 0,
		true); // +0xFA8; 0x46B050
	CoordStruct center;
	CoordStruct ground = *GetCoords(&center); // slot 18
	ground.Z -= GetHeight();                  // slot 114
	if (bullet != nullptr) {
		bullet->Limbo();          // slot 53
		bullet->Detonate(ground); // 0x4690B0
		bullet->Release();        // IUnknown slot 2
	}
	if (BeingManipulatedBy != nullptr) {
		RegisterDestruction(BeingManipulatedBy); // slot 56
	} else if (ChronoWarpedByHouse != nullptr) { // +0x42C
		RegisterKill(ChronoWarpedByHouse); // slot 57
	}
	CoordStruct const at = *GetCoords(&center);
	// The rules read again for the second.
	bullet = RulesClass::Instance->DeathWeapon->Projectile->CreateBullet(this, firer, damage,
		RulesClass::Instance->C4Warhead, 0, true);
	if (bullet != nullptr) {
		bullet->Limbo();
		bullet->Detonate(at);
		bullet->Release();
	}
	UnInit(); // slot 62
	return true;
}
