// The trigger action handlers that reach into the house, the map, the
// weather and the sidebar (wave 11a). Callees of other classes that are not
// converted yet go through the forwarding seams of pending/seams_execute.h.
// Converted from the disassembly: the pseudocode drops the object most of
// the calls are made on.
#include "trigger/tactionclass.h"

#include "library/delta3.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "trigger/tactioncoords.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "color/colorscheme.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "movie/movie.h"
#include "pending/seams_execute.h"
#include "pending/seams_middle.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "tactical/tacticalclass.h"
#include "team/reinforcements.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "trigger/tagclass.h"
#include "ui/ownerdraw.h"
#include "trigger/triggerclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <bit>
#include <chrono>
#include <cstring>
#include <thread>

namespace {

using ActionCoords::CellOf;
using ActionCoords::GroundAt;
using ActionCoords::UndefinedCell;

// The magnitude of a number as `cdq; xor eax, edx; sub eax, edx` leaves it:
// the most negative number stays as it is.
int Magnitude(int value)
{
	unsigned const sign = static_cast<unsigned>(value >> 31);
	return static_cast<int>((static_cast<unsigned>(value) ^ sign) - sign);
}

// The bridge at `cell` is hit (MapClass::DamageBridgeAt, 0x587180) until
// a hit changes it, four times at most, and the 256 x 256 pixels around
// the cell's middle at bridge height are redrawn: the block
// Apply100DamageAt and DestroyAttached share. (Without a tactical view
// nothing is redrawn; the executable reads the view unchecked.)
void ShakeBridgeAt(CellStruct const * cell)
{
	bool done = MapClass::Instance.DamageBridgeAt(cell);
	for (int tries = 3; !done && tries > 0; --tries) {
		done = MapClass::Instance.DamageBridgeAt(cell);
	}
	CoordStruct const coords{cell->X * 256 + 128, cell->Y * 256 + 128, InitialValues::g_b0e6d4}; // 0xB0E6D4
	if (TacticalClass::Instance == nullptr) {
		return;
	}
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x6D2140
	TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{client.X - 0x80, client.Y - 0x80, 0x100, 0x100}, false); // 0x6D2790
}

// The angle the missile handlers aim with: 0x3FF921C90FE8FBDA, a hair
// below a quarter turn.
double QuarterTurn()
{
	return std::bit_cast<double>(0x3FF921C90FE8FBDAull);
}

void DefaultSleep(unsigned milliseconds)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

} // namespace

void (*TActionClass::SystemSleep)(unsigned milliseconds) = &DefaultSleep;

// gamemd 0x6E0050 TActionClass::LightningStrikeAt(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::LightningStrikeAt(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44; 0x68BCC0
	LightningStorm::Strike(cell); // 0x53A140
	return true;
}

// gamemd 0x6E0440 TActionClass::PlayerWin(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayerWin(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	HouseClass::CurrentPlayer->Win(true); // 0x4FC9E0 on 0xA83D4C, unchecked: at once
	return true;
}

// gamemd 0x6E0460 TActionClass::PlayerLose(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayerLose(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	HouseClass::CurrentPlayer->Lose(true); // 0x4FCBD0: at once
	return true;
}

// gamemd 0x6E0480 TActionClass::EndScenario(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::EndScenario(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	HouseClass::CurrentPlayer->ForceEnd(); // 0x4FCDC0
	return true;
}

// gamemd 0x6E0490 TActionClass::Apply100DamageAt(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::Apply100DamageAt(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Five blasts of 100 with the rules' C4Warhead (+0xFA8), from nobody,
	// ore included: at the waypoint and 0x55 leptons (a third of a cell) off
	// it on each diagonal. The waypoint and the warhead are read anew for
	// each; the fourth offset is built as a vector and added.
	static int const offsets[5][2] = {{0, 0}, {0x55, 0x55}, {-0x55, 0x55}, {0x55, -0x55}, {-0x55, -0x55}};
	for (int const * offset : offsets) {
		CoordStruct at;
		ScenarioClass::Instance->GetWaypointCoords3D(&at, Value); // +0x90; 0x68BD00
		at.X += offset[0];
		at.Y += offset[1];
		MapClass::DamageArea(at, 100, nullptr, RulesClass::Instance->C4Warhead, true, nullptr); // 0x489280
	}
	if (ScenarioClass::Instance->IsDefinedWaypoint(Value)) { // 0x68BD80
		CellStruct cell;
		ScenarioClass::Instance->GetWaypointCoords(&cell, Value);
		ShakeBridgeAt(&cell);
	}
	return true;
}

