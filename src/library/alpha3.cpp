#include "library/alpha3.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/beta3.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "game/globals.h"

#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 3 (alpha3.h).

namespace Library {
namespace Alpha3 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 3;
}

// A type's name (an ID's length).
using Name = char[0x18 + 1];

// The list keys are read as gamemd reads its own lists of the kind (0x80
// characters; comma separated).
constexpr int ListLength = 0x80;
constexpr int MaxDefenses = ListLength / 2;
constexpr int MaxCounts = ListLength / 2;

// [General] FourthBaseDefenseCounts=, -1 entries when not given.
int Counts[MaxCounts];
int CountCount = -1;
// [General] FourthCrew=.
Name Crew = "";
// [General] FourthSurvivorDivisor=, -1 when not given.
int Divisor = -1;
// [AI] FourthBaseDefenses=, DefenseCount -1 when not given.
Name Defenses[MaxDefenses];
int DefenseCount = -1;

void Copy_Name(Name & to, char const * from)
{
	std::strncpy(to, from, sizeof(Name) - 1);
	to[sizeof(Name) - 1] = '\0';
}

enum class Clone
{
	None,
	SpyPlane,
	Fire,
	Animation,
};

// A superweapon type's 1.06 keys, by its ID.
struct SuperKeys
{
	Name ID = "";
	Clone Kind = Clone::None;
	Name Plane = "";              // SpyPlane=, "" not given
	int Planes = -1;              // SpyPlanesNum=, -1 not given
	bool Airstrike = false;       // IsAirstrike=
	AnimTypeClass * Anim = nullptr; // Animation=
	int Targeting = 0;            // AITargetingType=, 0 not given
};
DynamicVectorClass<SuperKeys *> Supers;

SuperKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index]->ID, id) == 0) {
			return Supers.Items[index];
		}
	}
	return nullptr;
}

SuperKeys const * Clone_Of(SuperWeaponTypeClass const * type, Clone kind)
{
	if (type == nullptr || !In_Series()) {
		return nullptr;
	}
	SuperKeys const * const keys = Keys_Of(type->ID);
	return keys != nullptr && keys->Kind != Clone::None && (kind == Clone::None || keys->Kind == kind) ? keys : nullptr;
}

// A plane an airstrike sent, and whether it has fired.
struct Strike
{
	AircraftClass const * Plane;
	bool Fired;

	bool operator==(Strike const & other) const
	{
		return Plane == other.Plane && Fired == other.Fired;
	}
	bool operator!=(Strike const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<Strike> Strikes;

bool Is_Zero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0;
}

} // namespace

void Read_General(CCINIClass * ini)
{
	Read_Campaign_Menu(ini);
	char value[ListLength];
	if (ini->ReadString("General", "FourthBaseDefenseCounts", "", value, sizeof(value)) != 0) {
		CountCount = 0;
		for (char * token = std::strtok(value, ","); token != nullptr && CountCount < MaxCounts;
			token = std::strtok(nullptr, ",")) {
			Counts[CountCount++] = std::atoi(token);
		}
	}
	if (ini->ReadString("General", "FourthCrew", "", value, sizeof(value)) != 0) {
		Copy_Name(Crew, value);
	}
	Divisor = ini->ReadInteger("General", "FourthSurvivorDivisor", Divisor);
	if (ini->ReadString("AI", "FourthBaseDefenses", "", value, sizeof(value)) != 0) {
		DefenseCount = 0;
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0' && DefenseCount < MaxDefenses;
			token = std::strtok(nullptr, ",")) {
			Copy_Name(Defenses[DefenseCount++], token);
		}
	}
}

bool Fourth_Counts_Answer(int side)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Counts_Answer(side);
	}
	if (Beta3::In_Series()) {
		return Beta3::Counts_Answer(side);
	}
	return In_Series() && side == 3 && CountCount != -1;
}

int Fourth_Base_Defense_Count(int side, int difficulty)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Base_Defense_Count(side, difficulty);
	}
	if (Beta3::In_Series()) {
		return Beta3::Base_Defense_Count(side, difficulty);
	}
	return difficulty >= 0 && difficulty < CountCount ? Counts[difficulty] : 0;
}

