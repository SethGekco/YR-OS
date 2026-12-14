#include "library/gamma6.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/voxclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/beta1.h"
#include "library/gamma1.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.7's drop pods
// (new/droppod: [General] DropPodTrailer=, DropPodTypes=,
// DropPodMinimum=, DropPodMaximum=; new/superweapons/types/droppod:
// Type=DropPod, DropPod.Types=, DropPod.Veterancy=, DropPod.Minimum=,
// DropPod.Maximum=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

std::string TrailerName = "SMOKEY"; // DropPodTrailer=
bool TrailerFound = false;          // looked up since the read
AnimTypeClass * Trailer = nullptr;

// [General] DropPodTypes=, DropPodMinimum=, DropPodMaximum=.
std::vector<InfantryTypeClass *> GeneralTypes;
int GeneralMinimum = 0;
int GeneralMaximum = 0;

// A Type=DropPod weapon's keys, each only when given.
struct PodKeys
{
	bool HasTypes = false;
	std::vector<InfantryTypeClass *> Types;
	double Veterancy = 2.0; // elite
	bool HasMinimum = false;
	int Minimum = 0;
	bool HasMaximum = false;
	int Maximum = 0;
};
std::unordered_map<SuperWeaponTypeClass const *, PodKeys> Pods;

// A list of infantry types; a name that is no infantry type is left out.
std::vector<InfantryTypeClass *> Infantry_List(char * value)
{
	std::vector<InfantryTypeClass *> list;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		int const index = InfantryTypeClass::FindIndex(piece);
		if (index >= 0) {
			list.push_back(InfantryTypeClass::Array.Items[index]);
		}
	}
	return list;
}

// A cell a pod may come down on: on the map, nothing on it, the soldier
// able to stand there, and none of this launch's pods bound for it.
bool Clear_Ground(InfantryTypeClass const * kind, CellStruct const & at, std::vector<CellStruct> const & taken)
{
	MapClass & map = MapClass::Instance;
	if (!map.IsWithinUsableArea(at, false)) {
		return false;
	}
	CellClass * const cell = map.GetCellAt(at);
	if (cell == &MapClass::InvalidCell || cell->FirstObject != nullptr) {
		return false;
	}
	for (CellStruct const & other : taken) {
		if (other.X == at.X && other.Y == at.Y) {
			return false;
		}
	}
	return cell->IsClearToMove(kind->SpeedType, true, false, -1, static_cast<MovementZone>(kind->MovementZone), -1, false);
}

// The first clear cell of the nine about `around` (the spread table's
// first ring).
bool Landing(InfantryTypeClass const * kind, CellStruct const & around, std::vector<CellStruct> const & taken,
	CellStruct & at)
{
	for (int i = 0; i < CellSpread::NumCells[1]; ++i) {
		CellStruct const here{static_cast<short>(around.X + Unsorted::CellSpreadTable[i].X),
			static_cast<short>(around.Y + Unsorted::CellSpreadTable[i].Y)};
		if (Clear_Ground(kind, here, taken)) {
			at = here;
			return true;
		}
	}
	return false;
}

// One soldier sent down by pod, as Beta 1 sends NPatch's (gamemd's drop
// pod reinforcements: FootClass::RideDropPod), with at least `veterancy`.
bool Send_Down(InfantryTypeClass * kind, HouseClass * house, CellStruct const & at, double veterancy)
{
	++Unsorted::ScenarioInit;
	ObjectClass * const made = kind->CreateObject(house);
	--Unsorted::ScenarioInit;
	if (made == nullptr) {
		return false;
	}
	FootClass * const object = static_cast<FootClass *>(made);
	object->IsInitiated = true;
	if (object->Veterancy.Veterancy < veterancy) {
		object->Veterancy.Veterancy = static_cast<float>(veterancy);
	}
	Beta1::Ride_Down(object, at);
	return true;
}

} // namespace

void Read_Drop_Pod(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		TrailerName = "SMOKEY";
	}
	char value[0x20];
	if (ini->ReadString("General", "DropPodTrailer", "", value, sizeof(value)) != 0) {
		TrailerName = value;
	}
	TrailerFound = false;
	Trailer = nullptr;
	if (ini == CCINIClass::INI_Rules) {
		GeneralTypes.clear();
		GeneralMinimum = 0;
		GeneralMaximum = 0;
	}
	char list[0x200];
	if (ini->ReadString("General", "DropPodTypes", "", list, sizeof(list)) != 0) {
		GeneralTypes = Infantry_List(list);
	}
	GeneralMinimum = ini->ReadInteger("General", "DropPodMinimum", GeneralMinimum);
	GeneralMaximum = ini->ReadInteger("General", "DropPodMaximum", GeneralMaximum);
}

void Read_Drop_Pod_Super(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Pods.erase(type);
	}
	char const * const section = type->ID;
	bool const types = ini->Exists(section, "DropPod.Types");
	bool const veterancy = ini->Exists(section, "DropPod.Veterancy");
	bool const minimum = ini->Exists(section, "DropPod.Minimum");
	bool const maximum = ini->Exists(section, "DropPod.Maximum");
	if (!types && !veterancy && !minimum && !maximum) {
		return;
	}
	PodKeys & keys = Pods[type];
	if (types) {
		char list[0x200];
		ini->ReadString(section, "DropPod.Types", "", list, sizeof(list));
		keys.HasTypes = true;
		keys.Types = Infantry_List(list);
	}
	keys.Veterancy = ini->ReadDouble(section, "DropPod.Veterancy", keys.Veterancy);
	if (minimum) {
		keys.HasMinimum = true;
		keys.Minimum = ini->ReadInteger(section, "DropPod.Minimum", keys.Minimum);
	}
	if (maximum) {
		keys.HasMaximum = true;
		keys.Maximum = ini->ReadInteger(section, "DropPod.Maximum", keys.Maximum);
	}
}

