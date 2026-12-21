// TActionClass: the code between the functions (wave 25b, upper range).
// The out-of-line copies of handlers Execute (0x6DD8B0) carries inlined:
// no caller reaches them, and each is the same instructions as its case,
// which now calls it. Then the text's trimmed setter and getter, which
// nothing calls. Converted from the disassembly.
#include "trigger/tactionclass.h"

#include "trigger/tactioncoords.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "radar/radarclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>

// gamemd 0x6E1FF0 TActionClass::AllToHunt(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::AllToHunt(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	// The house Value names (FindHouseByIndex inlined) is told through its
	// IHouse interface (+0x24, slot 14).
	HouseClass * const hunter = FindHouseByIndex(trigger, Value); // 0x6E45E0
	if (hunter == nullptr) {
		return false;
	}
	hunter->All_To_Hunt(); // 0x501400
	return true;
}

// gamemd 0x6E1330 TActionClass::RevealAllMap(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::RevealAllMap(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Once only (the player's Visionary flag, +0x240; the player is read
	// unchecked). Every cell is handed to 0x653810 with the player, then
	// the sidebar is redrawn.
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (player->Visionary != 0) {
		return true;
	}
	player->Visionary = 1;
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * each = MapClass::Instance.CellIteratorNext(); each != nullptr; // 0x578290
		each = MapClass::Instance.CellIteratorNext()) {
		RadarClass::Instance.MapCell(&each->MapCoords, HouseClass::CurrentPlayer); // +0x24; 0x653810
	}
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
	return true;
}

// gamemd 0x6E0EF0 TActionClass::SetAutoBaseBuilding(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::SetAutoBaseBuilding(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// `house` is not checked. Switching it on makes the cell of the first
	// construction yard the base's spawn cell and centre (+0x5750), and a
	// house whose base plan is empty gets one (0x50C210).
	if (static_cast<unsigned char>(Value) == 0) { // the low byte of +0x90
		house->AutoBaseBuilding = false; // +0x1F3
		return true;
	}
	house->AutoBaseBuilding = true;
	if (house->ConYards.Count > 0) { // +0x60, +0x54
		// LIBRARY Delta6 [AI] AIBiasSpawnCell= (Phobos 0.5): the yard
		// nearest the house's start position.
		BuildingClass * const yard = Library::Points ? Library::Delta6::Base_Yard(house, house->ConYards.Items[0])
													 : house->ConYards.Items[0];
		CellStruct const center = ActionCoords::CellOf(yard->Location); // +0x9C
		house->SetBaseSpawnCell(center); // 0x50E000
		house->Base.Center = center; // +0x5750
	}
	if (house->Base.BaseNodes.Count == 0) { // +0x5714
		house->RestartBaseAtConYard(); // 0x50C210
	}
	return true;
}

// gamemd 0x6E2660 TActionClass::DisableUserInput(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::DisableUserInput(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// What was being placed is forgotten (+0x11A4..+0x11AC), the placement
	// outline, the repair and sell cursors and the three other cursor
	// modes (+0x11B2..+0x11B4) are switched off, and input is locked.
	DisplayClass::Instance.CurrentBuilding = nullptr; // 0x88098C
	DisplayClass::Instance.CurrentBuildingType = nullptr; // 0x880990
	DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = -1; // 0x880994
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	DisplayClass::Instance.SetRepairMode(0); // 0x4AC8C0
	DisplayClass::Instance.SetSellMode(0); // 0x4AC660
	DisplayClass::Instance.PowerToggleMode = false; // 0x88099A
	DisplayClass::Instance.PlanningMode = false; // 0x88099B
	DisplayClass::Instance.PlaceBeaconMode = false; // 0x88099C
	ScenarioClass::LockUserInput(); // 0x684240
	return true;
}

// gamemd 0x6E26C0 TActionClass::EnableUserInput(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::EnableUserInput(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::UnlockUserInput(); // 0x684290
	return true;
}

// gamemd 0x6E26D0 TActionClass::PanToWaypoint(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::PanToWaypoint(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Waypoint); // +0x44; 0x68BCC0
	CoordStruct const coords = ActionCoords::GroundAt(at); // 0x578080, a bridge higher
	TacticalClass::Instance->FocusOn(&coords, Value); // 0x6D2420 on 0x887324, unchecked
	return true;
}

// gamemd 0x6E2790 TActionClass::JumpCameraToWaypoint(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::JumpCameraToWaypoint(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Waypoint); // +0x44
	CoordStruct coords = ActionCoords::GroundAt(at);
	TacticalClass::Instance->SetTacticalPosition(&coords); // 0x6D6070 on 0x887324
	return true;
}

// gamemd 0x6E2950 TActionClass::ReshroudMap(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::ReshroudMap(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	MapClass::Instance.ReshroudMap(house); // 0x577C90
	return true;
}

// gamemd 0x6E0110 TActionClass::ParticleAnimAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::ParticleAnimAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Type number Value (not checked against the array at 0xA83D6C) at the
	// middle of waypoint Waypoint's cell, on the ground there, aimed
	// nowhere (the zero position at 0xB0E6A0), for nobody. True also when
	// the allocation fails.
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Waypoint); // +0x44
	CoordStruct coords{at.X * 256 + 128, at.Y * 256 + 128, 0}; // 0x642740, twice
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	GameNew<ParticleSystemClass>(ParticleSystemTypeClass::Array.Items[Value], coords, nullptr, nullptr, // 0x62DC50
		CoordStruct{0, 0, 0}, nullptr);
	return true;
}

// gamemd 0x6E21D0 TActionClass::DoNothing(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&) (?)
bool TActionClass::DoNothing(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	return true;
}

// gamemd 0x6E3FB0 TActionClass::SetText(char const *) (?)
void TActionClass::SetText(char const * text)
{
	Text[0] = '\0'; // +0x6D
	if (text == nullptr) {
		return;
	}
	// Unsigned compares: bytes from 0x80 up are kept.
	while (*text != '\0' && static_cast<unsigned char>(*text) <= 0x20) {
		++text;
	}
	if (*text == '\0') {
		return;
	}
	std::strncpy(Text, text, 0x1F); // 0x7C91D0
	Text[0x1F] = '\0'; // +0x8C
	std::size_t length = std::strlen(Text);
	while (length != 0 && static_cast<unsigned char>(Text[length - 1]) <= 0x20) {
		--length;
	}
	Text[length] = '\0';
}

// gamemd 0x6E4010 TActionClass::GetText() const (?)
char const * TActionClass::GetText() const
{
	return Text[0] != '\0' ? Text : nullptr;
}
