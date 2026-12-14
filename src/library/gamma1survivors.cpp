#include "library/gamma1.h"

#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma12a.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "trigger/tagclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's survivors (Survivor.Side#=,
// Survivor.PilotCount=, Survivor.Rookie/Veteran/ElitePilotChance=,
// Survivor.Rookie/Veteran/ElitePassengerChance=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct SurvivorKeys
{
	std::vector<InfantryTypeClass *> Sides; // Survivor.Side#=, by side; null: the side's crew
	int PilotCount = INT_MIN;               // Survivor.PilotCount=; not given: 1 when Crewed
	int PilotChance[3] = {-1, -1, -1};      // rookie, veteran, elite; -1: [General] CrewEscape
	int PassengerChance[3] = {-1, -1, -1};  // -1: the game's own logic
};
std::unordered_map<std::string, SurvivorKeys> Survivors_By_Type; // by the type's ID, upper case

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

SurvivorKeys const * Keys_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return nullptr;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = Survivors_By_Type.find(Upper(type->ID));
	return found != Survivors_By_Type.end() ? &found->second : nullptr;
}

int Rank(TechnoClass const * techno)
{
	return techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
}

TechnoClass * Killer(ObjectClass * attacker)
{
	return attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
}

// The side's crew without the Crewed= check (TechnoClass::GetCrew's
// choice): the side's Crew=, else the rules' by side.
InfantryTypeClass * Side_Crew(int side)
{
	if (InfantryTypeClass * const crew = Crew(side)) {
		return crew;
	}
	RulesClass const * const rules = RulesClass::Instance;
	return side == 0 ? rules->AlliedCrew : side == 1 ? rules->SovietCrew : side == 2 ? rules->ThirdCrew : rules->Technician;
}

// Whether a pilot lives: the given percent, else [General] CrewEscape as
// the game draws for its crew.
bool Pilot_Lives(int chance)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	if (chance < 0) {
		int const drawn = random.RandomRanged(0, 0x7FFFFFFE);
		return FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31) < RulesClass::Instance->CrewEscape;
	}
	return random.RandomRanged(0, 99) < chance;
}

// Placed where the vehicle was: by parachute from the air, else on the
// ground (Unlimbo finds the soldier a spot).
bool Put_Down(FootClass * foot, TechnoClass const * from, bool airborne)
{
	CoordStruct const here = from->Location;
	foot->OnBridge = from->OnBridge;
	if (airborne) {
		return foot->SpawnParachuted(here);
	}
	// Gamma 12A (Antares): placed as gamemd places a crew (ScenarioInit).
	bool const held = Gamma12A::Hold_Init();
	bool const placed = foot->Unlimbo(here, DirType::North);
	Gamma12A::Release_Init(held);
	return placed;
}

// A survivor's orders, as UnitClass::ReceiveDamage gives its crew and
// passengers: a computer's hunts (a passenger joins the vehicle's team).
void Orders(FootClass * foot, TechnoClass const * from, bool selected, bool passenger)
{
	CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0};
	foot->Scatter(nowhere, true, false);
	if (!from->Owner->IsControlledByHuman()) {
		TeamClass * const team = (from->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			? static_cast<FootClass const *>(from)->Team
			: nullptr;
		if (passenger && team != nullptr) {
			team->AddMember(foot, false);
		} else {
			foot->QueueMission(Mission::Hunt, false);
		}
	} else if (!passenger) {
		foot->QueueMission(Mission::Guard, false);
	}
	if (selected) {
		foot->Select();
	}
}

} // namespace

void Read_Survivor_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	SurvivorKeys & keys = Survivors_By_Type[Upper(section)];
	int const sides = SideClass::Array.Count > 3 ? SideClass::Array.Count : 3;
	if (static_cast<int>(keys.Sides.size()) < sides) {
		keys.Sides.resize(static_cast<std::size_t>(sides), nullptr);
	}
	char key[0x20];
	char value[0x20];
	for (int side = 0; side < sides; ++side) {
		std::snprintf(key, sizeof key, "Survivor.Side%d", side);
		if (ini->ReadString(section, key, "", value, sizeof value) != 0) {
			int const index = InfantryTypeClass::FindIndex(value);
			keys.Sides[static_cast<std::size_t>(side)] = index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
		}
	}
	// Gamma 2 (0.2): named Survivor.Pilots.
	keys.PilotCount = ini->ReadInteger(section, Gamma_Series() >= 2 ? "Survivor.Pilots" : "Survivor.PilotCount", keys.PilotCount);
	static char const * const ranks[3] = {"Rookie", "Veteran", "Elite"};
	for (int rank = 0; rank < 3; ++rank) {
		std::snprintf(key, sizeof key, "Survivor.%sPilotChance", ranks[rank]);
		keys.PilotChance[rank] = ini->ReadInteger(section, key, keys.PilotChance[rank]);
		std::snprintf(key, sizeof key, "Survivor.%sPassengerChance", ranks[rank]);
		keys.PassengerChance[rank] = ini->ReadInteger(section, key, keys.PassengerChance[rank]);
	}
}

