#include "unit/unitclass.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/gamma3.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// NearByLocation's and slot 193's "nothing": the file-static zero cell at
// 0xB1CFB8 (never written).
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba;
}

// At or below the rules' ConditionYellow (fcomp and test 0x41: a NaN
// health counts as damaged).
bool Damaged(BuildingClass const & building)
{
	return !(building.GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // 0x5F5C60; 0x8871E0 +0x1700
}

// The locomotor's Is_Moving (ILocomotion slot 4). The original raises a
// COM error (0x7DC720, E_POINTER) when there is no locomotor; here no
// locomotor counts as not moving.
bool LocomotorMoving(UnitClass & unit)
{
	return unit.Locomotor != nullptr && unit.Locomotor->Is_Moving(); // +0x674
}

// The answer when the mission has nothing sooner to do: the mission's
// Rate times 900 (chopped, _ftol) plus 0 to 2 from the scenario's
// generator, drawn after the rate is read.
int Delay(UnitClass & unit)
{
	int const rate = FPU::Ftol(FPU::Chop_Multiply(unit.GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	return rate + ScenarioClass::Instance->Random.RandomRanged(0, 2); // scenario +0x218; 0x65C7E0
}

// The building in the neighbouring cell in direction 6 (AdjacentCell[6],
// the words at 0x89F6A0): where a harvester docked at a refinery has it.
BuildingClass * DockBuilding(UnitClass & unit)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 DockUnloadCell= (Ares 3.0): a dock moved by the
		// key is the linked one, wherever it stands.
		if (BuildingClass * const dock = Library::Gamma12::Dock_Of(&unit)) {
			return dock;
		}
	}
	CellStruct here;
	unit.GetMapCoords(&here); // slot 110
	CellStruct const & step = Unsorted::AdjacentCell[6];
	CellStruct const cell{static_cast<short>(here.X + step.X), static_cast<short>(here.Y + step.Y)};
	return static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding()); // 0x5657A0; 0x47C520
}

// The refinery stops: its Production animation (a Refinery type only),
// MissionStatus 4, and its Special animation taken away when it has one.
void StopDumping(UnitClass & unit, BuildingClass & refinery)
{
	if (refinery.Type->Refinery) { // +0x520; +0x16BB
		refinery.PlayAnimOfSlot(BuildingAnimSlot::Production, Damaged(refinery), false, 0); // 0x451750
	}
	unit.MissionStatus = 4; // +0xBC
	if (refinery.Anims[static_cast<int>(BuildingAnimSlot::Special)] != nullptr) { // +0x584
		refinery.DestroyNthAnim(BuildingAnimSlot::Special); // 0x451E40
	}
}

// Done at the refinery: Unloading cleared; with a Destination and a
// queued mission other than Harvest, the vehicle stops (when moving) and
// takes its next mission when it may; otherwise Harvest is queued and,
// when it may, the radio link is let go (NotifyUnlink) and the next
// mission taken.
void LeaveDock(UnitClass & unit)
{
	unit.Unloading = false; // +0x6D1
	if (unit.Destination != nullptr && unit.QueuedMission != Mission::None // +0x5A4, +0xB4
		&& unit.QueuedMission != Mission::Harvest) {
		if (LocomotorMoving(unit)) {
			unit.StopMoving(); // slot 320
		}
		if (unit.ReadyToNextMission()) { // slot 128
			unit.NextMission(); // slot 123
		}
		return;
	}
	unit.QueueMission(Mission::Harvest, false); // slot 122
	if (unit.ReadyToNextMission()) {
		if (unit.HasAnyLink()) { // 0x65AE30
			unit.SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		}
		unit.NextMission();
	}
}

