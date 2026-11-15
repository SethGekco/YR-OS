#include "scenario/scenarioclass.h"

#include "map/mapclass.h"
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
	for (int i = 0; i < NumberStartingPoints; ++i) {
		char key[20]; // 12 bytes in the original: room here for any int
		std::snprintf(key, sizeof key, "Waypoint%d", i + 1); // 0x83DE24; sprintf 0x7C8EF4
		// The default is the point's own (zeroed) value. Past the eighth
		// the original's default and store run on past the array (memory
		// unsafe): the key is still read, its value dropped.
		if (i < 8) {
			Point2D result;
			StartingPoints[i] = ini.ReadPoint2D(result, "Header", key, StartingPoints[i]);
		} else {
			Point2D result;
			Point2D fallback{0, 0};
			ini.ReadPoint2D(result, "Header", key, fallback);
		}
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
		if (!techno->InLimbo && techno->IsOwnedByCurrentPlayer) { // +0x81; +0x41A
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