// gamemd 0x6E09A0 TActionClass::SendAttachedBuildingsOffline(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SendAttachedBuildingsOffline(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	bool done = false;
	// The count is read again on every pass.
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
		BuildingClass * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		if (building->IsAlive && building->IsOnMap && !building->InLimbo && building->AttachedTag != nullptr
			&& building->AttachedTag->ContainsTrigger(trigger) && building->HasPower) { // +0x660
			building->GoOffline(); // 0x452360
			done = true;
		}
	}
	return done;
}

// gamemd 0x6E0A20 TActionClass::SendAttachedBuildingsOnline(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SendAttachedBuildingsOnline(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	bool done = false;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building->IsAlive && building->IsOnMap && !building->InLimbo && building->AttachedTag != nullptr
			&& building->AttachedTag->ContainsTrigger(trigger) && !building->HasPower) { // +0x660
			building->GoOnline(); // 0x452260
			done = true;
		}
	}
	return done;
}

// gamemd 0x6E0B60 TActionClass::SwitchAllObjectsToHouse(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SwitchAllObjectsToHouse(HouseClass * house, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	HouseClass * const taker = FindHouseByIndex(trigger, Value); // inlined
	if (taker == nullptr) {
		return false;
	}
	// Two passes over every techno of `house`: first everything but the
	// buildings that need power (the type's Powered +0x1573 or
	// PoweredSpecial +0x1574), then those, each followed by 0x4549B0. The
	// count is read again on every step.
	auto const needsPower = [](TechnoClass * techno) {
		if (techno->WhatAmI() != AbstractType::Building) { // slot 11
			return false;
		}
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(techno)->Type; // +0x520
		return type != nullptr && (type->Powered || type->PoweredSpecial);
	};
	bool done = false;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner == house && !needsPower(techno)) { // +0x21C
			TechnoClass::Array.Items[i]->SetOwningHouse(taker, false); // slot 245
			done = true;
		}
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno->Owner == house && needsPower(techno)) {
			TechnoClass::Array.Items[i]->SetOwningHouse(taker, false);
			static_cast<BuildingClass *>(techno)->UpdatePowerState(); // 0x4549B0
			done = true;
		}
	}
	return done;
}

// gamemd 0x6E0CA0 TActionClass::MindControlBuildingsOfHouse(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::MindControlBuildingsOfHouse(HouseClass * house, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	HouseClass * const other = FindHouseByIndex(trigger, Value); // inlined
	if (other == nullptr) {
		return false;
	}
	house->TakeControlOfBuildings(other); // 0x50D290; `house` is not checked
	return true;
}

// gamemd 0x6E0D00 TActionClass::RelinquishMindControlOfBuildingsOfHouse(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RelinquishMindControlOfBuildingsOfHouse(HouseClass * house, ObjectClass *, TriggerClass * trigger,
	CellStruct const &)
{
	HouseClass * const other = FindHouseByIndex(trigger, Value); // inlined
	if (other == nullptr) {
		return false;
	}
	house->ReturnControlOfBuildings(other); // 0x50D2D0
	return true;
}

// gamemd 0x6E0D60 TActionClass::PrintMessage(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PrintMessage(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 [Side] MessageTextColor= (Ares 0.4): gamemd's
		// print below with the side's scheme.
		if (Library::Gamma4::In_Series()) {
			int const side = ScenarioClass::Instance->PlayerSideIndex;
			int const color = side == 0 ? 2 : side != 1 ? 5 : 1;
			int const scheme = Library::Gamma4::Message_Scheme(side, PlayerColorToColorScheme(color));
			if (Text[0] != '\0') {
				int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
				MessageListClass::Instance.AddMessage(nullptr, 0, StringTable::LoadString(Text, nullptr, nullptr, 0),
					scheme, 0x4046u, timeout, false);
			}
			return true;
		}
	}
	char const * const label = Text[0] != '\0' ? Text : nullptr; // +0x6D
	// The player's side picks the colour: 2 for side 0, 1 for side 1, 5 for
	// the rest. The scheme is looked up even when there is no text.
	int const side = ScenarioClass::Instance->PlayerSideIndex; // +0x34B8
	int const color = side == 0 ? 2 : side != 1 ? 5 : 1;
	int const scheme = PlayerColorToColorScheme(color); // 0x69A310
	if (label != nullptr) {
		// MessageDelay minutes as frames (x 900), chopped.
		int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0, 0x7E27F8
		MessageListClass::Instance.AddMessage(nullptr, 0, // 0x5D3BA0 on 0xA8BC60
			StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\TAction.CPP", 0x6E6), scheme, 0x4046u, timeout, false);
	}
	return true;
}