// Passenger unloading, MissionStatus 3: the first passenger (beyond the
// NonPassengerCount kept aboard) is put out. See UnitClass::Mission_Unload.
int UnloadPassenger(UnitClass & unit)
{
	if (unit.Passengers.NumPassengers <= unit.NonPassengerCount) { // +0x114, +0x6E4
		unit.MissionStatus = 4;
		return Delay(unit);
	}
	FootClass * const passenger = unit.RemoveFirstPassenger(); // 0x4DE710
	if (passenger == nullptr) {
		return Delay(unit);
	}
	// The direction behind the body, of 8: the facing plus 0x7FFF (a
	// word), its top four bits rounded to three. (The original shifts the
	// whole stack dword; only the low three bits are used, and the word
	// above cannot reach them.)
	unsigned const behind = static_cast<unsigned short>(unit.PrimaryFacing.Current().Raw + 0x7FFF); // +0x388; 0x4C93D0
	int const base = static_cast<int>(((behind >> 12) + 1) >> 1);
	// The cell two steps out is wanted first (farFirst); after a whole
	// turn without one, the search starts again from the second direction
	// (quirk kept: the first is not tried again) and one step out does.
	bool farFirst = true;
	CellStruct nearCell{};
	CellStruct farCell{};
	int dir = 0;
	bool found = false;
	for (int i = 0; i < 8; ++i) {
		dir = (base + i) & 7;
		CellStruct here;
		unit.GetMapCoords(&here); // slot 110, each turn
		CellStruct const & step = Unsorted::AdjacentCell[dir]; // 0x89F688
		nearCell = CellStruct{static_cast<short>(here.X + step.X), static_cast<short>(here.Y + step.Y)};
		farCell = CellStruct{static_cast<short>(nearCell.X + step.X), static_cast<short>(nearCell.Y + step.Y)};
		// Slot 107 of the passenger, at the transport's level, from no
		// cell, alt set; 0 is "free".
		bool const farFree = passenger->IsCellOccupied(MapClass::Instance.GetCellAt(farCell), static_cast<FacingType>(dir),
			unit.GetCellLevel(), nullptr, true) == 0; // 0x5F5F00
		bool const nearFree = passenger->IsCellOccupied(MapClass::Instance.GetCellAt(nearCell), static_cast<FacingType>(dir),
			unit.GetCellLevel(), nullptr, true) == 0;
		if (nearFree && (farFree || !farFirst)) {
			// Never onto a bridge head.
			if ((MapClass::Instance.GetCellAt(nearCell)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) { // +0x140
				found = true;
				break;
			}
			continue;
		}
		if (farFirst && i + 1 == 8) {
			farFirst = false;
			i = 0; // the loop's ++i makes it 1
		}
	}
	if (found) {
		++Unsorted::ScenarioInit; // 0xA8E7AC
		CoordStruct at{nearCell.X * 256 + 128, nearCell.Y * 256 + 128, 0};
		if (passenger->WhatAmI() == AbstractType::Infantry) { // slot 11
			CoordStruct spot;
			at = *MapClass::PickInfantrySublocation(&spot, at, false); // 0x4ACA10
		} else {
			// A vehicle goes to the nearest place its speed type may stand
			// (1 x 1, bridges allowed, the zero cell as "near"), at that
			// cell's centre, height 0.
			CellStruct const none{0, 0};
			CellStruct result;
			nearCell = *MapClass::Instance.NearByLocation(result, nearCell, passenger->GetTechnoType()->SpeedType, -1, // slot 33; +0x67C
				static_cast<MovementZone>(0), false, 1, 1, false, false, false, true, none, false, false); // 0x56DC20
			CoordStruct centre;
			MapClass::Instance.GetCellAt(nearCell)->GetCoords(&centre); // slot 18
			at = CoordStruct{static_cast<short>(centre.X / 256) * 256 + 128, static_cast<short>(centre.Y / 256) * 256 + 128, 0};
		}
		// ((dir << 13 as a word) >> 7, plus 1, halved): dir times 32.
		bool const placed = passenger->Unlimbo(at, static_cast<DirType>(dir << 5)); // slot 54
		--Unsorted::ScenarioInit;
		if (placed) {
			if (unit.Type->OpenTopped) { // +0x6C4; +0x5E4
				unit.ExitedOpenTopped(passenger); // 0x7104A0
			}
			if (unit.Type->OpenTopped && unit.Owner != passenger->Owner) { // +0x21C
				passenger->SetTarget(nullptr); // slot 242
			}
			passenger->Transporter = nullptr; // +0x11C
			passenger->QueueMission(Mission::Move, false);
			passenger->SetDestination(MapClass::Instance.GetCellAt(farFirst ? farCell : nearCell), true); // slot 288
			if (unit.Team != nullptr) { // +0x5D4
				unit.Team->AddMember(passenger, false); // 0x6EA500
			}
			int const sound = unit.GetTechnoType()->LeaveTransportSound; // +0x568
			if (sound != -1) {
				CoordStruct const where = unit.Location; // +0x9C, copied
				VocClass::PlayAtPos(sound, where, 0); // 0x750E20
			}
			return Delay(unit);
		}
	}
	// Nowhere to go, or Unlimbo refused: back aboard.
	unit.Passengers.AddPassenger(passenger); // +0x114; 0x4733A0
	if (unit.GetTechnoType()->Gunner) { // +0x805
		unit.ReceiveGunner(passenger); // slot 309
	}
	passenger->Undiscover(); // slot 71
	return Delay(unit);
}

// A transport with passenger room (the type's Passengers above 0).
int UnloadTransport(UnitClass & unit)
{
	switch (unit.MissionStatus) { // +0xBC; jump table 0x73E5C0
	case 0: {
		if (LocomotorMoving(unit)) {
			return 10;
		}
		CellStruct here;
		unit.GetMapCoords(&here);
		CellClass * const cell = MapClass::Instance.GetCellAt(here);
		if (unit.Destination == nullptr && cell->Land == LandType::Water) { // +0xEC
			// On water: first to the nearest dry place for speed type 2
			// (1 x 1, bridges allowed, the zero cell as "near").
			CellStruct position;
			unit.GetMapCoords(&position);
			CellStruct const none{0, 0};
			CellStruct result;
			CellStruct const shore = *MapClass::Instance.NearByLocation(result, position, 2, -1, static_cast<MovementZone>(0),
				false, 1, 1, false, false, false, true, none, false, false);
			unit.SetDestination(MapClass::Instance.GetCellAt(shore), true); // slot 288
			return 10;
		}
		int const count = unit.Passengers.NumPassengers; // +0x114
		CellStruct exit;
		int const face = unit.vt_entry_304(nullptr, &exit); // slot 193
		if (count != 0 && !IsZeroCell(exit)) {
			bool keep = unit.HasMultipleTurrets(); // 0x70DC60
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 (0.3): only a Gunner=yes type keeps its
				// last passenger.
				keep = Library::Gamma3::Keeps_Last_Passenger(&unit, keep);
			}
			if (keep) {
				unit.NonPassengerCount = count == 1 ? 0 : 1; // +0x6E4
			}
			// The body turns toward the way out (face of 8, as a word
			// << 13). The original pushes the stack dword the word was
			// stored in; its high half is padding here.
			DirStruct turn{};
			turn.Raw = static_cast<unsigned short>(face << 13);
			if (unit.Locomotor != nullptr) { // COM error in the original
				unit.Locomotor->Do_Turn(turn); // ILocomotion slot 19
			}
			unit.MissionStatus = 1;
			return 1;
		}
		unit.QueueMission(Mission::Guard, false);
		return Delay(unit);
	}
	case 1:
		if (!unit.unknown_bool_6AF) { // +0x6AF
			unit.MissionStatus = 3;
			return 1;
		}
		return Delay(unit);
	case 3:
		return UnloadPassenger(unit);
	case 4:
		unit.QueueMission(Mission::Guard, false);
		unit.unknown_bool_B8 = true; // +0xB8
		return Delay(unit);
	default: // 2, and anything above 4
		return Delay(unit);
	}
}

