#include "scenario/scenarioclass.h"

#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

// gamemd 0x688380 ScenarioClass::StartingCells() (?)
void ScenarioClass::StartingCells(DynamicVectorClass<CellStruct> * out)
{
	DynamicVectorClass<CellStruct> cells; // growth 10
	CellStruct const unset = UndefinedWaypointCell; // 0xB05458
	auto const isUnset = [&unset](CellStruct const & cell) { return cell.X == unset.X && cell.Y == unset.Y; };

	int defined = 0;
	for (int i = 0; i < 8; ++i) {
		if (isUnset(Instance->Waypoints[i])) { // +0x632
			break;
		}
		++defined;
	}
	// The lobby's players less the observers, plus the AI players.
	int observers = 0;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA74
		if (NodeNameType::Array.Items[i]->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
			++observers;
		}
	}
	int wanted = NodeNameType::Array.Count - observers + SessionClass::Instance.Config.AIPlayers; // 0xA8B274
	if (defined > wanted) {
		wanted = defined;
	}
	for (int i = 0; i < wanted; ++i) {
		if (i < WaypointCount && !isUnset(Instance->Waypoints[i])) {
			cells.AddItem(Instance->Waypoints[i]);
			// "Multiplayer start waypoint found at cell %d,%d" (0x4068E0,
			// a no-op print).
		}
	}
	if (wanted - cells.Count > 0) {
		// "Multiplayer start waypoint deficit..." (the no-op print).
		LTRBStruct const & bounds = MapClass::Instance.MapCoordBounds; // +0x124
		while (cells.Count < wanted) {
			int const y = Instance->Random.RandomRanged(0, bounds.Bottom - 10); // +0x218
			int const x = Instance->Random.RandomRanged(10, bounds.Right - 10);
			CellStruct const guess{static_cast<short>(x + bounds.Left), static_cast<short>(y + 10 + bounds.Top)};
			CellStruct const nowhere{0, 0};
			CellStruct found;
			CellStruct const near = *MapClass::Instance.NearByLocation(found, guess, 1, -1, static_cast<MovementZone>(0),
				false, 8, 8, false, false, false, true, nowhere, false, false); // 0x56DC20
			if (!isUnset(near)) {
				cells.AddItem(near);
				// "Random multiplayer start waypoint added at cell %d,%d".
			}
		}
	}
	// The result is built as a copy of the list (VectorClass::operator=,
	// then the count and the growth).
	*out = cells;
}

#include <cstdio>

#include "ini/iniclass.h"

// gamemd 0x689D30 ScenarioClass::ReadStartPoints(INIClass&)
bool ScenarioClass::ReadStartPoints(INIClass & ini)
{
	StartX = -1;               // +0x112C
	StartY = -1;               // +0x1130
	Width = -1;                // +0x1134
	Height = -1;               // +0x1138
	NumberStartingPoints = -1; // +0x113C
	for (Point2D & point : StartingPoints) { // +0x1140
		point = Point2D{0, 0};
	}
	StartX = ini.ReadInteger("Header", "StartX", StartX); // 0x83DE68, 0x83DE70
	StartY = ini.ReadInteger("Header", "StartY", StartY);
	Width = ini.ReadInteger("Header", "Width", Width);
	Height = ini.ReadInteger("Header", "Height", Height);
	NumberStartingPoints = ini.ReadInteger("Header", "NumberStartingPoints", NumberStartingPoints);
	NumCoopHumanStartSpots = ini.ReadInteger("Header", "NumCoopHumanStartSpots", NumCoopHumanStartSpots); // +0x11E4
	// The default is the point's own (zeroed) value. Past the eighth the
	// default and the store run on past the array (over HouseIndices and
	// on), as in the original; the points are reached through the array's
	// address so that the compiler keeps those writes.
	Point2D * const points = StartingPoints; // +0x1140
	for (int i = 0; i < NumberStartingPoints; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX StartPointsPastEight: the executable reads and writes the
			// points past the eighth past the array (over HouseIndices and
			// on), and prints a key past "Waypoint999" into a 12-byte
			// stack buffer (an overrun); this reads such a key and drops
			// its value.
			char key[20];
			std::snprintf(key, sizeof key, "Waypoint%d", i + 1); // 0x83DE24
			Point2D result;
			if (i < 8) {
				points[i] = ini.ReadPoint2D(result, "Header", key, points[i]);
			} else {
				Point2D fallback{0, 0};
				ini.ReadPoint2D(result, "Header", key, fallback);
			}
			continue;
		}
		char key[12]; // the original's stack buffer
		std::sprintf(key, "Waypoint%d", i + 1); // 0x83DE24; sprintf 0x7C8EF4, unbounded
		Point2D result;
		points[i] = ini.ReadPoint2D(result, "Header", key, points[i]); // past the eighth: past the array
	}
	return true;
}

#include "house/houseclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

namespace {

// The executable's 32-bit addition, wrapping.
int AddWrapped(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) + static_cast<unsigned>(right));
}

} // namespace