// gamemd 0x6E0DF0 TActionClass::MakeTwoHousesAlly(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::MakeTwoHousesAlly(HouseClass * house, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	HouseClass * const other = FindHouseByIndex(trigger, Value); // inlined
	if (other == nullptr) {
		return false;
	}
	// Each way, unannounced; `house` is not checked.
	house->MakeAlly(other, false); // 0x4F9B70
	other->MakeAlly(house, false);
	return true;
}

// gamemd 0x6E0E60 TActionClass::MakeTwoHousesEnemy(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::MakeTwoHousesEnemy(HouseClass * house, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	HouseClass * const other = FindHouseByIndex(trigger, Value); // inlined
	if (other == nullptr) {
		return false;
	}
	house->MakeEnemy(other, false); // 0x4F9F90
	other->MakeEnemy(house, false);
	return true;
}

// gamemd 0x6E0F90 TActionClass::GrowShroud(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::GrowShroud(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	DisplayClass::Instance.GrowShroud(); // 0x4ACAC0 on 0x87F7E8
	return true;
}

// gamemd 0x6E1180 TActionClass::ReduceTiberiumAt(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ReduceTiberiumAt(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Value); // +0x90
	MapClass::Instance.ReduceTiberiumAround(&cell); // 0x57B790
	return true;
}

// gamemd 0x6E11C0 TActionClass::RevealZoneOfWaypoint(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RevealZoneOfWaypoint(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The player (0xA83D4C) is read unchecked.
	if (HouseClass::CurrentPlayer->Visionary != 0) { // +0x240
		return true;
	}
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Value); // +0x90
	int const zone = MapClass::Instance.GetMovementZoneType(at, MovementZone::Crusher, false); // 0x56D230 with 1, 0
	MapClass::Instance.ZoneIteratorReset(); // 0x578850
	for (CellClass * cell = MapClass::Instance.ZoneIteratorNext(); cell != nullptr; // 0x578710
		cell = MapClass::Instance.ZoneIteratorNext()) {
		if (MapClass::Instance.GetMovementZoneType(cell->MapCoords, MovementZone::Crusher, false) != zone) { // +0x24
			continue;
		}
		// Half the cell's level and half of that again, both toward zero;
		// the cell is moved up-left by the quarter in 16-bit arithmetic, and
		// the height is the half times the word at 0xB0E6E0. Radius 2,
		// first lifting the shroud, then counting the reveal.
		int const half = static_cast<signed char>(cell->Level) / 2; // +0x11B
		short const quarter = static_cast<short>(half / 2);
		for (int pass = 0; pass < 2; ++pass) {
			CoordStruct where;
			where.X = static_cast<short>(cell->MapCoords.X - quarter) * 256 + 128;
			where.Y = static_cast<short>(cell->MapCoords.Y - quarter) * 256 + 128;
			where.Z = InitialValues::g_b0e6e0 * half;
			MapClass::Instance.RevealArea2(&where, 2, HouseClass::CurrentPlayer, false, false, false, true, pass == 1); // 0x5678E0
		}
	}
	return true;
}

// gamemd 0x6E16D0 TActionClass::PlayMovie(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayMovie(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	OwnerDraw::LoadFrame(); // 0x72DDB0
	WWMouseClass::Instance->ReleaseMouse(); // slot 5 (+0x14) on 0x887640
	ScenarioClass::ToggleDisplayMode(false); // 0x6842F0 (the flag in CL)
	Game::PlayMovieByIndex(Value, -1, 1, 1, 1); // 0x5BF260; +0x90
	ScenarioClass::ToggleDisplayMode(true);
	WWMouseClass::Instance->CaptureMouse(); // slot 6 (+0x18)
	OwnerDraw::UnloadFrame(); // 0x72DEF0
	return true;
}

