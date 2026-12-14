#include "library/gamma6.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's airstrike voices
// (new/airstrike: [TechnoType] VoiceAirstrikeAttack=,
// VoiceAirstrikeAbort=) and 0.8's [General] EnemyWrench=
// (new/enemywrench); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// A type's airstrike voices, each only when given (a name that is no
// sound: not given, as Alpha 5's storm sounds).
struct VoiceKeys
{
	bool AttackGiven = false;
	bool AbortGiven = false;
	int Attack = -1;
	int Abort = -1;
};

std::unordered_map<ObjectTypeClass const *, VoiceKeys> Voices;
bool EnemyWrench = true; // [General] EnemyWrench=

VoiceKeys const * Voices_Of(TechnoClass const * techno)
{
	if (techno == nullptr || Voices.empty()) {
		return nullptr;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = Voices.find(type);
	return found != Voices.end() ? &found->second : nullptr;
}

} // namespace

void Read_Voice_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Voices.erase(object);
	}
	char const * const section = type->ID;
	char value[0x80];
	// A key given (gamemd's loader keeps no empty value; ReadString trims
	// every byte up to 0x20, so no sentinel default can mark a missing key).
	auto const given = [&](char const * key) {
		if (!ini->Exists(section, key)) {
			return false;
		}
		ini->ReadString(section, key, "", value, sizeof(value));
		return true;
	};
	if (given("VoiceAirstrikeAttack")) {
		int const index = VocClass::FindIndex(value);
		if (index >= 0) {
			VoiceKeys & keys = Voices[object];
			keys.AttackGiven = true;
			keys.Attack = index;
		}
	}
	if (given("VoiceAirstrikeAbort")) {
		int const index = VocClass::FindIndex(value);
		if (index >= 0) {
			VoiceKeys & keys = Voices[object];
			keys.AbortGiven = true;
			keys.Abort = index;
		}
	}
}

void Read_Voice_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		EnemyWrench = true;
	}
	EnemyWrench = ini->ReadBool("General", "EnemyWrench", EnemyWrench);
}

int Airstrike_Voice(TechnoClass const * designator, FootClass const * flight, bool abort, int live)
{
	if (!In_Series()) {
		return live;
	}
	for (TechnoClass const * const source : {designator, static_cast<TechnoClass const *>(flight)}) {
		VoiceKeys const * const keys = Voices_Of(source);
		if (keys == nullptr) {
			continue;
		}
		if (abort ? keys->AbortGiven : keys->AttackGiven) {
			return abort ? keys->Abort : keys->Attack;
		}
	}
	return live;
}

bool Enemy_Wrench_Hidden(BuildingClass const * building)
{
	if (!In_Series() || EnemyWrench || building == nullptr || building->Owner == nullptr) {
		return false;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr || (HouseClass::Observer != nullptr && player == HouseClass::Observer)) {
		return false;
	}
	return !player->IsAlliedWith(building->Owner);
}

void Reset_Voices()
{
	Voices.clear();
	EnemyWrench = true;
}

} // namespace Gamma6
} // namespace Library