// gamemd 0x4AC4F0 ScenarioClass::Center_Views() (?)
void ScenarioClass::Center_Views()
{
	int sumX = 0;
	int sumY = 0;
	int sumZ = 0; // summed, then dropped
	int count = 0;
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
	for (int i = 0; i < technos.Count; ++i) { // 0xA8EC88
		TechnoClass const * const techno = technos.Items[i]; // 0xA8EC7C
		// LIBRARY Delta4 (Phobos 0.4): none off the map.
		if (!techno->InLimbo && techno->IsOwnedByCurrentPlayer // +0x81; +0x41A
			&& !(Library::Points && Library::Delta4::Off_Map(techno))) {
			sumX = AddWrapped(sumX, techno->Location.X); // +0x9C
			sumY = AddWrapped(sumY, techno->Location.Y); // +0xA0
			sumZ = AddWrapped(sumZ, techno->Location.Z); // +0xA4
			++count;
		}
	}
	(void)sumZ;
	CoordStruct center{0, 0, 0}; // Z: 0, or 0 / count
	if (count != 0) {
		center.X = sumX / count; // idiv: toward zero
		center.Y = sumY / count;
	} else {
		// Unchecked: no CurrentPlayer faults the executable here.
		CoordStruct coords;
		center.X = HouseClass::CurrentPlayer->GetBaseCenterCoords(&coords)->X; // 0xA83D4C; 0x50DF30
		center.Y = HouseClass::CurrentPlayer->GetBaseCenterCoords(&coords)->Y;
	}
	// Leptons to cells: (v + (v < 0 ? 255 : 0)) >> 8, division toward zero,
	// kept to 16 bits.
	CellStruct const cell{static_cast<short>(center.X / 256), static_cast<short>(center.Y / 256)};
	ScenarioClass * const scenario = Instance; // 0xA8B230, read again for each store
	scenario->View4 = cell;            // +0x349A
	scenario->View3 = scenario->View4; // +0x3496
	scenario->View2 = scenario->View3; // +0x3492
	scenario->View1 = scenario->View2; // +0x348E
	scenario->AltHomeCell = scenario->HomeCell; // +0x210 <- +0x20C
	if (TacticalClass::Instance != nullptr) { // 0x887324
		TacticalClass::Instance->SetTacticalPosition(&center); // 0x6D6070
	}
}

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "evade/evadeclass.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "sidebar/sidebarclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"
#include "wave/waveclass.h"

namespace {

// The house type of a tag type's first trigger, read through both links
// unchecked (see FIX StartTagTypeNoTrigger in Finish_Start: null there
// when either is missing).
HouseTypeClass const * FirstTriggerHouse(TagTypeClass const * type)
{
	TriggerTypeClass const * const trigger = type->FirstTrigger; // +0xA0
	if constexpr (Fixes::Enabled) {
		if (trigger == nullptr) {
			return nullptr;
		}
	}
	return trigger->House; // +0xA4
}

// The zero coordinates at 0xB05488 (its initializer 0x683220 stores 0, 0,
// 0; only this function reads them).
CoordStruct const ZeroCoords{0, 0, 0};

} // namespace

