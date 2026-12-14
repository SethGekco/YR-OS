// Library Gamma 11 (Ares 2.0): the AI's and the super weapons' keys
// (new/scripts, new/superweapons/general, .../targeting, .../types/
// protect, new/speakdelays, new/fakeof): scripts 53, 54 and 55,
// [General] AIFriendlyDistance=, SW.AITargeting=IronCurtain, SW.Group=,
// SW.TimerVisibility=, [AudioVisual] StealthSpeakDelay= and
// SubterraneanSpeakDelay=, [TechnoType] FakeOf= (gamma11.h).

#include "library/gamma11.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

struct SuperKeys
{
	bool Curtain = false;         // SW.AITargeting=IronCurtain
	int Group = 0;                // SW.Group=
	int Visibility = Timer_All;   // SW.TimerVisibility=
};

std::unordered_map<SuperWeaponTypeClass const *, SuperKeys> Supers;

struct GeneralKeys
{
	int FriendlyDistance = -1;    // [General] AIFriendlyDistance= (-1: AISafeDistance)
	double StealthDelay = 0.0;    // [AudioVisual] StealthSpeakDelay=
	double SubterraneanDelay = 0.0; // [AudioVisual] SubterraneanSpeakDelay=
};

GeneralKeys General;

// The gather step being worked out (Gather_For) and when each warning
// last spoke (-1: not yet).
bool GatherOwn = false;
int GatherArgument = 0;
bool Gathering = false;
int SpokeStealth = -1;
int SpokeSubterranean = -1;

struct FakeKeys
{
	std::string Name;             // FakeOf=
	TechnoTypeClass * Resolved = nullptr;
	bool Looked = false;
};

std::unordered_map<TechnoTypeClass const *, FakeKeys> Fakes;

SuperKeys const * Super_Keys(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Supers.empty()) {
		return nullptr;
	}
	auto const found = Supers.find(type);
	return found != Supers.end() ? &found->second : nullptr;
}

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	// Spaces around the word go.
	std::size_t const first = upper.find_first_not_of(" \t");
	std::size_t const last = upper.find_last_not_of(" \t");
	return first == std::string::npos ? std::string() : upper.substr(first, last - first + 1);
}

// Gamemd's "almost charged" (the team script's own test): present, and
// no more of its recharge left than 1 - [AI] AIMinorSuperReadyPercent.
bool Almost_Charged(SuperClass const * super)
{
	if (!super->IsPresent) {
		return false;
	}
	int left = super->RechargeTimer.TimeLeft;
	if (super->RechargeTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - super->RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	int const recharge = super->GetRechargeTime();
	double const share = FPU::Chop_Divide(static_cast<double>(left), static_cast<double>(recharge));
	double const ready = FPU::Chop_Subtract(1.0, static_cast<double>(RulesClass::Instance->AIMinorSuperReadyPercent));
	return share <= ready;
}

// A techno type of any kind by name: vehicles, soldiers, aircraft, then
// buildings.
TechnoTypeClass * Any_Type(char const * name)
{
	int index = UnitTypeClass::FindIndex(name);
	if (index >= 0) {
		return UnitTypeClass::Array.Items[index];
	}
	index = InfantryTypeClass::FindIndex(name);
	if (index >= 0) {
		return InfantryTypeClass::Array.Items[index];
	}
	index = AircraftTypeClass::FindIndex(name);
	if (index >= 0) {
		return AircraftTypeClass::Array.Items[index];
	}
	index = BuildingTypeClass::FindIndex(name);
	return index >= 0 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

bool Watching(HouseClass const * viewer)
{
	return SessionClass::Instance.MultiplayerObserver != 0 || (viewer != nullptr && viewer == HouseClass::Observer);
}

} // namespace

void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool const targeting = ini->Exists(section, "SW.AITargeting");
	if (!targeting && !ini->Exists(section, "SW.Group") && !ini->Exists(section, "SW.TimerVisibility")) {
		return;
	}
	SuperKeys & keys = Supers[type];
	char value[0x40];
	if (targeting) {
		ini->ReadString(section, "SW.AITargeting", "", value, sizeof(value));
		keys.Curtain = Upper(value) == "IRONCURTAIN";
	}
	keys.Group = ini->ReadInteger(section, "SW.Group", keys.Group);
	if (ini->ReadString(section, "SW.TimerVisibility", "", value, sizeof(value)) > 0) {
		static char const * const words[] = {"NONE", "OWNER", "ALLIES", "TEAM", "ENEMIES", "ALL"};
		std::string const word = Upper(value);
		for (int i = 0; i < 6; ++i) {
			if (word == words[i]) {
				keys.Visibility = i;
			}
		}
	}
}

int AI_Mode(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Super_Keys(type);
	return keys != nullptr && keys->Curtain ? static_cast<int>(Targeting_IronCurtain) : -1;
}

