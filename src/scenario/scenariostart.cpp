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
