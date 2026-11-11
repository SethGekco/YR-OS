#include "trigger/tactionclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "theme/themeclass.h"
#include "trigger/triggerclass.h"

namespace {

// The middle of `cell` on the ground there, a bridge higher when the cell
// carries one (cell flags 0x100 or 0x400; the word at 0xB0E6D4): the block
// the two animation handlers share.
CoordStruct GroundAt(CellStruct cell)
{
	CoordStruct coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	if ((MapClass::Instance.GetCellAt(cell)->Flags & 0x100) != 0     // +0x140
		|| (MapClass::Instance.GetCellAt(cell)->Flags & 0x400) != 0) {
		coords.Z += InitialValues::g_b0e6d4;
	}
	return coords;
}

// The cell `coords` lies in, rounding toward zero (the two handlers'
// (x + (x >> 31 & 0xFF)) >> 8).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// The building on `cell`, else the terrain object there; null for the
// undefined waypoint cell (0xB0E680) and when the cell holds neither.
ObjectClass * SoundSourceAt(CellStruct cell)
{
	if (cell.X == InitialValues::g_b0e680 && cell.Y == InitialValues::g_b0e682) {
		return nullptr;
	}
	CellClass * const at = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	ObjectClass * object = at->GetBuilding(); // 0x47C520
	if (object == nullptr) {
		object = at->GetTerrain(false); // 0x47C550
	}
	return object;
}

} // namespace

// gamemd 0x6E1780 TActionClass::PlayAudioAtRandomWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayAudioAtRandomWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// See the header for the buffer.
	static CellStruct cells[400];
	for (CellStruct & each : cells) {
		each = CellStruct{0, 0};
	}
	int count = 0;
	for (int i = 0; i < ScenarioClass::WaypointCount; ++i) { // 0x2BE
		if (ScenarioClass::Instance->IsDefinedWaypoint(i)) { // 0x68BD80
			ScenarioClass::Instance->GetWaypointCoords(&cells[count], i); // 0x68BCC0
			++count;
			if (count == 400) {
				break;
			}
		}
	}
	int const pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1); // 0x65C7E0
	CellStruct const cell = pick >= 0 && pick < 400 ? cells[pick] : CellStruct{0, 0};
	CoordStruct const coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	VocClass::PlayAtPos(Value, coords, 0); // +0x90; 0x750E20
	return true;
}

// gamemd 0x6E18B0 TActionClass::PlayAudioAtSpecificWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayAudioAtSpecificWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CoordStruct coords;
	ScenarioClass::Instance->GetWaypointCoords3D(&coords, Waypoint); // +0x44; 0x68BD00
	ObjectClass * const source = SoundSourceAt(CellOf(coords));
	if (source != nullptr) {
		source->SetCustomSound(Value); // 0x5F6CB0
	} else {
		VocClass::PlayAtPos(Value, coords, 1);
	}
	return true;
}

// gamemd 0x6E1980 TActionClass::StopAudioAtSpecificWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::StopAudioAtSpecificWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CoordStruct coords;
	ScenarioClass::Instance->GetWaypointCoords3D(&coords, Waypoint); // +0x44
	ObjectClass * const source = SoundSourceAt(CellOf(coords));
	if (source != nullptr) {
		source->SetCustomSound(-1);
	} else {
		VocClass::EndTrackedAt(coords, 1); // 0x750F40
	}
	return true;
}

// gamemd 0x6E1B90 TActionClass::PlayTheme(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayTheme(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ThemeClass::Instance.Queue(Value); // 0x720B20 on 0xA83D10
	return true;
}

// gamemd 0x6E1BB0 TActionClass::PlayEVA(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayEVA(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	VoxClass::PlayIndex(Value, 2, -1); // 0x752480
	return true;
}

// gamemd 0x6E1CC0 TActionClass::DiplayDropFlare(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DiplayDropFlare(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell);
	AnimClass * const anim = GameNew<AnimClass>(RulesClass::Instance->DropZoneAnim, coords, 0, 1, 0x600u, 0, false); // rules +0x147C; 0x421EA0
	if (anim != nullptr) {
		anim->IsInert = true; // +0x198
	}
	return true;
}

// gamemd 0x6E2290 TActionClass::PlayAnimAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::PlayAnimAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct const coords = GroundAt(cell);
	AnimClass * const anim = GameNew<AnimClass>(AnimTypeClass::ArrayItems[Value], coords, 0, 1, 0x600u, 0, false); // 0x8B4154
	if (anim != nullptr) {
		anim->IsInert = true; // +0x198
	}
	return true;
}

// gamemd 0x6E2AA0 TActionClass::ForceTrigger(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ForceTrigger(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TriggerType != nullptr) { // +0x50
		// The count is read anew for every step.
		for (int i = 0; i < TriggerClass::Array.Count; ++i) { // 0xA8EAF8
			TriggerClass * const each = TriggerClass::Array.Items[i];
			if (each->Type == TriggerType) { // +0x24
				each->FireActions(nullptr, CellStruct{InitialValues::g_b0e680, InitialValues::g_b0e682}); // 0x7265C0
			}
		}
	}
	return true;
}

// gamemd 0x6E36E0 TActionClass::IronCurtainAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::IronCurtainAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint); // +0x44
	CoordStruct coords;
	MapClass::Instance.GetCellAt(cell)->GetCoords(&coords); // slot 18
	coords.Z += 5;
	GameNew<AnimClass>(RulesClass::Instance->IronCurtainInvokeAnim, coords, 0, 1, 0x600u, 0, false); // rules +0x348
	CellStruct const * offset = Unsorted::CellSpreadTable; // 0xABD490
	for (int i = 0; i < 9; ++i, ++offset) {
		CellStruct const at{static_cast<short>(cell.X + offset->X), static_cast<short>(cell.Y + offset->Y)};
		for (ObjectClass * object = MapClass::Instance.GetCellAt(at)->FirstObject; object != nullptr; // +0xE4
			object = object->NextObject) { // +0x30
			object->IronCurtain(RulesClass::Instance->IronCurtainDuration, nullptr, false); // slot 85; rules +0xFE8
		}
	}
	return true;
}
