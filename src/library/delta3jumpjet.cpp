// Library Delta 3: jumpjets (Phobos 0.3, docs/LIBRARIES.md "Delta 3").
//
// Turning to the target: gamemd turns a hovering jumpjet to its target
// only for JumpJetTurn= infantry; [JumpjetControls] TurnToTarget= (no by
// default) and a vehicle type's JumpjetTurnToTarget= (over it) do it for
// jumpjet vehicles too, TurretSpins= ones excepted.
//
// Sensors: a foot's sensors (SensorsSight=) are moved when it reaches a
// cell (FootClass::UpdatePosition), which a flying jumpjet only does when
// it lands; until then they stay around the cell it took off from. In the
// series they follow it from cell to cell in the air (the two places the
// jumpjet locomotor tells the aircraft tracker of a new cell), and on
// landing they come off where they last were.

#include "library/delta3.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <map>

namespace Library {
namespace Delta3 {

namespace {

// [JumpjetControls] TurnToTarget.
bool turnToTarget = false;

// JumpjetTurnToTarget= where a type sets it.
std::map<TechnoTypeClass const *, bool> turnTypes;

// The cell a flying jumpjet's sensors were last put around.
std::map<TechnoClass const *, CellStruct> sensorCells;

} // namespace

void Read_Jumpjet_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	turnToTarget = ini->ReadBool("JumpjetControls", "TurnToTarget", turnToTarget);
}

void Read_Jumpjet_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "JumpjetTurnToTarget")) {
		return;
	}
	auto const found = turnTypes.find(type);
	turnTypes[type] = ini->ReadBool(type->ID, "JumpjetTurnToTarget", found != turnTypes.end() ? found->second : turnToTarget);
}

bool Jumpjet_Turns(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	UnitTypeClass const * const type = static_cast<UnitClass const *>(object)->Type;
	if (type == nullptr || type->TurretSpins) {
		return false;
	}
	auto const found = turnTypes.find(type);
	return found != turnTypes.end() ? found->second : turnToTarget;
}

void Jumpjet_Sensors(FootClass * foot, CellStruct const & cell)
{
	if (!In_Series() || foot == nullptr || foot->Owner == nullptr) {
		return;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	if (type == nullptr || type->SensorsSight == 0) {
		return;
	}
	// Where they are: the last cell given here, else the cell the foot
	// stood on (LastMapCoords; one put into the air without standing
	// anywhere has none, and is left to gamemd's way).
	auto const found = sensorCells.find(foot);
	CellStruct const from = found != sensorCells.end() ? found->second : foot->LastMapCoords;
	if (found == sensorCells.end() && from.X == 0 && from.Y == 0) {
		return;
	}
	if (from.X == cell.X && from.Y == cell.Y) {
		return;
	}
	foot->RemoveSensorsAt(from);
	foot->AddSensorsAt(cell);
	sensorCells[foot] = cell;
}

CellStruct Sensors_Cell(TechnoClass const * techno, CellStruct const & stock)
{
	if (!In_Series()) {
		return stock;
	}
	auto const found = sensorCells.find(techno);
	if (found == sensorCells.end()) {
		return stock;
	}
	CellStruct const cell = found->second;
	sensorCells.erase(found);
	return cell;
}

void Forget_Sensors(TechnoClass const * techno)
{
	sensorCells.erase(techno);
}

void Reset_Jumpjet()
{
	turnToTarget = false;
	turnTypes.clear();
	sensorCells.clear();
}

} // namespace Delta3
} // namespace Library