// gamemd 0x6E1720 TActionClass::PlayMovieInSidebar(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayMovieInSidebar(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	Game::PlayMovieInSidebar(Value, false); // 0x5BF390
	return true;
}

// gamemd 0x6E1740 TActionClass::PlayMovieInSidebarPauseGame(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayMovieInSidebarPauseGame(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	Game::PlayMovieInSidebar(Value, true); // 0x5BF390
	return true;
}

// gamemd 0x6E1A40 TActionClass::TeleportAllHouseObjectTo(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::TeleportAllHouseObjectTo(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	house->ChronoWarpForcesTo(cell); // 0x50D6D0; `house` is not checked
	return true;
}

// gamemd 0x6E1A70 TActionClass::ReshroudMapAroundWaypoint(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ReshroudMapAroundWaypoint(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (HouseClass::CurrentPlayer->Visionary != 0) { // +0x240; read unchecked
		return true;
	}
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Value); // +0x90
	// As RevealAroundWaypoint: the cell is looked up three times, a bridge
	// cell counts four levels higher, and the cell is moved up-left by half
	// the level.
	int const bridge = (MapClass::Instance.GetCellAt(at)->Flags & 0x100) != 0 // +0x140
		|| (MapClass::Instance.GetCellAt(at)->Flags & 0x400) != 0 ? 4 : 0;
	int const level = static_cast<signed char>(MapClass::Instance.GetCellAt(at)->Level) + bridge; // +0x11B
	short const half = static_cast<short>(level / 2); // toward zero
	CoordStruct where;
	where.X = static_cast<short>(at.X - half) * 256 + 128;
	where.Y = static_cast<short>(at.Y - half) * 256 + 128;
	where.Z = InitialValues::g_b0e6e0 * level;
	MapClass::Instance.ReshroudArea(&where, RulesClass::Instance->RevealTriggerRadius); // 0x567F70; rules +0x62C
	MapClass::Instance.ApplyReshroud(); // 0x578100
	return true;
}

// gamemd 0x6E1BD0 TActionClass::Grant1ShotSW(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::Grant1ShotSW(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Neither `house` nor Value is checked.
	house->Supers.Items[Value]->Grant(true, false, false); // +0x258; 0x6CB560
	if (HouseClass::CurrentPlayer == house) {
		TabClass::Instance.AddCameo(AbstractType::Special, Value); // 0x6A6300 with 0x1F
		TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Special, Value, 0)); // 0x6ABC60, 0x6A60A0
	}
	return true;
}

// gamemd 0x6E1C40 TActionClass::GrantPermanentSW(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::GrantPermanentSW(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	house->Supers.Items[Value]->Grant(false, false, false);
	house->Supers.Items[Value]->CanHold = false; // +0x60
	if (HouseClass::CurrentPlayer == house) {
		TabClass::Instance.AddCameo(AbstractType::Special, Value);
		TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Special, Value, 0));
	}
	return true;
}

// gamemd 0x6E1DC0 TActionClass::WinnerIs(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WinnerIs(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Value is a country: the player wins when it is the player's
	// (HouseTypeClass::ArrayIndex, +0xB8), else loses, in both cases with
	// the grace period (not at once). The player and its type are read
	// unchecked.
	if (Value == HouseClass::CurrentPlayer->Type->ArrayIndex) { // +0x34
		HouseClass::CurrentPlayer->Win(false);
	} else {
		HouseClass::CurrentPlayer->Lose(false);
	}
	return true;
}

// gamemd 0x6E1E00 TActionClass::LoserIs(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::LoserIs(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (Value != HouseClass::CurrentPlayer->Type->ArrayIndex) {
		HouseClass::CurrentPlayer->Win(false);
	} else {
		HouseClass::CurrentPlayer->Lose(false);
	}
	return true;
}

// gamemd 0x6E1FB0 TActionClass::SpawnTeam(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SpawnTeam(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TeamType == nullptr) { // +0x30
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): no team for a house the map lacks.
		if (Library::Gamma2::No_Team_House(TeamType)) {
			return false;
		}
	}
	return Reinforcements::Send(TeamType, -1); // 0x65D8E0
}

