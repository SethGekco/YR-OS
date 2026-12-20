// UnitClass::Mission_Harvest (slot 137), converted in wave 22a.

#include "unit/unitclass.h"

#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/comholder.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>

namespace {

// NearByLocation's "nothing found" as this function tests it: the
// file-static zero cell at 0xB1CFB8 (X, then Y at 0xB1CFBA).
bool IsNoCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba;
}

// The distance from the dock to the vehicle: the dock's coordinates (slot
// 18) are asked first, then the vehicle's; the differences (vehicle less
// dock) squared and summed on the x87 (exact for map coordinates), the
// square root (0x4CAC40) truncated (0x7C5F00).
int DistanceTo(BuildingClass const * dock, UnitClass const * unit)
{
	CoordStruct there{};
	dock->GetCoords(&there);
	CoordStruct here{};
	unit->GetCoords(&here);
	double const dx = static_cast<double>(here.X - there.X);
	double const dy = static_cast<double>(here.Y - there.Y);
	double const dz = static_cast<double>(here.Z - there.Z);
	return FPU::Ftol(Math::sqrt(dx * dx + dy * dy + dz * dz));
}

// A scan range in leptons as cells: divided by 256 toward zero (cdq; and
// 0xFF; add; sar 8).
int Cells(int leptons)
{
	return leptons / 256;
}

} // namespace