int Default_Mode(SuperWeaponTypeClass const * type, int stock)
{
	// The Iron Curtain's own mode (1.0p1: none).
	return In_Series() && type != nullptr && type->Type == 1 ? static_cast<int>(Targeting_IronCurtain) : stock;
}

int Super_Group(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Super_Keys(type);
	return keys != nullptr ? keys->Group : 0;
}

bool Timer_Visible(SuperClass const * super)
{
	if (super == nullptr) {
		return true;
	}
	SuperKeys const * const keys = Super_Keys(super->Type);
	if (keys == nullptr || keys->Visibility == Timer_All) {
		return true;
	}
	HouseClass const * const viewer = HouseClass::CurrentPlayer;
	HouseClass const * const owner = super->Owner;
	// Observers count as allied to every player.
	bool const watching = Watching(viewer);
	bool const own = viewer != nullptr && viewer == owner;
	bool const allied = watching || (viewer != nullptr && owner != nullptr && viewer->IsAlliedWith(owner));
	switch (keys->Visibility) {
	case Timer_None:
		return false;
	case Timer_Owner:
		return own;
	case Timer_Allies:
		return allied && !own;
	case Timer_Team:
		return own || allied;
	case Timer_Enemies:
		return !allied && !own;
	default:
		return true;
	}
}

void Read_AI_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	General.FriendlyDistance = ini->ReadInteger("General", "AIFriendlyDistance", General.FriendlyDistance);
	General.StealthDelay = ini->ReadDouble("AudioVisual", "StealthSpeakDelay", General.StealthDelay);
	General.SubterraneanDelay = ini->ReadDouble("AudioVisual", "SubterraneanSpeakDelay", General.SubterraneanDelay);
}

void Gather_For(bool own, int argument)
{
	Gathering = In_Series();
	GatherOwn = own;
	GatherArgument = argument;
}

int Gather_Cells(int stock)
{
	if (!Gathering || !In_Series()) {
		return stock;
	}
	Gathering = false;
	int const base = GatherOwn && General.FriendlyDistance >= 0 ? General.FriendlyDistance : stock;
	int const cells = base + GatherArgument;
	return cells < 0 ? 0 : cells;
}

int Curtain_Pick(HouseClass * house, int group, SuperClass ** fire)
{
	*fire = nullptr;
	if (!In_Series() || house == nullptr) {
		return Curtain_Fails;
	}
	bool wait = false;
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const super = house->Supers.Items[i];
		if (super == nullptr || super->Type == nullptr || Gamma2::AI_Targeting(super->Type) != Targeting_IronCurtain
			|| Super_Group(super->Type) != group || !super->IsPresent) {
			continue;
		}
		// Gamemd's test: ready, and the house's power full.
		if (super->IsReady && house->GetPowerPercentage() >= 1.0) {
			*fire = super;
			return Curtain_Fire;
		}
		wait = wait || Almost_Charged(super);
	}
	return wait ? Curtain_Waits : Curtain_Fails;
}

bool Detection_Speaks(int detection)
{
	if (!In_Series()) {
		return true;
	}
	bool const under = detection == 2;
	double const minutes = under ? General.SubterraneanDelay : General.StealthDelay;
	int & spoke = under ? SpokeSubterranean : SpokeStealth;
	int const now = Unsorted::CurrentFrame;
	if (minutes > 0.0 && spoke != -1) {
		// Minutes as SpeakDelay counts them: 900 frames each.
		int const frames = FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
		if (now - spoke < frames && now >= spoke) {
			return false;
		}
	}
	spoke = now;
	return true;
}

void Read_Fake_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "FakeOf")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "FakeOf", "", value, sizeof(value));
	FakeKeys & keys = Fakes[type];
	std::string const word = Upper(value);
	keys.Name = word == "NONE" || word == "<NONE>" ? std::string() : std::string(value);
	keys.Resolved = nullptr;
	keys.Looked = false;
}

TechnoTypeClass * Fake_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Fakes.empty()) {
		return nullptr;
	}
	auto found = Fakes.find(type);
	if (found == Fakes.end() || found->second.Name.empty()) {
		return nullptr;
	}
	FakeKeys & keys = found->second;
	if (!keys.Looked) {
		// Any techno type of that name, looked up when first asked.
		keys.Resolved = Any_Type(keys.Name.c_str());
		keys.Looked = true;
	}
	return keys.Resolved;
}

int Shown_Cost(ObjectClass * object, HouseClass * owner)
{
	ObjectTypeClass * type = object->GetType();
	if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		TechnoTypeClass * const fake = Fake_Of(static_cast<TechnoClass *>(object)->GetTechnoType());
		if (fake != nullptr) {
			type = fake;
		}
	}
	return type->GetActualCost(owner);
}

void AI_Cleared()
{
	SpokeStealth = -1;
	SpokeSubterranean = -1;
	Gathering = false;
}

void Reset_AI()
{
	Supers.clear();
	Fakes.clear();
	General = GeneralKeys();
	AI_Cleared();
}

} // namespace Gamma11
} // namespace Library
