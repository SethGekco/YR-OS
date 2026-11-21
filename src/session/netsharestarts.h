#pragma once

#include "runtime/vectorclass.h"
#include "core/basicstructures.h"

// The multiplayer start cells handed to the houses when a scenario is read
// (wave 21a, lobby pass). The executable keeps them with the lobby's code
// (netshare.cpp, 0x5EE6F0 and 0x5EE9D0). Named by behavior.
namespace NetShare {

// (?) One start cell picked for the house of `houseIndex` (a __fastcall:
// `result` in ECX, the index in EDX; ret 0xC) from `cells`, `taken`
// holding one byte per cell. By how many cells are taken already:
//   - none, with `first`: a random cell (Scenario's Random,
//     RandomRanged(0, Count - 1));
//   - exactly two, without `first`: RandomRanged(0, Count - 3) = r, then
//     the (r + 1)th free cell; when there is none, as below;
//   - exactly one: the free cell nearest the taken one;
//   - otherwise (none without `first`, three or more, or two with
//     `first`): the free cell farthest from the taken ones.
// Distances are sums of the game's square roots truncated to shorts; ties
// keep the first cell. The cell is marked taken, the house written to
// ScenarioClass::HouseIndices, and the cell copied to `result`.
CellStruct * Pick_Starting_Cell(CellStruct * result, int houseIndex, DynamicVectorClass<CellStruct> * cells,
	unsigned char * taken, bool first);

// (?) Every house that takes part (its type not MultiplayPassive) given its
// base's spawn cell from the scenario's start cells
// (ScenarioClass::StartingCells): the humans first, each keeping the cell
// ScenarioClass::HouseIndices already gives it (the last one naming it)
// or picking one with `first` set, then the computer players with it
// clear. `official` arrives in CL and is moved to DL for StartingCells,
// which does not read it. ReadScenarioINI calls it.
void Assign_Starting_Points(bool official);

} // namespace NetShare