// A harvester or weeder at its refinery.
int UnloadHarvester(UnitClass & unit)
{
	if (!unit.HasAnyLink()) {
		unit.EnterIdleMode(false, true); // slot 289
		unit.Unloading = false;
		if (LocomotorMoving(unit)) {
			unit.StopMoving();
		}
		if (unit.ReadyToNextMission()) {
			unit.NextMission();
		}
		return 1;
	}
	// Facing direction 64 of 256 (0x4000) first; while the turret is
	// still turning (+0x6AF) the turn is not asked for.
	unsigned const facing = unit.PrimaryFacing.Current().Raw;
	unsigned toward = 0x4000;
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 DockUnloadFacing= (Ares 3.0), the linked dock's.
		toward = Library::Gamma12::Dock_Facing(unit.GetNthLink(0), toward);
	}
	if ((((facing >> 7) + 1) & 0x1FE) != (toward >> 7)) {
		if (!unit.unknown_bool_6AF) {
			DirStruct dock{};
			dock.Raw = static_cast<unsigned short>(toward); // the high half is padding here (a stack word in the original)
			if (unit.Locomotor != nullptr) { // COM error in the original
				unit.Locomotor->Do_Turn(dock);
			}
		}
		return 5;
	}
	if (!unit.Unloading) {
		unit.Animation.Value = 0;                                // +0xF8
		unit.Unloading = true;
		unit.Animation.Rate = 1;                                 // +0x10C
		unit.Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
		// (+0x104, the timer's clock word, takes an uninitialized stack
		// word in the original; left alone here.)
		unit.Animation.Timer.TimeLeft = 1;                       // +0x108
		if (unit.Type->Harvester) { // +0xE0E
			if (BuildingClass * const refinery = DockBuilding(unit)) {
				refinery->PlayAnimOfSlot(BuildingAnimSlot::PreProduction, Damaged(*refinery), false, 0);
			}
		}
		unit.MissionStatus = 3;
		return Delay(unit);
	}
	if (unit.MissionStatus == 4) {
		if (!unit.Type->Weeder) { // +0xE0F
			// Wait while the refinery still plays its Production animation.
			BuildingClass * const refinery = DockBuilding(unit);
			if (refinery != nullptr && refinery->Type->Refinery
				&& refinery->Anims[static_cast<int>(BuildingAnimSlot::Production)] != nullptr) { // +0x57C
				return 1;
			}
		}
		LeaveDock(unit);
		return Delay(unit);
	}
	if (unit.MissionStatus != 3) {
		return Delay(unit);
	}
	BuildingClass * const refinery = DockBuilding(unit);
	if (refinery == nullptr) {
		if (unit.HasAnyLink()) {
			unit.SendToFirstLink(RadioCommand::NotifyUnlink);
		}
		unit.QueueMission(Mission::Harvest, true);
		return Delay(unit);
	}
	// A load is dumped each time the animation count reaches
	// HarvesterDumpRate x 900 (chopped; a NaN limit dumps too).
	double dumpRate = RulesClass::Instance->HarvesterDumpRate; // +0x1528
	if constexpr (Library::Points) {
		// LIBRARY Delta6 a VehicleType's HarvesterDumpRate= (Phobos 0.5).
		dumpRate = Library::Delta6::Harvester_Dump_Rate(unit.Type, dumpRate);
	}
	double const dumpAt = FPU::Chop_Multiply(dumpRate, 900.0);
	if (!(dumpAt > static_cast<double>(unit.Animation.Value))) {
		refinery->UpdateRefinerySmokeSystems(); // slot 282
		if (refinery->Anims[static_cast<int>(BuildingAnimSlot::Special)] == nullptr) {
			refinery->PlayAnimOfSlot(BuildingAnimSlot::Special, Damaged(*refinery), false, 0);
		}
		int const slot = unit.Tiberium.FirstUsedSlot(); // +0x33C; 0x6C9820
		HouseClass * const house = refinery->GetOwningHouse(); // slot 15
		int purifiers = house->NumOrePurifiers; // +0x538C
		if (!house->IsHumanPlayer && SessionClass::Instance.GameMode != 0) { // +0x1EC; 0xA8B238
			// The AI's virtual purifiers for its difficulty. The original
			// reads the entry unchecked; an index outside the list adds
			// nothing here.
			DynamicVectorClass<int> const & virtuals = RulesClass::Instance->AIVirtualPurifiers; // +0x1320
			int const difficulty = house->AIDifficulty; // +0x184
			if (difficulty >= 0 && difficulty < virtuals.Count) {
				purifiers += virtuals.Items[difficulty];
			}
		}
		float amount = slot != -1 ? unit.Tiberium.GetAmount(slot) : 0.0f; // 0x6C9680
		if constexpr (Library::Points) {
			// LIBRARY Delta6 HarvesterDumpAmount= (Phobos 0.5): at most
			// that much a dump.
			amount = Library::Delta6::Harvester_Dump_Amount(unit.Type, amount);
		}
		// fild purifiers, fmul PurifierBonus, fmul amount, fstp DWORD.
		float const bonus = FPU::Chop_To_Float(FPU::Chop_Multiply(
			FPU::Chop_Multiply(static_cast<double>(purifiers), RulesClass::Instance->PurifierBonus), amount)); // +0xF3C
		bool empty = slot == -1;
		if (!empty) {
			float const removed = unit.Tiberium.RemoveAmount(amount, slot); // 0x6C96B0
			if (removed > 0.0f) {
				if (unit.Type->Weeder) {
					// Quirk kept: the weed goes to the weeder's own house,
					// not the building's.
					unit.Owner->GiveWeed(FPU::Ftol(removed), slot); // 0x4F9700
				} else {
					if constexpr (Library::Points) {
						// LIBRARY Delta4 DisplayIncome= (Phobos 0.4).
						Library::Delta4::Income_Start(refinery);
					}
					if constexpr (Library::Points) {
						// LIBRARY Gamma5 Refinery.UseStorage= (Ares 0.5): into
						// the house's storage; the purifiers' bonus below
						// still goes to the bank.
						if (!Library::Gamma5::Store_Tiberium(refinery, removed, slot)) {
							house->GiveTiberium(removed, slot);
						}
					} else {
						house->GiveTiberium(removed, slot); // 0x4F9610
					}
					if (bonus > 0.0f) {
						house->GiveTiberium(bonus, slot);
					}
					if constexpr (Library::Points) {
						Library::Delta4::Income_Shown(refinery);
					}
				}
				unit.Animation.Value = 0;
			} else {
				empty = true;
			}
		}
		if (empty) {
			StopDumping(unit, *refinery);
		}
	}
	if (unit.Destination != nullptr && unit.QueuedMission != Mission::None && unit.QueuedMission != Mission::Harvest) {
		StopDumping(unit, *refinery);
	}
	return 1;
}

} // namespace