InfantryTypeClass * Fourth_Crew(int side)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Crew(side);
	}
	if (Beta3::In_Series()) {
		return Beta3::Crew(side);
	}
	if (!In_Series() || side != 3 || Crew[0] == '\0') {
		return nullptr;
	}
	int const index = InfantryTypeClass::FindIndex(Crew);
	return index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

int Fourth_Survivors(int side)
{
	if (!In_Series() || Beta3::In_Series() || side != 3 || Divisor == -1) {
		return -1;
	}
	return Divisor > 0 ? 1 : 0;
}

int Fourth_Base_Defenses(int side)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Base_Defenses(side);
	}
	if (Beta3::In_Series()) {
		return Beta3::Base_Defenses(side);
	}
	return In_Series() && side == 3 ? DefenseCount : -1;
}

BuildingTypeClass * Fourth_Base_Defense(int side, int index)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Base_Defense(side, index);
	}
	if (Beta3::In_Series()) {
		return Beta3::Base_Defense(side, index);
	}
	if (index < 0 || index >= DefenseCount) {
		return nullptr;
	}
	int const found = BuildingTypeClass::FindIndex(Defenses[index]);
	return found != -1 ? BuildingTypeClass::Array.Items[found] : nullptr;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	SuperKeys * keys = Keys_Of(section);
	auto const made = [&]() {
		if (keys == nullptr) {
			keys = new SuperKeys;
			Copy_Name(keys->ID, section);
			Supers.AddItem(keys);
		}
		return keys;
	};
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		Clone kind = Clone::None;
		// CE (Alpha 7): the executable's own type name.
		if (Platform_Stricmp(value, Alpha7::Key("NewSpyPlane", "SpyPlane")) == 0) {
			kind = Clone::SpyPlane;
		} else if (Platform_Stricmp(value, "Fire") == 0) {
			kind = Clone::Fire;
		} else if (Platform_Stricmp(value, "Animation") == 0) {
			kind = Clone::Animation;
		}
		if (kind != Clone::None || keys != nullptr) {
			made()->Kind = kind;
		}
	}
	if (ini->ReadString(section, "SpyPlane", "", value, sizeof(value)) != 0) {
		Copy_Name(made()->Plane, value);
	}
	if (ini->ReadString(section, "SpyPlanesNum", "", value, sizeof(value)) != 0) {
		made()->Planes = ini->ReadInteger(section, "SpyPlanesNum", 0);
	}
	if (ini->ReadString(section, "IsAirstrike", "", value, sizeof(value)) != 0) {
		made()->Airstrike = ini->ReadBool(section, "IsAirstrike", false);
	}
	if (keys != nullptr && keys->Kind == Clone::Animation
		&& ini->ReadString(section, "Animation", "", value, sizeof(value)) != 0) {
		keys->Anim = AnimTypeClass::FindOrAllocate(value);
	}
	if (ini->ReadString(section, "AITargetingType", "", value, sizeof(value)) != 0) {
		made()->Targeting = ini->ReadInteger(section, "AITargetingType", 0);
	}
}

bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::None) != nullptr;
}

bool Is_Spy_Plane_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::SpyPlane) != nullptr;
}

bool Is_Fire_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::Fire) != nullptr;
}

bool Is_Animation_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::Animation) != nullptr;
}

int Spy_Plane_Type(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::SpyPlane);
	if (keys == nullptr) {
		return -1;
	}
	return AircraftTypeClass::FindIndex(keys->Plane[0] != '\0' ? keys->Plane : Alpha1::General.Spyplane);
}

int Spy_Planes_Num(SuperWeaponTypeClass const * type, int original)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::SpyPlane);
	return keys != nullptr && keys->Planes != -1 ? keys->Planes : original;
}

bool Is_Airstrike(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::SpyPlane);
	return keys != nullptr && keys->Airstrike;
}

AnimTypeClass * Clone_Animation(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::Animation);
	return keys != nullptr ? keys->Anim : nullptr;
}