int Drop_Pod_Count(SuperWeaponTypeClass const * type, Randomizer & random)
{
	auto const found = Pods.find(type);
	PodKeys const * const keys = found != Pods.end() ? &found->second : nullptr;
	int const low = keys != nullptr && keys->HasMinimum ? keys->Minimum : GeneralMinimum;
	int const high = keys != nullptr && keys->HasMaximum ? keys->Maximum : GeneralMaximum;
	return random.RandomRanged(low, high);
}

std::vector<InfantryTypeClass *> const & Drop_Pod_Types(SuperWeaponTypeClass const * type)
{
	auto const found = Pods.find(type);
	return found != Pods.end() && found->second.HasTypes ? found->second.Types : GeneralTypes;
}

double Drop_Pod_Veterancy(SuperWeaponTypeClass const * type)
{
	auto const found = Pods.find(type);
	double veterancy = found != Pods.end() ? found->second.Veterancy : 2.0;
	if (veterancy < 0.0) {
		veterancy = 0.0;
	}
	RulesClass const * const rules = RulesClass::Instance;
	if (rules != nullptr && veterancy > rules->VeteranCap) {
		veterancy = rules->VeteranCap;
	}
	return veterancy;
}

int Launch_Drop_Pod(SuperClass * super, CellStruct const & cell)
{
	if (!In_Series() || super == nullptr || super->Owner == nullptr || ScenarioClass::Instance == nullptr) {
		return 0;
	}
	// EVA.Activated= (EVA_DropPodActivated), as gamemd announces its own
	// weapons' launches.
	char const * const line = Gamma1::Announce_Line("EVA_DropPodActivated");
	if (HouseClass::MuteSWLaunches == 0) {
		VoxClass::Play(line, -1, -1);
	}
	std::vector<InfantryTypeClass *> const & types = Drop_Pod_Types(super->Type);
	if (types.empty()) {
		return 0;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	int const count = Drop_Pod_Count(super->Type, random);
	double const veterancy = Drop_Pod_Veterancy(super->Type);
	// "If a unit cannot find a place to land ... another random unit and
	// new cell close to the last cell are picked", three retries a unit.
	std::vector<CellStruct> taken;
	CellStruct cursor = cell;
	int retries = 0;
	int placed = 0;
	while (placed < count) {
		InfantryTypeClass * const kind = types[static_cast<std::size_t>(random.RandomRanged(0, static_cast<int>(types.size()) - 1))];
		CellStruct at{};
		if (kind != nullptr && Landing(kind, cursor, taken, at) && Send_Down(kind, super->Owner, at, veterancy)) {
			taken.push_back(at);
			cursor = at;
			++placed;
			continue;
		}
		if (++retries > 3 * count) {
			break;
		}
		cursor = CellStruct{static_cast<short>(cursor.X + random.RandomRanged(-2, 2)),
			static_cast<short>(cursor.Y + random.RandomRanged(-2, 2))};
	}
	return placed;
}

char const * Kind_Eva(SuperWeaponTypeClass const * type, int which, char const * line)
{
	if (!In_Series() || type == nullptr) {
		return line;
	}
	static char const * const pods[3] = {"EVA_DropPodDetected", "EVA_DropPodReady", "EVA_DropPodActivated"};
	static char const * const hunters[3] = {"EVA_HunterSeekerDetected", "EVA_HunterSeekerReady", "EVA_HunterSeekerLaunched"};
	int const kind = Gamma1::New_Kind(type);
	if (which >= 0 && which < 3 && (kind == 4 || kind == 5)) {
		return kind == 4 ? pods[which] : hunters[which];
	}
	return line;
}

AnimTypeClass * Drop_Pod_Trailer_Type()
{
	if (!In_Series()) {
		return nullptr;
	}
	if (!TrailerFound) {
		// Once (gamemd finds SMOKEY by name for every pod every six
		// frames); a name that is no animation (none) makes no trailer.
		TrailerFound = true;
		int const index = AnimTypeClass::FindIndex(TrailerName.c_str()); // 0x427CB0
		Trailer = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr;
	}
	return Trailer;
}

void Drop_Pod_Trailer(CoordStruct const & where)
{
	if (!In_Series() || Unsorted::CurrentFrame % 6 != 0) {
		return;
	}
	if (AnimTypeClass * const type = Drop_Pod_Trailer_Type()) {
		new AnimClass(type, where, 0, 1, 0x600, 0, false); // gamemd's smoke's
	}
}

void Reset_Drop_Pod()
{
	TrailerName = "SMOKEY";
	TrailerFound = false;
	Trailer = nullptr;
	GeneralTypes.clear();
	GeneralMinimum = 0;
	GeneralMaximum = 0;
	Pods.clear();
}

} // namespace Gamma6
} // namespace Library