// gamemd 0x6E1FD0 TActionClass::SpawnTeamAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SpawnTeamAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TeamType == nullptr || Waypoint == -1) { // +0x30, +0x44
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): no team for a house the map lacks.
		if (Library::Gamma2::No_Team_House(TeamType)) {
			return false;
		}
	}
	return Reinforcements::Send(TeamType, Waypoint); // 0x65D8E0
}

// gamemd 0x6E2050 TActionClass::DestroyAttached(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DestroyAttached(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const & cell)
{
	bool destroyed = false;
	// Every techno whose tag holds `trigger` takes its own health as damage
	// from the rules' C4Warhead, defenses ignored. After each one the same
	// index is looked at again, and the whole array is walked again until a
	// walk destroys nothing.
	bool found;
	do {
		found = false;
		for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno->Health > 0 && techno->IsAlive && techno->IsOnMap && !techno->InLimbo // +0x6C, +0x90, +0x74, +0x81
				&& techno->AttachedTag != nullptr && techno->AttachedTag->ContainsTrigger(trigger)) { // +0x34
				int damage = techno->Health;
				techno->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91
				destroyed = true;
				found = true;
				--i;
			}
		}
	} while (found);
	// A trigger cell (anything but the undefined waypoint cell) has its
	// bridge hit as well.
	if (cell.X != InitialValues::g_b0e680 || cell.Y != InitialValues::g_b0e682) {
		ShakeBridgeAt(&cell);
	}
	return destroyed;
}

// gamemd 0x6E21E0 TActionClass::ResizePlayerView(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResizePlayerView(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The action's four numbers (+0x34..+0x40) become the playable area.
	MapClass::Instance.VisibleRect = RectangleStruct{Param3, Param4, Param5, Param6}; // 0x87F8E4
	RadarClass::Instance.sub_655990(); // 0x655990
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * each = MapClass::Instance.CellIteratorNext(); each != nullptr; // 0x578290
		each = MapClass::Instance.CellIteratorNext()) {
		each->RecalcAttributes(-1); // 0x47D2B0
	}
	MapClass::Instance.Update_Pathfinding_1(); // 0x56C510
	MapClass::Instance.RebuildAllSubzones(); // 0x581F50
	RadarClass::Instance.sub_657CE0(); // 0x657CE0
	for (int i = BuildingClass::Array.Count - 1; i >= 0; --i) { // 0xA8EB50
		BuildingClass::Array.Items[i]->RadarTrackingUpdate(true); // slot 296 (+0x4A0)
	}
	return true;
}

// gamemd 0x6E2390 TActionClass::FireWeaponAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::FireWeaponAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell);
	// Value is not checked against the weapon types; the type is fetched
	// from the array again for the flash and the blast.
	WeaponTypeClass * const weapon = WeaponTypeClass::Array.Items[Value]; // 0x88756C
	int const damage = weapon->Damage; // +0xA4
	LandType const land = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Land; // 0x565730; +0xEC
	AnimTypeClass * const animType = MapClass::SelectDamageAnimation(damage, weapon->Warhead, land, coords); // 0x48A4F0; +0xAC
	if (animType != nullptr) {
		// (The executable asks 0x48ACE0 only after the allocation worked.)
		GameNew<AnimClass>(animType, coords, 0, 1, 0x2600u, Game::GetExplosionZAdjust(coords), false); // 0x421EA0
	}
	MapClass::FlashbangWarheadAt(damage, WeaponTypeClass::Array.Items[Value]->Warhead, coords, false, 0); // 0x48A620
	MapClass::DamageArea(coords, damage, nullptr, WeaponTypeClass::Array.Items[Value]->Warhead, true, nullptr); // 0x489280
	return true;
}

// gamemd 0x6E2520 TActionClass::PlayVoxelAnimAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayVoxelAnimAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell);
	// Value is not checked against the voxel animation types (0xA8EB2C).
	GameNew<VoxelAnimClass>(VoxelAnimTypeClass::Array.Items[Value], &coords, nullptr); // 0x7493B0
	return true;
}

