// HouseClass: the code between the functions (wave 25b, middle range).
// These are functions no analysis had made a function of; most are reached
// by no caller (the compiler kept an out-of-line copy of code it also
// inlined, or of a member nothing calls). Converted as written.

#include "house/houseclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "runtime/fixes.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "audio/voxclass.h"

#include <new>

namespace {

bool IsZero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0; // the zero cell at 0xA8EF98
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero, as shorts.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// Whether the player at this computer hears this house's EVA lines.
bool Hears(HouseClass const * house)
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return house->IsHumanPlayer || house->IsInPlayerControl; // +0x1EC, +0x1ED
	}
	return house == HouseClass::CurrentPlayer; // 0xA83D4C
}

} // namespace

// gamemd 0x4F9370 HouseClass::Update_Super_Cameos() (?)
void HouseClass::Update_Super_Cameos()
{
	for (int i = 0; i < Supers.Count; ++i) { // +0x264, read each time
		SuperClass * const super = Supers.Items[i]; // +0x258
		if (super->HasChargeProgressed(this == CurrentPlayer) && this == CurrentPlayer) { // 0x6CBCA0; 0xA83D4C
			int const index = super->Type->GetArrayIndex(); // +0x28; slot 16
			TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Super, index, 0)); // 0x6ABC60, 0x6A60A0
		}
	}
}

// gamemd 0x4F9670 HouseClass::Find_Storage_With_Room() const (?)
BuildingClass * HouseClass::Find_Storage_With_Room() const
{
	BuildingClass * best = nullptr;
	float bestRoom = 0.0f;
	int const count = Buildings.Count; // +0x78, read once
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		if (building == nullptr || !building->IsOnMap) { // +0x74
			continue;
		}
		int const storage = building->Type->Storage; // +0x520, +0x800
		if (storage <= 0) {
			continue;
		}
		// fild, fstp to a float, then less the amount held (fsubr): the
		// room in extended precision, compared with the best kept (fcom:
		// the first of equal ones stays) and stored as a float.
		double const room = FPU::Chop_Subtract(static_cast<double>(static_cast<float>(storage)),
			static_cast<double>(building->Tiberium.GetTotalAmount())); // +0x33C; 0x6C9650
		if (best == nullptr || room > static_cast<double>(bestRoom)) {
			bestRoom = FPU::Chop_To_Float(room);
			best = building;
		}
	}
	return best;
}

// gamemd 0x4FA210 HouseClass::Suggested_Teams(bool) (?)
DynamicVectorClass<TeamTypeClass *> HouseClass::Suggested_Teams(bool unused)
{
	// The executable's own list is built by SuggestedTeams (0x6F0AB0) in a
	// local, copied into the result (VectorClass's copy in line: vtable
	// 0x7EA9E4, its Clear through slot 3, the capacity and the items, then
	// Count and CapacityIncrement and the vtable 0x7EA9C4) and freed.
	DynamicVectorClass<TeamTypeClass *> teams;
	TeamTypeClass::SuggestedTeams(&teams, this, unused);
	return DynamicVectorClass<TeamTypeClass *>(teams);
}

// gamemd 0x4FBD00 HouseClass::Enemy_Has_Building(int) const (?)
bool HouseClass::Enemy_Has_Building(int typeIndex) const
{
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238, read each time
		HouseClass * const house = ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house == this) {
			continue;
		}
		int const index = house->ArrayIndex; // +0x30
		if (index == ArrayIndex) {
			continue;
		}
		if (index != -1 && (Allies & (1u << (index & 0x1F))) != 0) { // +0x5788
			continue;
		}
		if (house->ActiveBuildingTypes.GetItemCount(typeIndex) > 0) { // +0x5550; 0x49FAE0
			return true;
		}
	}
	return false;
}

// gamemd 0x4FD040 HouseClass::Producing_Building_Type() const (?)
BuildingTypeClass * HouseClass::Producing_Building_Type() const
{
	if (ProducingBuildingTypeIndex == -1) { // +0x564C
		return nullptr;
	}
	return BuildingTypeClass::Array.Items[ProducingBuildingTypeIndex]; // 0xA83C6C, unchecked
}

// gamemd 0x4FD120 HouseClass::Zero_Coords(CoordStruct *, int) const (?)
CoordStruct * HouseClass::Zero_Coords(CoordStruct * result, int unused) const
{
	static_cast<void>(unused);
	*result = CoordStruct{0, 0, 0}; // the zero CoordStruct at 0xA8EFF8
	return result;
}