// The vehicle unloads. In a bunker (BunkerLinkedItem): the bunker
// building in its cell, if any, is emptied (EmptyBunker), then as a
// vehicle without passenger room (Delta 6: as one with no deploy). A transport (type Passengers above 0)
// runs MissionStatus 0 to 4:
//   0  still while the locomotor moves (10). On water without a
//      Destination: first to the nearest dry cell (10). Otherwise, with
//      passengers and a way out (slot 193), a multi-turret vehicle keeps
//      one passenger aboard (NonPassengerCount 1, 0 with only one), the
//      body turns toward the way out, status 1 (answer 1); none: Guard.
//   1  status 3 once the turret is done turning (unknown_bool_6AF).
//   3  one passenger out: behind the vehicle first, then clockwise, a
//      neighbour the passenger may enter, not a bridge head, whose next
//      cell further out is free as well (after a full turn: any).
//      Infantry stand at a free spot of the cell; vehicles at the nearest
//      cell their speed type may use. Unlimboed (ScenarioInit raised)
//      facing away, leaves an open-topped transport (its target dropped
//      when of another house), moves to the far cell (the near one after
//      the full turn), joins the team, LeaveTransportSound plays. No cell,
//      or Unlimbo failing: back aboard (a Gunner type's gunner seat told).
//      Status 4 once only NonPassengerCount remain.
//   4  Guard queued, unknown_bool_B8 set.
// Without passenger room a DeployFire type that is not a simple deployer
// targets its own cell and fires weapon 0 when it may (answer 14 to 16).
// Otherwise: a harvester or weeder at the refinery cell (direction 6)
// faces 0x4000, starts its unloading animation (the refinery its
// PreProduction animation), then every HarvesterDumpRate x 900 counts
// gives its first stored kind to the refinery's house (with the
// purifier bonus: NumOrePurifiers, plus the AI's virtual ones in a
// multiplayer game, times PurifierBonus) with the refinery's smoke and
// Special animation; empty, the refinery plays Production and the unit
// leaves (Harvest). A DeploysInto type moves off its links and deploys
// (TryToDeploy), queuing Hunt (a computer player's, multiplayer) or Guard
// when it cannot. A simple deployer deploys or undeploys (answer 1 while
// that runs, else Guard). The rest is FootClass's (MissionClass's body).
// Otherwise the answer is Rate x 900 plus 0 to 2.
// gamemd 0x73D630 UnitClass::Mission_Unload()
int UnitClass::Mission_Unload()
{
	// LIBRARY Delta6 (Phobos 0.5's fix): a harvester or weeder linked to a
	// building (its dock) unloads its load there whatever its Passengers=
	// or DeployFire=; gamemd lets out passengers or fires instead, and the
	// load never goes. Unlinked (a deploy order) as gamemd.
	bool docked = false;
	if constexpr (Library::Points) {
		docked = Library::Delta6::In_Series() && (Type->Harvester || Type->Weeder) && HasAnyLink() // +0xE0E, +0xE0F; 0x65AE30
			&& GetNthLink(0) != nullptr && GetNthLink(0)->WhatAmI() == AbstractType::Building; // 0x65AD30
	}
	if (BunkerLinkedItem != nullptr) { // +0x2E4
		if (GetCell()->GetBuilding() != nullptr) { // slot 111; 0x47C520
			static_cast<BuildingClass *>(GetCell()->GetBuilding())->EmptyBunker(); // asked again; 0x4595C0
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): out of the bunker, not on to
			// its own deploy.
			if (Library::Delta6::Bunker_Unload_Only()) {
				return FootClass::Mission_Unload(); // 0x4DA2B0
			}
		}
	} else if (docked) {
		return UnloadHarvester(*this);
	} else if (Type->Passengers > 0 // +0x6C4; +0x5E0
		// LIBRARY Delta6 Deploy.SkipPassengerUnload=, Deploy.NoPassenger=
		// (Phobos 0.5): on to its other deploy.
		&& !(Library::Points && Library::Delta6::Skips_Passengers(this))) {
		return UnloadTransport(*this);
	} else if (Type->DeployFire && !Type->IsSimpleDeployer) { // +0x6AC, +0xE13
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): a burrowed unit comes up first.
			if (Library::Delta4::Emerges_First(this)) {
				return 10;
			}
			// LIBRARY Delta2 (Phobos 0.2): DeployFireWeapon=, FireOnce=, a stop.
			int delay = 0;
			if (Library::Delta2::Deploy_Fire(this, delay)) {
				return delay;
			}
		}
		CellStruct here;
		GetMapCoords(&here);
		SetTarget(MapClass::Instance.GetCellAt(here)); // slot 242
		if (GetFireError(Target, 0, true) == 0) { // slot 240; +0x2B4; FireError OK
			Fire(Target, 0); // slot 243
		}
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + 14;
	}

	if ((Type->Harvester || Type->Weeder) // +0xE0E, +0xE0F
		// LIBRARY Delta6 (Phobos 0.5): a harvester's IsSimpleDeployer= or
		// DeploysInto=; Deploy.NoTiberium=.
		&& !(Library::Points && Library::Delta6::Harvester_Deploys(this))) {
		return UnloadHarvester(*this);
	}
	if (Type->DeploysInto == nullptr) { // +0x404
		if (Type->IsSimpleDeployer) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a burrowed unit comes up first.
				if (Library::Delta4::Emerges_First(this)) {
					return 10;
				}
			}
			if (Deployed) { // +0x6E0
				Undeploy(); // 0x739CD0
			} else {
				Deploy(); // 0x739AC0
			}
			if (Deploying || Undeploying || InAir) { // +0x6E1, +0x6E2, +0x134
				return 1;
			}
			QueueMission(Mission::Guard, false);
			NextMission();
		}
		return FootClass::Mission_Unload(); // 0x4DA2B0
	}
	switch (MissionStatus) {
	case 0:
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		PathDirections[0] = -1;                      // +0x5E0
		MissionStatus = 1;
		[[fallthrough]];
	case 1:
		if (LocomotorMoving(*this)) {
			if (QueuedMission != Mission::None && QueuedMission != Mission::Unload) {
				NextMission();
			}
			break;
		}
		TryToDeploy(); // 0x7393C0
		if (IsAlive) { // +0x90
			if (IsDeploying) { // +0x68C
				MissionStatus = 2;
			} else if (!Owner->IsControlledByHuman() && SessionClass::Instance.GameMode != 0) { // 0x50B730
				QueueMission(Mission::Hunt, false);
			} else {
				QueueMission(Mission::Guard, false);
			}
		}
		break;
	case 2:
		if (IsDeploying) {
			if (!TryToDeploy() && Destination != nullptr) {
				IsDeploying = false;
			}
		} else {
			EnterIdleMode(false, true); // slot 289
			NextMission();
		}
		break;
	default:
		break;
	}
	return Delay(*this);
}