// gamemd 0x6E2600 TActionClass::LightningStormStart(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::LightningStormStart(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (LightningStorm::IsActive()) { // 0x53A100
		return false;
	}
	// Value frames long, the rules' deferment, nowhere in particular, for
	// nobody.
	LightningStorm::Start(Value, RulesClass::Instance->LightningDeferment, UndefinedCell(), nullptr); // 0x539EB0; rules +0x1794
	return true;
}

// gamemd 0x6E2850 TActionClass::JumpCameraHome(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::JumpCameraHome(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	TacticalClass::JumpToPlayerBase(); // 0x7315A0
	return true;
}

// gamemd 0x6E2860 TActionClass::ZoomIn(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ZoomIn(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	TacticalClass::Instance->ZoomInFactor = RulesClass::Instance->ZoomInFactor; // tactical +0xC0, rules +0x550
	Unsorted::UserInputLocked = true; // 0xA8ED9C
	InputManagerClass::Instance->DoSomething(); // 0x54F720 on the object at 0x87F770, unchecked
	WWMouseClass::Instance->HideCursor(); // slot 3 (+0x0C) on 0x887640
	DisplayClass::Instance.CancelBand(); // 0x6938C0
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	MapClass::Instance.Render(); // 0x4F4480
	SystemSleep(1000); // the system's Sleep (import 0x7E11F0)
	return true;
}

// gamemd 0x6E28DC TActionClass::ZoomOut(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
// The ledger's address: four padding bytes, then the function at 0x6E28E0.
bool TActionClass::ZoomOut(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	TacticalClass::Instance->ZoomInFactor = 1.0; // +0xC0
	InputManagerClass::Instance->DoSomething();
	Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // +0x35A2
	WWMouseClass::Instance->ShowCursor(); // slot 4 (+0x10)
	MapClass::Instance.RedrawSidebar(0);
	MapClass::Instance.Render();
	return true;
}

// gamemd 0x6E2C20 TActionClass::ClearSmudges(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ClearSmudges(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	MapClass::Instance.ClearAllSmudges(); // 0x588AC0
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
	return true;
}

// gamemd 0x6E2C40 TActionClass::StartMeteorShower(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::StartMeteorShower(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell);
	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	// 0 to 2 meteors and the shower size's own number: the four words at
	// 0x842AFC, indexed by Value unchecked. A Value outside 0..3 adds none
	// here (the executable reads whatever follows the table).
	static int const sizes[4] = {1, 5, 9, 15};
	int const count = Magnitude(random.Random()) % 3 + (Value >= 0 && Value < 4 ? sizes[Value] : 0); // 0x65C780
	int const large = AnimTypeClass::FindIndexUnlessNone("METLARGE"); // 0x422B20; 0x842C20
	int const small = AnimTypeClass::FindIndexUnlessNone("METSMALL"); // 0x842C14
	// Each lands within 70 leptons per meteor of the waypoint, either way on
	// both axes (the remainder keeps the draw's sign).
	int const spread = count * 70;
	for (int left = count; left > 0; --left) {
		int const dx = random.Random() % spread;
		int const dy = random.Random() % spread;
		CoordStruct where{dx + coords.X, coords.Y + dy, coords.Z};
		where.Z = MapClass::Instance.GetZPos(where); // 0x578080
		// An odd draw is a large meteor. (The executable draws only after
		// the allocation worked.)
		int const index = Magnitude(random.Random()) % 2 != 0 ? large : small;
		// A name that is no animation type (-1) makes no meteor (the
		// executable reads the word in front of the type array).
		if (index >= 0 && index < AnimTypeClass::ArrayCount) {
			GameNew<AnimClass>(AnimTypeClass::ArrayItems[index], where, 0, 1, 0x600u, 0, false); // 0x8B4154; 0x421EA0
		}
	}
	return true;
}

// gamemd 0x6E2E60 TActionClass::SetTintRed(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTintRed(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The lighting is worked out with ten times the new red and the map's
	// green and blue, then the map's red (+0x3534) takes Value.
	LightingTint & tint = ScenarioClass::Instance->NormalLighting.Tint; // +0x3534
	ScenarioClass::RecalcLighting(Value * 10, tint.Green * 10, tint.Blue * 10, false); // 0x53AD00
	ScenarioClass::Instance->NormalLighting.Tint.Red = Value;
	if constexpr (Library::Points) {
		// LIBRARY Delta3: the cells' light converts made again (their light
		// sources' colour kept).
		Library::Delta3::Retint_Cells();
	}
	return true;
}

