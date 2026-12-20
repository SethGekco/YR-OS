// Library Beta 4 and Beta 5: NPatch Extended's AI production switches (4:
// DisableAIParallelProduction=, EnableAIBuildLimitation=) and superweapon
// target values (13: AIIonCannonSpecialOneValue= to ...ThreeValue=,
// AISWTargetingSpecialValue=); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

struct AiKeys
{
	bool NoParallel = false;     // DisableAIParallelProduction=
	bool BuildLimitation = false; // EnableAIBuildLimitation=
	// AIIonCannonSpecialOneValue= to ...ThreeValue=, per difficulty (the
	// manual gives no default: 0).
	int Special[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
	bool Walls = true; // NPSE 2.0's AIBuildWalls=
};
AiKeys Ai;

// AISWTargetingSpecialValue= of a building type (1 to 3; others: none).
std::unordered_map<TechnoTypeClass const *, int> SpecialTargets;

// A list of up to three integers, the last repeated (as gamemd's
// difficulty lists are filled).
void Read_List(INIClass * ini, char const * section, char const * key, int (&values)[3])
{
	char buffer[128];
	if (ini->ReadString(section, key, "", buffer, sizeof(buffer)) <= 0) {
		return;
	}
	int read = 0;
	char * next = buffer;
	while (read < 3 && *next != '\0') {
		char * end = nullptr;
		long const value = std::strtol(next, &end, 10);
		if (end == next) {
			break;
		}
		values[read++] = static_cast<int>(value);
		next = end;
		while (*next == ',' || *next == ' ' || *next == '\t') {
			++next;
		}
	}
	for (int i = read; i > 0 && i < 3; ++i) {
		values[i] = values[i - 1];
	}
}

} // namespace

void Read_Ai_General(CCINIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		Ai = AiKeys{};
	}
	if (NPSE2()) {
		Ai.Walls = ini->ReadBool("General", "AIBuildWalls", Ai.Walls);
	}
	if (!In_Series()) {
		return;
	}
	// A map's [General] overrides what it gives.
	Ai.NoParallel = ini->ReadBool("General", "DisableAIParallelProduction", Ai.NoParallel);
	Ai.BuildLimitation = ini->ReadBool("General", "EnableAIBuildLimitation", Ai.BuildLimitation);
	static char const * const keys[] = {"AIIonCannonSpecialOneValue", "AIIonCannonSpecialTwoValue",
		"AIIonCannonSpecialThreeValue"};
	for (int i = 0; i < 3; ++i) {
		Read_List(ini, "General", keys[i], Ai.Special[i]);
	}
}

void Read_Ai_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		SpecialTargets.erase(type);
	}
	if (In_Series() && type->WhatAmI() == AbstractType::BuildingType
		&& ini->Exists(type->ID, "AISWTargetingSpecialValue")) {
		SpecialTargets[type] = ini->ReadInteger(type->ID, "AISWTargetingSpecialValue", 0);
	}
}

bool Parallel_Blocked(BuildingClass const * factory)
{
	if (!In_Series() || !Ai.NoParallel || factory == nullptr || factory->Owner == nullptr || factory->Type == nullptr) {
		return false;
	}
	// One factory of a kind making something at a time.
	HouseClass const * const house = factory->Owner;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const other = house->Buildings.Items[i];
		if (other == nullptr || other == factory || other->Factory == nullptr || other->Type == nullptr) {
			continue;
		}
		if (other->Type->Factory == factory->Type->Factory && other->Type->Naval == factory->Type->Naval) {
			return true;
		}
	}
	return false;
}

bool At_Build_Limit(HouseClass * house, TechnoTypeClass * type)
{
	if (!In_Series() || !Ai.BuildLimitation || house == nullptr || type == nullptr || type->BuildLimit <= 0) {
		return false;
	}
	// A positive limit reached answers "not now" (TemporarilyUnbuildable),
	// which gamemd's AI does not skip.
	return house->CanBuild(type, false, false) == CanBuildResult::TemporarilyUnbuildable;
}

bool Special_Target_Value(BuildingTypeClass const * type, int difficulty, int * value)
{
	if (!In_Series() || SpecialTargets.empty() || type == nullptr) {
		return false;
	}
	auto const found = SpecialTargets.find(type);
	if (found == SpecialTargets.end() || found->second < 1 || found->second > 3) {
		return false;
	}
	int const rank = difficulty < 0 ? 0 : difficulty > 2 ? 2 : difficulty;
	*value = Ai.Special[found->second - 1][rank];
	return true;
}

bool Old_Special_Targets()
{
	// NPExt: IsPlug=, IsTemple= and HoverPad= no longer rated (their
	// AIIonCannon...Value= keys are not read).
	return !In_Series();
}

void Reset_Ai()
{
	Ai = AiKeys{};
	SpecialTargets.clear();
}

bool No_Walls()
{
	return NPSE2() && !Ai.Walls;
}

} // namespace Beta4
} // namespace Library