bool Passengers_Escape(TechnoClass * vehicle, ObjectClass * attacker, bool selected)
{
	SurvivorKeys const * const keys = Keys_Of(vehicle);
	if (keys == nullptr || (vehicle->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	int const chance = keys->PassengerChance[Rank(vehicle)];
	if (chance < 0) {
		return false; // the game's own logic
	}
	FootClass * const transport = static_cast<FootClass *>(vehicle);
	bool const airborne = vehicle->IsInAir();
	CellStruct buffer;
	CellStruct const centre = *vehicle->GetMapCoords(&buffer);
	while (transport->Passengers.FirstPassenger != nullptr) {
		FootClass * const passenger = transport->RemoveFirstPassenger();
		if (passenger == nullptr) {
			break;
		}
		bool placed = false;
		if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < chance) {
			passenger->OnBridge = vehicle->OnBridge;
			if (airborne) {
				placed = passenger->SpawnParachuted(vehicle->Location);
			} else {
				// The vehicle's cell and those around it.
				for (int i = 0; i < CellSpread::NumCells[1] && !placed; ++i) {
					CellStruct const at{static_cast<short>(centre.X + Unsorted::CellSpreadTable[i].X),
						static_cast<short>(centre.Y + Unsorted::CellSpreadTable[i].Y)};
					CoordStruct where{at.X * 256 + 128, at.Y * 256 + 128, 0};
					where.Z = MapClass::Instance.GetZPos(where);
					// Gamma 12A (Antares): as gamemd places a crew.
					bool const held = Gamma12A::Hold_Init();
					placed = passenger->Unlimbo(where, DirType::North);
					Gamma12A::Release_Init(held);
				}
			}
		}
		if (placed) {
			passenger->Transporter = nullptr;
			Orders(passenger, vehicle, selected, true);
		} else {
			// "passengers will always count as having been killed"
			passenger->RegisterDestruction(Killer(attacker));
			passenger->UnInit();
		}
	}
	return true;
}

bool Pilots(TechnoClass * vehicle, ObjectClass * attacker, bool selected)
{
	SurvivorKeys const * const keys = Keys_Of(vehicle);
	if (keys == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = vehicle->GetTechnoType();
	int count = keys->PilotCount != INT_MIN ? keys->PilotCount : type->Crewed ? 1 : 0;
	// Gamma 2: those its thieves killed (VehicleThief.KillPilots=; -1 all).
	int const killed = Gamma2::Pilots_Killed(vehicle);
	count = killed < 0 ? 0 : count > killed ? count - killed : 0;
	// Gamma 5 (0.5, migration): the countries Neutral and Special (found
	// by name, as gamemd finds them) eject their crew, the Technician for
	// a side without its own; before, none.
	if (Gamma_Series() < 5 && vehicle->Owner->Type != nullptr
		&& (Platform_Stricmp(vehicle->Owner->Type->ID, "Neutral") == 0
			|| Platform_Stricmp(vehicle->Owner->Type->ID, "Special") == 0)) {
		count = 0;
	}
	int const side = vehicle->Owner->SideIndex;
	InfantryTypeClass * pilot = side >= 0 && side < static_cast<int>(keys->Sides.size())
		? keys->Sides[static_cast<std::size_t>(side)]
		: nullptr;
	if (pilot == nullptr) {
		pilot = Side_Crew(side);
	}
	int const chance = keys->PilotChance[Rank(vehicle)];
	bool const airborne = vehicle->IsInAir();
	bool tagged = false;
	for (int i = 0; i < count && pilot != nullptr; ++i) {
		bool const lives = Pilot_Lives(chance);
		if (!lives && chance == 0) {
			continue; // not counted as killed
		}
		// Gamma 5 (0.5): Crew.TechnicianChance= (percent; 0 for a vehicle
		// unless given) puts out the side's Technician instead.
		InfantryTypeClass * const kind = Gamma5::Technician_Instead(vehicle, pilot);
		InfantryClass * const survivor = GameNew<InfantryClass>(kind, vehicle->Owner);
		if (lives && Put_Down(survivor, vehicle, airborne)) {
			// Half its strength and the vehicle's experience.
			survivor->Health = kind->Strength / 2;
			survivor->Veterancy = vehicle->Veterancy;
			Orders(survivor, vehicle, selected, false);
			if (!tagged && vehicle->AttachedTag != nullptr && vehicle->AttachedTag->ShouldReplace()) {
				survivor->AttachTrigger(vehicle->AttachedTag);
				tagged = true;
			}
		} else {
			survivor->RegisterDestruction(Killer(attacker));
			survivor->UnInit();
		}
	}
	return true;
}

InfantryTypeClass * Survivor_Side(TechnoClass const * techno)
{
	SurvivorKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || techno->Owner == nullptr) {
		return nullptr;
	}
	int const side = techno->Owner->SideIndex;
	return side >= 0 && side < static_cast<int>(keys->Sides.size()) ? keys->Sides[static_cast<std::size_t>(side)] : nullptr;
}

void Reset_Survivors()
{
	Survivors_By_Type.clear();
}

} // namespace Gamma1
} // namespace Library