// gamemd 0x73E5E0 UnitClass::Mission_Harvest()
// The harvest mission. Each way that does not answer at once ends in the
// mission rate: Rate (minutes) times 900, chopped (0x5B3A00; +0x10;
// 0x7E27F8; 0x7C5F00), plus 0 to 2 from the scenario's generator
// (0x65C7E0). Quirks kept: in step 0 Guard is queued after Repair or
// Hunt; step 1's full harvester re-reads Harvester for a weeds search
// that cannot happen; the animation timer's clock word (+0x104) takes an
// uninitialized stack word in the original (left alone here, as in
// UnitClass::Deploy).
int UnitClass::Mission_Harvest()
{
	auto const rateAndChance = [this]() {
		int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0));
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay;
	};

	// A slave miner relocates.
	if (Type->ResourceDestination && Type->ResourceGatherer && SlaveManager != nullptr) { // +0x6C4; +0x5ED, +0x5EC; +0x2D8
		SlaveManager->Relocate(); // 0x6B0DB0
		return rateAndChance();
	}
	if (!Type->Harvester && !Type->Weeder) { // +0xE0E, +0xE0F
		return 450;
	}
	if (Type->Dock.Count == 0 && !Owner->IsControlledByHuman()) { // +0x3F8; +0x21C; 0x50B730
		QueueMission(Mission::Guard, false); // slot 122
		return 1;
	}
	// A building of a type it docks at, owned by its house (Type and the
	// count re-read each step).
	bool docks = false;
	for (int i = 0; i < Type->Dock.Count; ++i) {
		if (Owner->OwnedBuildingTypes.GetItemCount(Type->Dock.Items[i]->ArrayIndex) > 0) { // +0x5500; +0x3EC; +0xDF8; 0x49FAE0
			docks = true;
			break;
		}
	}
	if (!docks) {
		QueueMission(Mission::Guard, false);
		return 1;
	}

	bool const teleporter = Type->Teleporter; // +0xCD4, read before the steps
	switch (MissionStatus) { // +0xBC
	case 0: {
		// Look for ore (or weeds). A full harvester (not a weeder) heads
		// for a dock instead. The comparison is unordered-safe as the
		// x87's: NaN counts as less (C0 set).
		// LIBRARY Delta4 (Phobos 0.4): a full weeder docks too.
		if ((!Type->Weeder || (Library::Points && Library::Delta4::Weeder_Docks(this)))
			&& GetStoragePercentage() >= 1.0) { // slot 173; fcompl 0x7E1718
			MissionStatus = 2;
			return 1;
		}
		bool noArchive = true;
		if (ArchiveTarget != nullptr) { // +0x218
			// LIBRARY Delta6 HarvesterScanAfterUnload= (Phobos 0.5): nearer ore.
			SetDestination(Library::Points ? Library::Delta6::Return_Target(this, ArchiveTarget) : ArchiveTarget, true); // slot 288
			SetArchiveTarget(nullptr);           // 0x70C610
			noArchive = false;
		}
		IsHarvesting = false; // +0x6D2
		bool found = false;
		if (Type->Weeder) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a teleporting weeder stops
				// heading off, as a chrono miner does below.
				Library::Delta4::Weeder_Teleport(this);
			}
			// LIBRARY Gamma12 Harvester.LongScan= (Ares 3.0), here and below.
			found = MoveToWeed(Library::Points ? Library::Gamma12::Long_Scan(this, Cells(RulesClass::Instance->TiberiumLongScan)) : Cells(RulesClass::Instance->TiberiumLongScan)); // +0x177C; 0x4DDB90
		} else {
			// The locomotor's class id through its IPersist (0x45A050, then
			// QueryInterface with the id at 0x818858; the temporary holder
			// let go through 0x4B4D50), slot 3, compared as four dwords with
			// Teleport's. The executable raises a COM error (0x7DC720) for a
			// query failure other than E_NOINTERFACE and E_POINTER without
			// a locomotor or its IPersist.
			// FIX UnitHarvestNoPersist: the executable raises those COM
			// errors; this counts them as no teleport locomotor.
			COM::IPersist * persist = nullptr;
			if constexpr (!Fixes::Enabled) {
				if (Locomotor == nullptr) { // +0x674
					ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
				}
			}
			if (Locomotor != nullptr) {
				void * answer = nullptr;
				long const result = ComHolder::Get(&Locomotor)->QueryInterface(LocomotionClass::IID_IPersist, &answer);
				if (result >= 0) {
					persist = static_cast<COM::IPersist *>(answer);
				} else if (!Fixes::Enabled && result != static_cast<long>(0x80004002u)) { // E_NOINTERFACE let pass
					ComSupport::Issue_Error(result);
				}
			}
			if constexpr (!Fixes::Enabled) {
				if (persist == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError); // the holder's operator->
				}
			}
			bool teleport = false;
			if (persist != nullptr) {
				ClassID id{};
				persist->GetClassID(&id); // IPersist slot 3
				teleport = Platform_SameId(id, ClassIds::TeleportLocomotion);
			}
			// A chrono miner with somewhere to go stops heading there.
			if (teleport && Destination != nullptr) { // +0x5A4
				SetDestination(nullptr, true);
			}
			found = MoveToTiberium(Library::Points ? Library::Gamma12::Long_Scan(this, Cells(RulesClass::Instance->TiberiumLongScan)) : Cells(RulesClass::Instance->TiberiumLongScan),
				noArchive); // 0x4DCFE0
			if (persist != nullptr) {
				persist->Release(); // slot 2
			}
		}
		if (found) {
			// On the ore: load, the animation restarted (2 frames a stage).
			IsHarvesting = true;
			Animation.Rate = 2;                                 // +0x10C
			Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
			Animation.Timer.TimeLeft = 2;                       // +0x108
			Animation.Value = 0;                                // +0xF8
			MissionStatus = 1;
			return 1;
		}
		if (Destination == nullptr) {
			if (ArchiveTarget != nullptr) {
				SetDestination(ArchiveTarget, true);
				break;
			}
			// Nothing to harvest: useless; an ore harvester's house is short
			// of ore.
			MissionStatus = 4;
			IsUseless = true; // +0x3D0
			if (Type->Harvester) {
				Owner->IsTiberiumShort = true; // +0x242
			}
			return 105;
		}
		IsUseless = false;
		break;
	}
	case 1: {
		// Loading: the animation's first 9 stages, then Harvesting.
		if (Animation.Rate == 0) {
			Animation.Value = 0;
			int rate = RulesClass::Instance->HarvesterLoadRate; // +0x1520
			if constexpr (Library::Points) {
				// LIBRARY Delta6 a VehicleType's HarvesterLoadRate= (Phobos 0.5).
				rate = Library::Delta6::Harvester_Load_Rate(Type, rate);
			}
			Animation.Rate = rate;
			Animation.Timer.StartTime = Unsorted::CurrentFrame;
			Animation.Timer.TimeLeft = rate;
		}
		if (Animation.Value < 9) {
			return 1;
		}
		if (Harvesting()) { // 0x73D450
			return 1;
		}
		IsHarvesting = false;
		double const stored = GetStoragePercentage(); // slot 173; fcompl 0x7E1718, C3 (NaN counts as equal)
		if ((Type->Harvester || (Library::Points && Library::Delta4::Weeder_Docks(this)))
			&& (stored == 1.0 || std::isnan(stored))) {
			// Full: off to a dock, remembering the best ore near here.
			MissionStatus = 2;
			CellStruct buffer{};
			// LIBRARY Gamma12 Harvester.ShortScan= (Ares 3.0), here and below.
			CellStruct const * const cell = Type->Harvester
				? ScanForTiberium(&buffer, Library::Points ? Library::Gamma12::Short_Scan(this, Cells(RulesClass::Instance->TiberiumShortScan)) : Cells(RulesClass::Instance->TiberiumShortScan), 0) // slot 206; +0x1778
				: SearchForWeeds(&buffer, Library::Points ? Library::Gamma12::Short_Scan(this, Cells(RulesClass::Instance->TiberiumShortScan)) : Cells(RulesClass::Instance->TiberiumShortScan));   // 0x4DD890
			if (IsNoCell(*cell)) {
				SetArchiveTarget(nullptr);
			} else {
				SetArchiveTarget(MapClass::Instance.GetCellAt(*cell)); // 0x5657A0
			}
			return 1;
		}
		bool const found = Type->Harvester
			? MoveToTiberium(Library::Points ? Library::Gamma12::Short_Scan(this, Cells(RulesClass::Instance->TiberiumShortScan)) : Cells(RulesClass::Instance->TiberiumShortScan), false)
			: MoveToWeed(Library::Points ? Library::Gamma12::Short_Scan(this, Cells(RulesClass::Instance->TiberiumShortScan)) : Cells(RulesClass::Instance->TiberiumShortScan));
		if (!found && Destination == nullptr) {
			SetArchiveTarget(nullptr);
			MissionStatus = 2;
			return 1;
		}
		MissionStatus = 1;
		IsHarvesting = true;
		return 1;
	}
	case 2: {
		// Head for a dock. A chrono miner on its way with a dock to go to
		// stops its motion.
		if (Destination != nullptr && teleporter && TryNearestDockBuilding(&Type->Dock, 0, 0) != nullptr) { // slot 330
			AbortMotion(); // 0x4DF0D0
		}
		if (Destination != nullptr) {
			break;
		}
		// A dock near enough (HarvesterTooFarDistance cells, a chrono
		// miner's ChronoHarvTooFarDistance) that takes the link: Enter it.
		BuildingClass * dock = TryNearestDockBuilding(&Type->Dock, 0, 0);
		if (dock != nullptr) {
			int reach = teleporter ? RulesClass::Instance->ChronoHarvTooFarDistance  // +0xD7C
			                       : RulesClass::Instance->HarvesterTooFarDistance; // +0xD78
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 Harvester.TooFarDistance= (Ares 3.0).
				reach = Library::Gamma12::Too_Far(this, reach);
			}
			if (DistanceTo(dock, this) <= reach * 256
				&& SendCommand(RadioCommand::RequestLink, dock) == RadioCommand::AnswerPositive) { // slot 158
				MissionStatus = 3;
				break;
			}
		}
		// Otherwise any dock (asked with ScenarioInit raised): one more than
		// 0x300 leptons away, or any for a chrono miner, has its queueing
		// cell's free spot near it as the destination.
		++Unsorted::ScenarioInit; // 0xA8E7AC
		dock = TryNearestDockBuilding(&Type->Dock, 0, 1);
		--Unsorted::ScenarioInit;
		if (dock == nullptr) {
			break;
		}
		if (DistanceTo(dock, this) > 0x300 || teleporter) {
			CoordStruct const & at = dock->Location; // +0x9C
			short const x = static_cast<short>(at.X / 256);
			short const y = static_cast<short>(at.Y / 256);
			BuildingTypeClass const * const type = dock->Type; // +0x520
			CellStruct const queue{static_cast<short>(x + static_cast<short>(type->QueueingCell.X)),
				static_cast<short>(y + static_cast<short>(type->QueueingCell.Y))}; // +0x1618, +0x161C (low words)
			CellStruct const none{0, 0};
			CellStruct spot{};
			// The free spot of a wheeled unit in the Normal zone.
			int speedType = 2;
			int movementZone = 0;
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): an amphibious harvester waits
				// for a WaterBound refinery where it can go itself.
				if (Library::Delta4::Waits_As_Itself(this, dock)) {
					speedType = Type->SpeedType;       // +0x67C
					movementZone = Type->MovementZone; // +0x5B4
				}
			}
			MapClass::Instance.NearByLocation(spot, queue, speedType, -1, static_cast<MovementZone>(movementZone), false, 1, 1,
				false, false, false, true, none, false, false); // 0x56DC20
			if (IsNoCell(spot)) {
				SetDestination(nullptr, true);
			} else {
				SetDestination(MapClass::Instance.GetCellAt(spot), true);
			}
		}
		break;
	}
	case 3:
		QueueMission(Mission::Enter, false);
		return 1;
	case 4: {
		// No ore found: a useless vehicle goes for repair when there is a
		// repair bay (RepairBay, asked with 1), else hunts; on a refinery
		// or weeds building it moves off it; then Guard.
		if (IsUseless) {
			if (TryNearestDockBuilding(&RulesClass::Instance->RepairBay, 0, 1) != nullptr) { // +0x850
				QueueMission(Mission::Repair, false);
			} else {
				QueueMission(Mission::Hunt, false);
			}
		}
		Point2D const at{Location.X, Location.Y}; // +0x9C, +0xA0
		ObjectClass * const object = MapClass::Instance.GetTargetCell(at)->GetBuilding(); // 0x565730; 0x47C520
		BuildingClass * const building = static_cast<BuildingClass *>(object);
		if (building != nullptr && (building->Type->Refinery || building->Type->Weeder)) { // +0x16BB, +0x16BC
			CellStruct buffer{};
			SetDestination(MapClass::Instance.GetCellAt(*NearbyLocation(&buffer, building)), true); // 0x703590
		}
		QueueMission(Mission::Guard, false);
		break;
	}
	default:
		break;
	}
	return rateAndChance();
}
