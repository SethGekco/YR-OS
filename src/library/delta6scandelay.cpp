// Library Delta 6 (Phobos 0.5): "Target scanning delay optimization";
// delta6.h.
//
// gamemd waits [General] GuardAreaTargetingDelay= (area guard) or
// NormalTargetingDelay= (anything else), plus 0 to 2, between two looks
// for a target (TechnoClass::TargetAndEstimateDamage). From Delta 6
// [General] and each [TechnoType] can give AINormalTargetingDelay=,
// PlayerNormalTargetingDelay=, AIGuardAreaTargetingDelay=,
// PlayerGuardAreaTargetingDelay=, AIAttackMoveTargetingDelay= and
// PlayerAttackMoveTargetingDelay=: the techno's own, else [General]'s,
// else gamemd's value (the attack move's NormalTargetingDelay=), the
// Player ones for a human player's techno and the AI ones otherwise.
//
// Modelled: an attack move is a foot whose mega mission is AttackMove
// (and not on area guard); the 0 to 2 is still added; a map's rules can
// change the [General] ones.
//
// "Force techno targeting in distributed frames to improve performance":
// [General] DistributeTargetingFrame= (no), DistributeTargetingFrame.
// AIOnly= (yes) and [TechnoType] DistributeTargetingFrame= (default
// [General]'s): gamemd's TechnoClass constructor starts every techno's
// targeting timer at 45 frames, so many made in one frame (a campaign
// map's start) look for targets together; from Delta 6 it starts at 0 to
// 15 instead (Distribute_Targeting, at the end of the Unit, Infantry,
// Building and Aircraft constructors); with AIOnly=yes only for a house
// not controlled by a human player. Modelled: the 0 to 15 in place of the
// 45 (the notes: "initiated with a random delay"), from the scenario's
// generator (the same on every machine); the owner the constructor was
// given.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

enum Kind { Normal, GuardArea, AttackMove, Kinds };

char const * const names[Kinds][2] = {{"AINormalTargetingDelay", "PlayerNormalTargetingDelay"},
	{"AIGuardAreaTargetingDelay", "PlayerGuardAreaTargetingDelay"},
	{"AIAttackMoveTargetingDelay", "PlayerAttackMoveTargetingDelay"}};

struct Delays
{
	int Value[Kinds][2] = {{-1, -1}, {-1, -1}, {-1, -1}}; // -1: not given
};

Delays general;
std::unordered_map<TechnoTypeClass const *, Delays> types;

bool distribute = false; // [General] DistributeTargetingFrame=
bool aiOnly = true;      // DistributeTargetingFrame.AIOnly=
std::unordered_map<TechnoTypeClass const *, bool> distributes; // [TechnoType]

bool Read(INIClass * ini, char const * section, Delays & delays)
{
	bool any = false;
	for (int kind = 0; kind < Kinds; ++kind) {
		for (int side = 0; side < 2; ++side) {
			if (ini->Exists(section, names[kind][side])) {
				delays.Value[kind][side] = ini->ReadInteger(section, names[kind][side], delays.Value[kind][side]);
				any = true;
			}
		}
	}
	return any;
}

} // namespace

void Read_Scan_Delay_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read(ini, "General", general);
	distribute = ini->ReadBool("General", "DistributeTargetingFrame", distribute);
	aiOnly = ini->ReadBool("General", "DistributeTargetingFrame.AIOnly", aiOnly);
}

void Read_Scan_Delay_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	auto const found = types.find(type);
	Delays delays = found != types.end() ? found->second : Delays{};
	if (Read(ini, type->ID, delays)) {
		types[type] = delays;
	}
	if (ini->Exists(type->ID, "DistributeTargetingFrame")) {
		auto const known = distributes.find(type);
		distributes[type] = ini->ReadBool(type->ID, "DistributeTargetingFrame",
			known != distributes.end() ? known->second : distribute);
	}
}

void Distribute_Targeting(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || ScenarioClass::Instance == nullptr) {
		return;
	}
	bool on = distribute;
	if (!distributes.empty()) {
		auto const found = distributes.find(techno->GetTechnoType());
		if (found != distributes.end()) {
			on = found->second;
		}
	}
	if (!on || (aiOnly && techno->Owner != nullptr && techno->Owner->IsControlledByHuman())) {
		return;
	}
	techno->TargetingTimer.Start(ScenarioClass::Instance->Random.RandomRanged(0, 15));
}

int Scan_Delay(TechnoClass const * techno, int stock)
{
	if (!In_Series() || techno == nullptr) {
		return stock;
	}
	Kind kind = Normal;
	if (techno->CurrentMission == Mission::Area_Guard) {
		kind = GuardArea;
	} else if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<FootClass const *>(techno)->MegaMission == Mission::AttackMove) {
		kind = AttackMove;
	}
	int const side = techno->Owner != nullptr && techno->Owner->IsControlledByHuman() ? 1 : 0;
	if (!types.empty()) {
		auto const found = types.find(techno->GetTechnoType());
		if (found != types.end() && found->second.Value[kind][side] >= 0) {
			return found->second.Value[kind][side];
		}
	}
	return general.Value[kind][side] >= 0 ? general.Value[kind][side] : stock;
}

void Reset_Scan_Delay()
{
	general = Delays{};
	types.clear();
	distribute = false;
	aiOnly = true;
	distributes.clear();
}

} // namespace Delta6
} // namespace Library