// gamemd 0x6E2EB0 TActionClass::SetTintGreen(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTintGreen(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	LightingTint & tint = ScenarioClass::Instance->NormalLighting.Tint;
	ScenarioClass::RecalcLighting(tint.Red * 10, Value * 10, tint.Blue * 10, false);
	ScenarioClass::Instance->NormalLighting.Tint.Green = Value; // +0x3538
	if constexpr (Library::Points) {
		// LIBRARY Delta3: the cells' light converts made again (their light
		// sources' colour kept).
		Library::Delta3::Retint_Cells();
	}
	return true;
}

// gamemd 0x6E2F00 TActionClass::SetTintBlue(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTintBlue(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	LightingTint & tint = ScenarioClass::Instance->NormalLighting.Tint;
	ScenarioClass::RecalcLighting(tint.Red * 10, tint.Green * 10, Value * 10, false);
	ScenarioClass::Instance->NormalLighting.Tint.Blue = Value; // +0x353C
	if constexpr (Library::Points) {
		// LIBRARY Delta3: the cells' light converts made again (their light
		// sources' colour kept).
		Library::Delta3::Retint_Cells();
	}
	return true;
}

// gamemd 0x6E2F90 TActionClass::SetChronoScreenEffectState(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetChronoScreenEffectState(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ChronoScreenEffect::Start(Value); // 0x53B460
	return true;
}

// gamemd 0x6E3180 TActionClass::DestroyAllObjectsOf(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DestroyAllObjectsOf(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	HouseClass * const house = FindHouseByIndex(trigger, Value); // inlined
	if (house == nullptr) {
		return false;
	}
	house->DestroyAll(); // 0x4FC6D0
	return true;
}

// gamemd 0x6E3410 TActionClass::NukeAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::NukeAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell, 0x100);
	// The weapon named NukePayload (0x81AFA0); the index is not checked.
	WeaponTypeClass * const weapon = WeaponTypeClass::Array.Items[WeaponTypeClass::FindIndex("NukePayload")]; // 0x773030
	BulletClass * const bullet = weapon->Projectile->CreateBullet( // 0x46B050; +0xA0
		MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), nullptr, weapon->Damage, weapon->Warhead, 0x32, false);
	// FIX NukeBulletNotMade: the executable names the weapon before it
	// looks whether there is a bullet, so a bullet the projectile could
	// not make is written through (null, a fault); this returns false
	// first.
	if constexpr (Fixes::Enabled) {
		if (bullet == nullptr) {
			return false;
		}
	}
	bullet->SetWeaponType(weapon); // 0x46B260
	if (bullet == nullptr) {
		return false;
	}
	// It starts 20000 leptons above the target and comes straight down at
	// 100 a frame: both angles are the near quarter turn, the speed is -100
	// (0x7EDA88). X is cos x cos, Y is cos x sin, Z is sin, each times the
	// speed, chopped as the x87 does.
	CoordStruct source{coords.X, coords.Y, coords.Z + 20000};
	double const angle = QuarterTurn();
	Vector3D<double> velocity;
	velocity.X = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::cos(angle)), -100.0); // 0x4CAD00
	velocity.Y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::sin(angle)), -100.0); // 0x4CACB0
	velocity.Z = FPU::Chop_Multiply(Math::sin(angle), -100.0);
	bullet->MoveTo(source, velocity); // slot 124 (+0x1F0)
	return true;
}

// gamemd 0x6E35F0 TActionClass::LightningStormAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::LightningStormAtWP(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	// The height is worked out and dropped again: the storm gets the cell.
	CoordStruct const coords = GroundAt(cell, 0x100);
	CellStruct const at = CellOf(coords);
	if (LightningStorm::IsActive()) { // 0x53A100
		return false;
	}
	LightningStorm::Start(RulesClass::Instance->LightningStormDuration, // 0x539EB0; rules +0x179C
		RulesClass::Instance->LightningDeferment, at, house); // rules +0x1794
	return true;
}

// gamemd 0x6E3890 TActionClass::ChronoInTeam(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ChronoInTeam(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TeamType == nullptr || Waypoint == -1) { // +0x30, +0x44
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): no team for a house the map lacks.
		if (Library::Gamma2::No_Team_House(TeamType)) {
			return false;
		}
	}
	return Reinforcements::ChronoIn(TeamType, Waypoint); // 0x65EC30
}