int AI_Kind(SuperWeaponTypeClass const * type)
{
	if (type == nullptr || !In_Series()) {
		return -1;
	}
	bool const clone = Is_Clone(type) || Alpha1::Para_Drop_Clone(type) != nullptr || Alpha2::Is_Dominator_Clone(type)
		|| Alpha2::Is_Nuke_Clone(type) || Alpha4::Is_Clone(type) || Alpha5::Is_Clone(type)
		|| Alpha7::Is_Ion_Cannon(type)
		// 1.10's new kinds ("default for most of new SW" 0: no action
		// unless AITargetingType= is given), NPatch's DropPod likewise.
		|| Alpha8::Is_EMPulse_Clone(type) || Alpha8::Is_Upgrade_Clone(type)
		|| Alpha8::Is_Hunter_Seeker_Clone(type) || Beta1::Is_Drop_Pod_Clone(type);
	if (!clone) {
		return -1;
	}
	SuperKeys const * const keys = Keys_Of(type->ID);
	int number = keys != nullptr && keys->Targeting != 0 ? keys->Targeting : 1;
	if (Alpha7::Renamed()) {
		// CE (Alpha 7, Making_the_AI_use_custom_SuperWeapons.htm): 0 "No
		// action at all (default for most of SW)", a NewParaDrop clone's
		// default 5; the paradrops' target is 5 (1.08: 6). With no action
		// a clone of the executable's own type (CE's clone types) is left
		// to the AI's handling of that type.
		number = keys != nullptr && keys->Targeting != 0 ? keys->Targeting
			: (Alpha1::Para_Drop_Clone(type) != nullptr ? 5 : 0);
		if (number == 5) {
			number = 6;
		}
	}
	return number >= 1 && number <= 13 ? number - 1 : -1;
}

void AI_Fire_As(HouseClass * house, SuperClass * super, int kind)
{
	switch (kind) {
	case 0: { // as the nuclear missile
		if (house->EnemyHouseIndex == -1) {
			break;
		}
		CellStruct cell = house->PreferredTargetCell;
		if (Is_Zero(cell)) {
			if (house->PreferredTargetType == 1) {
				house->PickIonCannonTarget(&cell);
			} else {
				house->PickTargetByType(&cell, house->PreferredTargetType);
			}
		}
		if (!Is_Zero(cell)) {
			house->Fire_SW(house->Supers.FindItemIndex(super), cell);
		}
		break;
	}
	case 2:
		house->Fire_LightningStorm(super);
		break;
	case 5:
	case 6:
	case 8:
	case 11:
		house->Fire_ParaDrop(super);
		break;
	case 7:
		house->Fire_PsyDom(super);
		break;
	case 9:
		house->Fire_GenMutator(super);
		break;
	case 10: { // as the force shield
		CellStruct cell = house->PreferredDefensiveCell2;
		if (Is_Zero(cell)) {
			if (Is_Zero(house->PreferredDefensiveCell)
				|| house->PreferredDefensiveCellStartTime + RulesClass::Instance->AISuperDefenseFrames
					<= Unsorted::CurrentFrame) {
				break;
			}
			cell = house->PreferredDefensiveCell;
		}
		// Gamma 6 (Ares 0.8): no Force Shield on a building at 0% or less.
		if (!Is_Zero(cell) && !Gamma6::Shield_Refused(super->Type, cell)) {
			house->Fire_SW(house->Supers.FindItemIndex(super), cell);
		}
		break;
	}
	default:
		break;
	}
}

void Tag_Airstrike(AircraftClass const * plane)
{
	if (plane != nullptr) {
		Strikes.AddItem(Strike{plane, false});
	}
}

bool Airstrike_Strike(AircraftClass * plane)
{
	for (int index = 0; index < Strikes.Count; ++index) {
		Strike & strike = Strikes.Items[index];
		if (strike.Plane == plane) {
			if (!strike.Fired) {
				strike.Fired = true;
				plane->Fire(plane->Target, 0);
			}
			return true;
		}
	}
	return false;
}

void Untag_Airstrike(AircraftClass const * plane)
{
	for (int index = Strikes.Count - 1; index >= 0; --index) {
		if (Strikes.Items[index].Plane == plane) {
			Strikes.RemoveItem(index);
		}
	}
}

void Reset()
{
	CountCount = -1;
	Crew[0] = '\0';
	Divisor = -1;
	DefenseCount = -1;
	for (int index = 0; index < Supers.Count; ++index) {
		delete Supers.Items[index];
	}
	Supers.Clear();
	Strikes.Clear();
	Reset_Campaign_Menu();
}

} // namespace Alpha3
} // namespace Library