// gamemd 0x4FD940 HouseClass::Check_Fire_Sale() const (?)
int HouseClass::Check_Fire_Sale() const
{
	if (AIMode == 3) { // +0x250
		return 0;
	}
	int const count = Buildings.Count; // +0x78
	for (int i = 0; i < count; ++i) {
		BuildingClass const * const building = Buildings.Items[i]; // +0x6C
		if (building != nullptr && building->IsAlive && !building->InLimbo // +0x90, +0x81
			&& building->Type->Factory != AbstractType::None) { // +0x520, +0xEB8
			return 0;
		}
	}
	return 4;
}

// gamemd 0x4FDCE0 HouseClass::AI_Fire_Sale(int) (?)
bool HouseClass::AI_Fire_Sale(int urgency)
{
	if (urgency != 4) {
		return false;
	}
	Fire_Sale();   // IHouse slot 13 (+0x24 interface, +0x34)
	All_To_Hunt(); // IHouse slot 14 (+0x38)
	return true;
}

// gamemd 0x4FFD50 HouseClass::Which_Zone(ObjectClass const *) const (?)
int HouseClass::Which_Zone(ObjectClass const * object) const
{
	if (object == nullptr) {
		return -1;
	}
	CoordStruct coords;
	return WhichZone(*object->GetCoords(&coords)); // slot 18; 0x4FFB20
}

// gamemd 0x4FFD90 HouseClass::Which_Zone(CellStruct const &) const (?)
int HouseClass::Which_Zone(CellStruct const & cell) const
{
	CoordStruct const coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	return WhichZone(coords); // 0x4FFB20
}

// gamemd 0x501750 HouseClass::Adjust_Power_Output(int) (?)
void HouseClass::Adjust_Power_Output(int delta)
{
	if (!Game::IsActive) { // 0xA8E9A0
		return;
	}
	bool const wasLow = PowerOutput < PowerDrain; // +0x53A4, +0x53A8
	PowerOutput += delta;
	RedrawSelectedPowerPlants(); // 0x501A20
	bool const isLow = PowerOutput < PowerDrain;
	if (Unsorted::ScenarioInit == 0 && wasLow != isLow) { // 0xA8E7AC
		// As AdjustPowerDrain: the executable asks itself for
		// IConnectionPointContainer (0x7F7CD0), finds the connection point
		// of the interface id at 0x7E9550 and calls every sink connected
		// there (slot 4 when now low on power, slot 3 when no longer). No
		// connection point exists in this model, so no sink is connected.
	}
}

// gamemd 0x5022F0 HouseClass::Cell_Free_Of_Other_Paths(CellStruct const *) (?)
bool HouseClass::Cell_Free_Of_Other_Paths(CellStruct const * cell)
{
	for (int pathIndex = 0; pathIndex < 12; ++pathIndex) {
		if (PlanningPaths[pathIndex] == nullptr) { // +0x210
			PlanningPaths[pathIndex] = new (std::nothrow) WaypointPathClass(pathIndex); // 0x40 bytes; 0x763810
		}
		WaypointPathClass * const path = PlanningPaths[pathIndex];
		if constexpr (Fixes::Enabled) {
			// FIX HouseFreeOfPathsAllocNull: the executable reads the
			// path's count through null when its allocation failed (a
			// fault); this takes such a path as one without waypoints.
			if (path == nullptr) {
				continue;
			}
		}
		for (int index = 0; index < path->Waypoints.Count; ++index) { // +0x38, read each time
			WaypointClass const * const waypoint = path->GetWaypoint(index); // 0x763980
			// Leptons to cells, toward zero, compared as shorts.
			int const x = waypoint->X;
			int const y = waypoint->Y;
			if (static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8) == cell->X
				&& static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8) == cell->Y
				&& pathIndex != SelectedPathIndex) { // +0x20C
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x502160 HouseClass::Add_Planning_Waypoint(WaypointClass const *) (?)
void HouseClass::Add_Planning_Waypoint(WaypointClass const * waypoint)
{
	// The argument's cell is made once (toward zero, the low words kept).
	int const wx = waypoint->X;
	int const wy = waypoint->Y;
	short const cellX = static_cast<short>((wx + ((wx >> 31) & 0xFF)) >> 8);
	short const cellY = static_cast<short>((wy + ((wy >> 31) & 0xFF)) >> 8);
	for (int pathIndex = 0; pathIndex < 12; ++pathIndex) {
		if (PlanningPaths[pathIndex] == nullptr) { // +0x210
			PlanningPaths[pathIndex] = new (std::nothrow) WaypointPathClass(pathIndex); // 0x40 bytes; 0x763810
		}
		WaypointPathClass * const path = PlanningPaths[pathIndex];
		if constexpr (Fixes::Enabled) {
			// FIX HouseAddWaypointAllocNull: the executable reads the
			// path's count through null when its allocation failed (a
			// fault); this takes such a path as one without waypoints.
			if (path == nullptr) {
				continue;
			}
		}
		for (int index = 0; index < path->Waypoints.Count; ++index) { // +0x38, read each time
			WaypointClass const * const other = path->GetWaypoint(index); // 0x763980
			int const x = other->X;
			int const y = other->Y;
			if (static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8) == cellX
				&& static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8) == cellY
				&& pathIndex != SelectedPathIndex) { // +0x20C
				return; // another path holds the cell: nothing added
			}
		}
	}
	int const selected = SelectedPathIndex;
	if (PlanningPaths[selected] == nullptr) {
		PlanningPaths[selected] = new (std::nothrow) WaypointPathClass(selected);
	}
	if constexpr (Fixes::Enabled) {
		// FIX HouseAddWaypointAllocNull: the executable calls the path
		// through null when its allocation failed; this adds nothing then.
		if (PlanningPaths[selected] == nullptr) {
			return;
		}
	}
	PlanningPaths[selected]->Add_Waypoint(*waypoint); // 0x7639A0
}

