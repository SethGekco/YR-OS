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
//
// [JumpjetControls] re-enabled (0.3): gamemd reads the section into
// RulesClass and uses none of it; in the series its keys are the
// TechnoTypes' defaults (CruiseHeight= for JumpjetHeight=, WobblesPerSecond=
// for JumpjetWobbles=, WobbleDeviation= for JumpjetDeviation=,
// Acceleration= for JumpjetAccel=; TurnRate=, Speed=, Climb= and the new
// Crash= and NoWobbles= for the Jumpjet-prefixed keys), given where a
// type's rules section leaves its own key out.
//
// Layer deviation (0.3): an airborne jumpjet is in the top layer at or
// above its cruise height and in the air layer below it; with
// [JumpjetControls] AllowLayerDeviation=no (yes by default) or a type's
// JumpjetAllowLayerDeviation=no (over it) it is always in the air layer.
//
// Delta 4 (Phobos 0.4) retired the layer and turning keys: the layers go
// as gamemd's, and a hovering jumpjet vehicle turns to its target when
// the weapon it would fire is not OmniFire= (Delta4::Jumpjet_Faces).

#include "library/delta3.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <map>
#include <optional>
#include <type_traits>

namespace Library {
namespace Delta3 {

namespace {

// [JumpjetControls] TurnToTarget.
bool turnToTarget = false;

// JumpjetTurnToTarget= where a type sets it.
std::map<TechnoTypeClass const *, bool> turnTypes;

// The cell a flying jumpjet's sensors were last put around.
std::map<TechnoClass const *, CellStruct> sensorCells;

// [JumpjetControls] keys given, as the TechnoTypes' defaults.
struct Controls
{
	std::optional<int> TurnRate;   // TurnRate=          JumpjetTurnRate=
	std::optional<int> Speed;      // Speed=             JumpjetSpeed=
	std::optional<double> Climb;   // Climb=             JumpjetClimb=
	std::optional<double> Crash;   // Crash=             JumpjetCrash=
	std::optional<int> Height;     // CruiseHeight=      JumpjetHeight=
	std::optional<double> Accel;   // Acceleration=      JumpjetAccel=
	std::optional<double> Wobbles; // WobblesPerSecond=  JumpjetWobbles=
	std::optional<bool> NoWobbles; // NoWobbles=         JumpjetNoWobbles=
	std::optional<int> Deviation;  // WobbleDeviation=   JumpjetDeviation=
};
Controls controls;

// [JumpjetControls] AllowLayerDeviation.
bool layerDeviation = true;
// JumpjetAllowLayerDeviation= where a type sets it.
std::map<TechnoTypeClass const *, bool> layerTypes;

} // namespace

void Read_Jumpjet_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	turnToTarget = ini->ReadBool("JumpjetControls", "TurnToTarget", turnToTarget);
	layerDeviation = ini->ReadBool("JumpjetControls", "AllowLayerDeviation", layerDeviation);
	char const * const section = "JumpjetControls";
	auto const whole = [&](char const * key, std::optional<int> & into) {
		if (ini->Exists(section, key)) {
			into = ini->ReadInteger(section, key, into.value_or(0));
		}
	};
	auto const real = [&](char const * key, std::optional<double> & into) {
		if (ini->Exists(section, key)) {
			into = ini->ReadDouble(section, key, into.value_or(0.0));
		}
	};
	whole("TurnRate", controls.TurnRate);
	whole("Speed", controls.Speed);
	real("Climb", controls.Climb);
	real("Crash", controls.Crash);
	whole("CruiseHeight", controls.Height);
	real("Acceleration", controls.Accel);
	real("WobblesPerSecond", controls.Wobbles);
	if (ini->Exists(section, "NoWobbles")) {
		controls.NoWobbles = ini->ReadBool(section, "NoWobbles", controls.NoWobbles.value_or(false));
	}
	whole("WobbleDeviation", controls.Deviation);
}

// TechnoTypeClass::LoadFromINI: on the rules pass, the [JumpjetControls]
// keys given for those the type's section leaves out (a map's pass keeps
// what the rules gave); JumpjetAllowLayerDeviation= on any pass.
void Read_Jumpjet_Keys(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini == CCINIClass::INI_Rules) {
		auto const given = [&](char const * key, auto const & control, auto & field) {
			if (control.has_value() && !ini->Exists(section, key)) {
				field = static_cast<std::remove_reference_t<decltype(field)>>(*control);
			}
		};
		given("JumpjetTurnRate", controls.TurnRate, type->JumpjetTurnRate);
		given("JumpjetSpeed", controls.Speed, type->JumpjetSpeed);
		given("JumpjetClimb", controls.Climb, type->JumpjetClimb);
		given("JumpjetCrash", controls.Crash, type->JumpjetCrash);
		given("JumpjetHeight", controls.Height, type->JumpjetHeight);
		given("JumpjetAccel", controls.Accel, type->JumpjetAccel);
		given("JumpjetWobbles", controls.Wobbles, type->JumpjetWobbles);
		given("JumpjetNoWobbles", controls.NoWobbles, type->JumpjetNoWobbles);
		given("JumpjetDeviation", controls.Deviation, type->JumpjetDeviation);
		layerTypes.erase(type);
	}
	if (ini->Exists(section, "JumpjetAllowLayerDeviation")) {
		auto const found = layerTypes.find(type);
		layerTypes[type] = ini->ReadBool(section, "JumpjetAllowLayerDeviation",
			found != layerTypes.end() ? found->second : layerDeviation);
	}
}

// JumpjetLocomotionClass::In_Which_Layer, an airborne jumpjet: whether
// it may go between the air and the top layers.
bool Layer_Deviates(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Delta4::In_Series()) {
		return true;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = layerTypes.find(type);
	return found != layerTypes.end() ? found->second : layerDeviation;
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
	if (Delta4::In_Series()) {
		return Delta4::Jumpjet_Faces(static_cast<UnitClass const *>(object));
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
	controls = Controls{};
	layerDeviation = true;
	layerTypes.clear();
}

} // namespace Delta3
} // namespace Library