// gamemd 0x684C30 ScenarioClass::Finish_Start() (?)
void ScenarioClass::Finish_Start()
{
	++Unsorted::ScenarioInit; // 0xA8E7AC
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50, read again
		BuildingClass::Array.Items[i]->UpdateConstructionOptions(); // 0xA8EB44; slot 312
	}
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		TabClass::Instance.TabClass::Activate(1); // 0x6D04F0, called directly
		if (SessionClass::Instance.GameMode == 0) { // 0xA8B238: a campaign
			ScenarioClass * const scenario = Instance; // 0xA8B230, read again for each store
			int const home = EvadeClass::Instance.CarryOverGlobals[0] != 0 // 0x8A38E0
				? scenario->AltHomeCell                                    // +0x210
				: scenario->HomeCell;                                      // +0x20C
			CellStruct cell;
			if constexpr (Fixes::Enabled) {
				// FIX FinishStartHomeWaypointBound: the executable reads the
				// waypoint table at the home index unchecked, past it (the
				// bytes around the table) for an index outside 0 to
				// WaypointCount - 1; this takes the zero cell there.
				cell = CellStruct{0, 0};
				if (home >= 0 && home < WaypointCount) {
					cell = scenario->Waypoints[home];
				}
			} else {
				cell = scenario->Waypoints[home]; // +0x632, unchecked
			}
			scenario->View4 = cell;            // +0x349A
			scenario->View3 = scenario->View4; // +0x3496
			scenario->View2 = scenario->View3; // +0x3492
			scenario->View1 = scenario->View2; // +0x348E
			CoordStruct centre{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
			centre.Z = MapClass::Instance.GetZPos(centre); // 0x578080
			RadarClass::Instance.CenterView(&centre);     // 0x653F70
		}
	}

	// The tags the map, the logic and the houses hold. (The vectors' AddItem
	// is in line; a list that cannot grow keeps nothing.)
	for (int i = 0; i < TagTypeClass::ArrayCount; ++i) { // 0xB0E790, read again
		TagTypeClass * const type = TagTypeClass::ArrayItems[i]; // 0xB0E784
		if ((type->GetFlags() & 4) != 0) { // 0x6E61F0
			MapClass::MapTags.AddItem(TagClass::GetInstance(type)); // 0x6E52A0; 0x8B41A8
		}
		if ((type->GetFlags() & 0x10) != 0) {
			LogicClass::LogicTags.AddItem(TagClass::GetInstance(type)); // 0x8B40C8
		}
		if ((type->GetFlags() & 8) != 0) {
			TagClass * const tag = TagClass::GetInstance(type);
			// FIX StartTagTypeNoTrigger: the executable reads the house of a
			// tag type's first trigger through both links unchecked, and in
			// the AllowWin count writes through the house found unchecked (a
			// fault when one is missing); this passes such a tag over.
			HouseTypeClass const * const country = FirstTriggerHouse(tag->Type); // +0x24
			HouseClass * house = nullptr;
			if (!Fixes::Enabled || country != nullptr) {
				house = HouseClass::FindByCountryIndex(country->ArrayIndex); // +0xB8; 0x502D30
			}
			if (house != nullptr) {
				house->RelatedTags.AddItem(tag); // +0x38
			}
		}
	}
	--Unsorted::ScenarioInit;
	for (int i = 0; i < TagTypeClass::ArrayCount; ++i) {
		TagTypeClass const * const type = TagTypeClass::ArrayItems[i];
		if (type->HasAllowWinAction()) { // 0x6E6220
			HouseTypeClass const * const country = FirstTriggerHouse(type);
			HouseClass * house = nullptr;
			if (!Fixes::Enabled || country != nullptr) { // FIX StartTagTypeNoTrigger (as above)
				house = HouseClass::FindByCountryIndex(country->TypeIndex); // +0xB4 here
			}
			if (!Fixes::Enabled || house != nullptr) { // unchecked in the executable
				++house->AllowWinBlocks; // +0x27C
			}
		}
	}

	// FIX FinishStartNoTiberium: the executable reads the first tiberium
	// (Items[0]) for each house without looking at the count, through a
	// stray or null pointer when there is no tiberium kind; this fills no
	// silos then.
	if (Instance->FillSilos && (!Fixes::Enabled || TiberiumClass::Array.Count > 0)) { // +0x34B2
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238, read again
			HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if (house == nullptr) {
				continue;
			}
			long money = house->Available_Money(); // IHouse slot 6
			TiberiumClass const * const ore = TiberiumClass::Array.Items[0]; // 0xB0F4EC
			if (money > ore->Value) { // +0xB8
				do {
					if (house->Available_Storage() <= 0) { // IHouse slot 7
						break;
					}
					house->GiveTiberium(1.0f, 0); // 0x4F9610; the answer dropped
					money -= ore->Value;
				} while (money > ore->Value);
			}
		}
	}

	DisplayClass::Instance.UpdateAllSight(true, false); // 0x4ADCD0
	WaveClass::MakeTables();                            // 0x75F020
	MapClass & map = MapClass::Instance;
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		cell->RecalcAttributes(-1); // 0x47D2B0
	}
	map.RebuildZoneConnections(); // 0x56D6E0
	map.Update_Pathfinding_1();   // 0x56C510
	map.RebuildAllSubzones();     // 0x581F50
	map.MarkBridgeBodies();       // 0x586BF0

	if (Game::ScenarioParticleSystem == nullptr) { // 0xA8ED78
		// Modelling: the executable looks the type up only after operator
		// new gave its block (0x684FF7) and leaves 0xA8ED78 null when that
		// fails; here a failed allocation (out of memory only) comes after
		// the look-up.
		CoordStruct const corner{0xA80, 0xA80, 0};
		int const index = ParticleSystemTypeClass::FindIndexOrAllocate("GasCloudSys"); // 0x83DA90; 0x644630
		Game::ScenarioParticleSystem = GameNew<ParticleSystemClass>(ParticleSystemTypeClass::Array.Items[index],
			corner, nullptr, nullptr, ZeroCoords, nullptr); // 0x7C8E17 (0x100 bytes), 0x62DC50
	}

	if (RulesClass::Instance->OreTwinkle != nullptr) { // 0x8871E0; +0x1870
		map.CellIteratorReset();
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
			if (cell->GetContainedTiberiumValue() != 0 // 0x485020
				&& Instance->Random.RandomRanged(0, RulesClass::Instance->OreTwinkleChance - 1) == 0) { // +0x218; 0x65C7E0; +0x186C
				CoordStruct buffer;
				GameNew<AnimClass>(RulesClass::Instance->OreTwinkle, *cell->GetCoords(&buffer), 0, 1, 0x600u, 0,
					false); // 0x7C8E17 (0x1C8 bytes); slot 18; 0x421EA0
			}
		}
	}
	Detail::SetMinFrameRate(static_cast<unsigned>(RulesClass::Instance->DetailMinFrameRateNormal)); // +0x0; 0x55AF40
	Detail::SetBufferZoneWidth(static_cast<unsigned>(RulesClass::Instance->DetailBufferZoneWidth)); // +0x8; 0x55AF50
}