// gamemd 0x501AA0 HouseClass::Zero_Cell(CellStruct *, int, int) (?)
CellStruct * HouseClass::Zero_Cell(CellStruct * result, int unused1, int unused2)
{
	static_cast<void>(unused1);
	static_cast<void>(unused2);
	*result = CellStruct{0, 0};
	return result;
}

// gamemd 0x506CD0 HouseClass::Clamp_To_Rect(CellStruct *, RectangleStruct const *, CellStruct const *) (?)
CellStruct * HouseClass::Clamp_To_Rect(CellStruct * result, RectangleStruct const * rect, CellStruct const * cell)
{
	CellStruct out = *cell;
	if (out.X < rect->X) {
		out.X = static_cast<short>(rect->X);
	}
	if (out.X >= rect->X + rect->Width) {
		out.X = static_cast<short>(static_cast<short>(rect->X) + static_cast<short>(rect->Width) - 1);
	}
	if (out.Y < rect->Y) {
		out.Y = static_cast<short>(rect->Y);
	}
	if (out.Y >= rect->Y + rect->Height) {
		out.Y = static_cast<short>(static_cast<short>(rect->Y) + static_cast<short>(rect->Height) - 1);
	}
	*result = out;
	return result;
}

// gamemd 0x5093C0 HouseClass::Forgive_House(HouseClass *) (?)
void HouseClass::Forgive_House(HouseClass * house)
{
	for (int i = 0; i < AngerNodes.Count; ++i) { // +0x5614
		if (AngerNodes.Items[i].House == house) { // +0x5608, 8 bytes each
			UpdateAngerNodes(-AngerNodes.Items[i].AngerLevel, house); // 0x504790
			return;
		}
	}
}

// gamemd 0x509B20 HouseClass::Fire_Nuke(SuperClass *) (?)
void HouseClass::Fire_Nuke(SuperClass * super)
{
	// From the disassembly (the pseudocode is degraded).
	if (EnemyHouseIndex == -1) { // +0x5600
		return;
	}
	CellStruct cell = PreferredTargetCell; // +0x54F0
	if (IsZero(cell)) {
		CellStruct found;
		if (PreferredTargetType == 1) { // +0x54EC
			cell = *PickIonCannonTarget(&found); // 0x50CBF0
		} else {
			cell = *PickTargetByType(&found, PreferredTargetType); // 0x50D170
		}
	}
	if (!IsZero(cell)) {
		Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
	}
}

// gamemd 0x509C10 HouseClass::Fire_Ion_Cannon(SuperClass *) (?)
void HouseClass::Fire_Ion_Cannon(SuperClass * super)
{
	if (EnemyHouseIndex == -1) { // +0x5600
		return;
	}
	CellStruct cell = PreferredTargetCell; // +0x54F0
	if (IsZero(cell)) {
		CellStruct found;
		if (PreferredTargetType == 1) { // +0x54EC
			cell = *PickIonCannonTarget(&found); // 0x50CBF0
		} else {
			cell = *PickTargetByType(&found, PreferredTargetType); // 0x50D170
		}
	}
	if (!IsZero(cell)) {
		Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
	}
}

// gamemd 0x509EC0 HouseClass::Fire_Force_Shield(SuperClass *) (?)
void HouseClass::Fire_Force_Shield(SuperClass * super)
{
	CellStruct cell = PreferredDefensiveCell2; // +0x54F8
	if (IsZero(cell)) {
		if (IsZero(PreferredDefensiveCell)) { // +0x54F4
			return;
		}
		if (PreferredDefensiveCellStartTime + RulesClass::Instance->AISuperDefenseFrames <= Unsorted::CurrentFrame) { // +0x54FC; +0xEE0; 0xA8ED84
			return;
		}
		cell = PreferredDefensiveCell;
	}
	if (!IsZero(cell)) {
		Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
	}
}