// gamemd 0x6E38B0 TActionClass::CrateAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::CrateAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	return MapClass::Instance.PlacePowerupCrate(cell, Value); // 0x56BEC0
}

// gamemd 0x6E38F0 TActionClass::ChemLauncherAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ChemLauncherAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell, 0x100);
	// Where the missile comes from: 0x586AC0's cell for the target cell.
	CellStruct target = CellOf(coords);
	CellStruct result;
	CellStruct const launch = *MapClass::Instance.PickEdgeCell(&result, &target, false); // 0x586AC0
	// The weapon named ChemLauncher (0x842C2C); the index is not checked.
	WeaponTypeClass * const weapon = WeaponTypeClass::Array.Items[WeaponTypeClass::FindIndex("ChemLauncher")]; // 0x773030
	BulletClass * const bullet = weapon->Projectile->CreateBullet( // 0x46B050
		MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), nullptr, weapon->Damage, weapon->Warhead, 0x14, false);
	if (bullet == nullptr) {
		return false;
	}
	// From the middle of the launch cell at height 0, level (the pitch is
	// 0xBF19222D989F5E57, a hair below zero) toward the near quarter turn
	// at 100 a frame (0x7E2AC0).
	double const yaw = QuarterTurn();
	double const pitch = std::bit_cast<double>(0xBF19222D989F5E57ull);
	Vector3D<double> velocity;
	velocity.X = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(yaw), Math::cos(pitch)), 100.0);
	velocity.Y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::sin(yaw), Math::cos(pitch)), 100.0);
	velocity.Z = FPU::Chop_Multiply(Math::sin(pitch), 100.0);
	CoordStruct source{launch.X * 256 + 128, launch.Y * 256 + 128, 0};
	bullet->MoveTo(source, velocity); // slot 124 (+0x1F0)
	return true;
}

// gamemd 0x6E4040 TActionClass::TalkBubble(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::TalkBubble(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TeamType == nullptr) { // +0x30
		TechnoClass::SetTalkBubble(nullptr, 0); // 0x70F120
		return true;
	}
	// Over the first member of the type's first team; nothing without one.
	TeamClass * const team = TeamType->FindFirstInstance(); // 0x6F1F70
	if (team != nullptr) {
		TechnoClass::SetTalkBubble(team->FirstUnit, Value); // +0x54; 0x70F120
	}
	return true;
}

// gamemd 0x6E4080 TActionClass::PauseScenarioFor(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PauseScenarioFor(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::PauseFor(Value); // 0x684060
	return true;
}

// gamemd 0x6E4090 TActionClass::EjectOccupantsOfFirstAttachedBuilding(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::EjectOccupantsOfFirstAttachedBuilding(HouseClass *, ObjectClass *, TriggerClass * trigger,
	CellStruct const &)
{
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building->IsAlive && building->IsOnMap && !building->InLimbo && building->AttachedTag != nullptr
			&& building->AttachedTag->ContainsTrigger(trigger)) {
			building->EjectOccupants(false, false); // 0x457DE0
			return true;
		}
	}
	return false;
}

// gamemd 0x6E4100 TActionClass::SwitchToTab(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SwitchToTab(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	int const tab = Value;
	if (tab >= 4 || tab < 0 || !TabClass::Instance.Tabs[tab].HasCameos()) { // 0x880D2C + tab * 0xF94; 0x6ABAC0
		return false;
	}
	TabClass::Instance.SetTab(tab); // 0x6A7590
	return true;
}

// gamemd 0x6E4150 TActionClass::FlashCameo(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::FlashCameo(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The last techno type whose ID is TechnoID (case matters).
	int index = -1;
	for (int i = TechnoTypeClass::Array.Count - 1; i >= 0; --i) { // 0xA8EB10
		if (std::strcmp(TechnoTypeClass::Array.Items[i]->ID, TechnoID) == 0) { // +0x24 against +0x54
			index = i;
			break;
		}
	}
	if (index >= TechnoTypeClass::Array.Count || index < 0) {
		return false;
	}
	TabClass::Instance.FlashCameo(TechnoTypeClass::Array.Items[index], Value); // 0x6AC5F0
	return true;
}
