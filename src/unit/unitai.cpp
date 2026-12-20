// UnitClass::Update (wave 21a, foundation pass): one logic frame of a
// vehicle, read in the disassembly of 0x7360C0.
#include "unit/unitclass.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/alpha8.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x7360C0 UnitClass::Update()
void UnitClass::Update()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 the Hunter Seeker (1.10): at its target it fires
		// its Suicide Primary; without one it destroys itself.
		if (Library::Alpha8::Hunter_Seeker_Update(this)) {
			return;
		}
		// LIBRARY Gamma6 the Hunter Seeker (Ares 0.7): another target when
		// its own is gone; within HunterSeeker.DetonateProximity= it
		// detonates.
		if (Library::Gamma6::Hunter_Update(this)) {
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Operator= (Ares 0.1): off without its operator.
		Library::Gamma1::Operate(this);
		// LIBRARY Gamma2 PoweredBy= (Ares 0.2): off without a working
		// listed building.
		Library::Gamma2::Power_By(this);
	}
	// LIBRARY Gamma6 (Ares 0.7): only an unpowered unit sparks.
	if (IsDeactivated() && !(Library::Points && Library::Gamma6::No_Sparks(this))) { // 0x70FBD0
		// Sparks when (X / 10 + the frame + (Y / 10) * 65536 + the id) is a
		// multiple of 30 (each division toward zero; the sum wraps).
		CoordStruct const at = Location; // +0x9C
		int const id = Fetch_ID(); // the IRTTITypeInfo interface's slot 4
		unsigned const sum = static_cast<unsigned>(at.X / 10)
			+ (static_cast<unsigned>(Unsorted::CurrentFrame) + (static_cast<unsigned>(at.Y / 10) << 16))
			+ static_cast<unsigned>(id); // 0xA8ED84
		if (static_cast<int>(sum) % 30 == 0) {
			Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230, +0x218
			int const alongY = random.RandomRanged(-100, 100); // 0x65C7E0
			int const alongX = random.RandomRanged(-100, 100);
			CoordStruct const spark{at.X + alongX, at.Y + alongY, at.Z};
			CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
			// operator new(0x100), then the constructor (0x62DC50).
			GameNew<ParticleSystemClass>(RulesClass::Instance->DefaultSparkSystem, spark, nullptr, nullptr, nowhere,
				nullptr); // 0x8871E0, +0x1020
		}
	}
	if (DrainTarget != nullptr && Unsorted::CurrentFrame % 16 == 2) { // +0x1CC
		ObjectClass const * const building = GetCell()->GetBuilding(); // slot 111; 0x47C520
		if (building != DrainTarget) {
			StopDraining(); // 0x70FE50
		}
	}
	if (DrainAnim != nullptr && DrainTarget == nullptr) { // +0x1D4
		StopDraining();
	}
	if (TemporalTargetingMe != nullptr) { // +0x278
		TemporalTargetingMe->Update(); // slot 23
	}
	// LIBRARY Delta4 ChronoSparkleDisplayDelay= (Phobos 0.4).
	if ((IsBeingWarpedOut() || IsWarpingIn()) // slots 117, 118
		&& Unsorted::CurrentFrame % (Library::Points ? Library::Delta4::Sparkle_Delay() : 24) == 0
		&& RulesClass::Instance->ChronoSparkle1 != nullptr) { // +0x344
		// operator new(0x1C8) first; the type read again for the
		// constructor (0x421EA0).
		CoordStruct const sparkle{Location.X + 0x78, Location.Y + 0x78, Location.Z};
		GameNew<AnimClass>(RulesClass::Instance->ChronoSparkle1, sparkle, 0, 1, 0x600u, 0, false);
	}
	if (IsWarpingIn() || (IsBeingWarpedOut() && IsImmobilized)) { // +0x27C
		// A missing locomotor is _com_issue_error(E_POINTER) in the
		// original; here nothing is processed.
		if (Locomotor != nullptr) { // +0x674
			Locomotor->Process(); // ILocomotion slot 16
		}
		if (!IsAlive) { // +0x90
			return;
		}
	}
	if ((IsWarpingIn() && TemporalTargetingMe != nullptr) || IsBeingWarpedOut()) {
		if (Target != nullptr) { // +0x2B4
			SetTarget(nullptr); // slot 242
		}
		if (Destination != nullptr) { // +0x5A4
			SetDestination(nullptr, true); // slot 288
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the hover dropped.
			Library::Delta4::Hover_Off(this);
		}
		return;
	}
	if (DeathFrameCounter != -1) { // +0x6D8
		int const counter = DeathFrameCounter;
		DeathFrameCounter = counter + 1;
		if (counter >= Type->MaxDeathCounter) { // +0x6C4, +0xE38
			Explode();          // 0x738680
			Mark(MarkType::Up); // slot 73
			UnInit();           // slot 62
			return;
		}
	}
	if (TubeIndex >= 0) { // +0x684
		UpdateTube();               // 0x7359F0
		RadarTrackingUpdate(false); // slot 296
		return;
	}
	CurrentFiringFrame = CurrentFiringFrame - 1 < -1 ? -1 : CurrentFiringFrame - 1; // +0x6C0
	if (BuildingTypeClass * const yard = Type->DeploysInto) { // +0x404
		// RulesClass::BuildConst searched (its count read once); a computer
		// player's MCV without construction yards in a multiplayer game
		// hunts (for a place to deploy) unless it hunts or unloads.
		DynamicVectorClass<BuildingTypeClass *> const & yards = RulesClass::Instance->BuildConst; // +0x8AC
		int const count = yards.Count;
		for (int i = 0; i < count; ++i) {
			if (yards.Items[i] != yard) {
				continue;
			}
			if (Owner->AutoBaseBuilding && !Owner->IsControlledByHuman() && SessionClass::Instance.GameMode != 0 // +0x1F3; 0xA8B238
				&& Owner->ConYards.Count == 0 && CurrentMission != Mission::Hunt && CurrentMission != Mission::Unload) { // +0x60; +0xAC
				QueueMission(Mission::Hunt, false); // slot 122
			}
			break;
		}
	}
	if (ReadyToNextMission()) { // slot 128
		NextMission();          // slot 123
	}
	FootClass::Update(); // 0x4DA530
	if (Type->CanDisguise && !Type->PermaDisguise) { // +0xD2F, +0xD30
		UpdateDisguise(); // 0x7468C0
	}
	if (IsSinking) { // +0x3CD
		// LIBRARY Delta6 SinkSpeed= (Phobos 0.5).
		SetLocation(CoordStruct{Location.X, Location.Y,
			Location.Z - (Library::Points ? Library::Delta6::Sink_Speed(this) : 5)}); // slot 109
		if (GetHeight() < -400) { // slot 114
			RegisterDestruction(nullptr); // slot 56
			UnInit();
			return;
		}
		if ((Unsorted::CurrentFrame & 3) == 0) {
			Randomizer & random = ScenarioClass::Instance->Random;
			int const alongY = random.RandomRanged(-170, 170);
			int const alongX = random.RandomRanged(-170, 170);
			int const height = GetHeight();
			CoordStruct const wake{Location.X + alongX, Location.Y + alongY, Location.Z - height};
			// LIBRARY Delta4 Wake.Sinking= (Phobos 0.4).
			GameNew<AnimClass>(Library::Points
					? Library::Delta4::Wake_Of(this, RulesClass::Instance->Wake, Library::Delta4::WakeSinking)
					: RulesClass::Instance->Wake,
				wake, 0, 1, 0x600u, 0, false); // +0x94
		}
	}
	if (!IsAlive) {
		return;
	}
	if (GetCurrentMission() != Mission::Harvest) { // slot 97
		IsHarvesting = false; // +0x6D2
	}
	UpdateFiring();   // 0x736DF0
	// LIBRARY Delta4 (Phobos 0.4): under EMP the turret stands still.
	if (!(Library::Points && Library::Delta4::Emp_Turret(this))) {
		UpdateRotation(); // 0x736990
	}
	if (GetCurrentMission() == Mission::Guard && !MapClass::Instance.CoordinatesLegal(Location) // 0x87F7E8; 0x568350
		&& IsInPlayfield) { // +0x3D5
		// A guard that has left the map's diamond goes for good.
		if (Team != nullptr) { // +0x5D4
			Team->IsLeavingMap = true; // +0x82
		}
		Stun();   // slot 232
		UnInit();
		return;
	}
	if (Type->SmallVisceroid || Type->LargeVisceroid) { // +0xE18, +0xE19
		UpdateVisceroid(); // 0x737180
	}
	Reload(); // slot 265
	if (Type->Passengers > 0 && !UnloadTimer.AreStates00() && GetCurrentMission() != Mission::Unload // +0x5E0; +0x350, 0x4A51D0
		&& SendToFirstLink(RadioCommand::QueryWantEnter) != RadioCommand::AnswerPositive) { // slot 157
		UnloadTimer.StartTimer10(Type->DeployTime); // 0x4A5240; +0x3C8
	}
	if (ReadyToNextMission()) {
		NextMission();
	}
	if (CloakState == 2 && FlagHouseIndex != -1) { // +0x220; +0x6CC
		Reveal(); // slot 63
	}
	if ((Unsorted::CurrentFrame & 0xF) == 0 && (CurrentMission == Mission::Area_Guard || CurrentMission == Mission::Guard)
		&& !Owner->IsControlledByHuman() && QueuedMission == Mission::None && Health < Type->Strength // +0xB4; +0x6C, +0xA0
		&& (ArchiveTarget == nullptr || CurrentMission == Mission::Area_Guard) // +0x218
		&& !Type->Harvester && !Type->Weeder) { // +0xE0E, +0xE0F
		if (BuildingClass * const depot = BuildingClass::FindRepairStation(Owner, this)) { // 0x455DD0
			if (ArchiveTarget == nullptr) {
				SetArchiveTarget(MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})); // 0x565730; 0x70C610
			}
			QueueMission(Mission::Enter, false);
			SetTarget(nullptr);
			SetDestination(depot, true);
		}
	}
	if (Type->Harvester && !Owner->IsControlledByHuman() && Unsorted::CurrentFrame - CurrentMissionStartTime > 300) { // +0xC0
		// A missing locomotor is _com_issue_error(E_POINTER) in the
		// original; here it counts as moving.
		if (Locomotor == nullptr || Locomotor->Is_Moving()) { // ILocomotion slot 4
			return;
		}
		auto * const building = static_cast<BuildingClass *>(
			MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding());
		if (building == nullptr || !building->Type->Refinery) { // +0x520, +0x16BB
			return;
		}
		// Standing on the dock: 3 cells along X and 1 along Y from the
		// refinery's cell (16-bit sums).
		CellStruct dock;
		building->GetMapCoords(&dock); // slot 110
		short dockX = static_cast<short>(dock.X + 3);
		short dockY = static_cast<short>(dock.Y + 1);
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 DockUnloadCell= (Ares 3.0).
			CellStruct const moved = Library::Gamma12::Dock_Cell(building, CellStruct{dockX, dockY});
			dockX = moved.X;
			dockY = moved.Y;
		}
		CellStruct mine;
		GetMapCoords(&mine);
		if (mine.X != dockX || mine.Y != dockY) {
			return;
		}
		ObjectClass * const refinery = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding();
		if (HasAnyLink()) { // 0x65AE30
			SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		}
		CellStruct near;
		NearbyLocation(&near, refinery); // 0x703590
		SetDestination(MapClass::Instance.GetCellAt(near), true); // 0x5657A0; slot 288
		QueueMission(Mission::Move, true);
	}
}