// gamemd 0x509CC0 HouseClass::Fire_Nothing(SuperClass *) (?)
void HouseClass::Fire_Nothing(SuperClass * super)
{
	static_cast<void>(super); // ret 4
}

// gamemd 0x50A350 HouseClass::Fire_At_Enemy_Building(SuperClass *) (?)
void HouseClass::Fire_At_Enemy_Building(SuperClass * super)
{
	if (EnemyHouseIndex == -1) { // +0x5600
		return;
	}
	HouseClass * const enemy = ArrayItems[EnemyHouseIndex]; // 0xA8022C, unchecked
	BuildingClass * best = nullptr;
	int bestThreat = -1;
	for (int i = BuildingClass::Array.Count - 1; i >= 0; --i) { // 0xA8EB50, read once
		BuildingClass * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		if (building->Owner != enemy) { // +0x21C
			continue;
		}
		CoordStruct coords;
		CellStruct const cell = CellOf(*building->GetCoords(&coords)); // slot 18
		int threat = static_cast<int>(MapClass::Instance.GetThreatPosed(cell, this)); // 0x56BCD0 on 0x87F7E8
		if (building->Translucency == 0xF) { // +0x6ED
			threat = ScenarioClass::Instance->Random.RandomRanged(0, 100); // 0xA8B230 +0x218; 0x65C7E0
		}
		if (threat > bestThreat) { // signed
			bestThreat = threat;
			best = building;
		}
	}
	if (best == nullptr) {
		return;
	}
	CoordStruct coords;
	CellStruct const cell = CellOf(*best->GetCoords(&coords));
	Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
}

// gamemd 0x50C160 HouseClass::Get_Income_Multiplier() const (?)
float HouseClass::Get_Income_Multiplier() const
{
	return Type->IncomeMult; // +0x34, +0x148
}

// gamemd 0x50DA40 HouseClass::Set_Preferred_Defensive_Cell2(CellStruct) (?)
void HouseClass::Set_Preferred_Defensive_Cell2(CellStruct cell)
{
	PreferredDefensiveCell2 = cell; // +0x54F8
}

// gamemd 0x50E1C0 HouseClass::Deactivate_Powered_Units(TechnoTypeClass *) (?)
void HouseClass::Deactivate_Powered_Units(TechnoTypeClass * type)
{
	if (type == nullptr) {
		return;
	}
	bool stopped = false;
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner == this && techno->GetTechnoType() == type && !techno->InLimbo) { // +0x21C; slot 33; +0x81
			techno->Deactivate(); // 0x70FC90
			stopped = true;
		}
	}
	if (stopped && Game::IsActive && Hears(this) && Unsorted::ScenarioInit == 0) { // 0xA8E9A0; 0xA8E7AC
		VoxClass::Play("EVA_RobotTanksOffline"); // 0x824E4C
	}
}

// gamemd 0x50E280 HouseClass::Reactivate_Powered_Units(TechnoTypeClass *) (?)
void HouseClass::Reactivate_Powered_Units(TechnoTypeClass * type)
{
	if (type == nullptr) {
		return;
	}
	bool woken = false;
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner == this && techno->GetTechnoType() == type && !techno->InLimbo) { // +0x21C; slot 33; +0x81
			techno->Reactivate(); // 0x70FBE0
			woken = true;
		}
	}
	if (woken && Game::IsActive && Hears(this) && Unsorted::ScenarioInit == 0) { // 0xA8E9A0; 0xA8E7AC
		VoxClass::Play("EVA_RobotTanksBackOnline"); // 0x824FE4
	}
}

// gamemd 0x510D10 HouseClass::Fill_Player_Slot_Combo(HWND) (?)
void HouseClass::Fill_Player_Slot_Combo(void * combo)
{
	static char const * const Names[8] = {
		"<Player @ A>", "<Player @ B>", "<Player @ C>", "<Player @ D>",
		"<Player @ E>", "<Player @ F>", "<Player @ G>", "<Player @ H>",
	}; // 0x825070 down to 0x825000
	for (int i = 0; i < 8; ++i) {
		std::intptr_t const item = Platform::Send_Message(combo, 0x143, 0, reinterpret_cast<std::intptr_t>(Names[i])); // CB_ADDSTRING
		Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(item), 0x117B + i); // CB_SETITEMDATA
	}
}
