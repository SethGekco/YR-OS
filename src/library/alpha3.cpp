#include "library/alpha3.h"

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"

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

} // namespace

void Read_General(CCINIClass * ini)
{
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
	return In_Series() && side == 3 && CountCount != -1;
}

int Fourth_Base_Defense_Count(int difficulty)
{
	return difficulty >= 0 && difficulty < CountCount ? Counts[difficulty] : 0;
}

InfantryTypeClass * Fourth_Crew(int side)
{
	if (!In_Series() || side != 3 || Crew[0] == '\0') {
		return nullptr;
	}
	int const index = InfantryTypeClass::FindIndex(Crew);
	return index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

int Fourth_Survivors(int side)
{
	if (!In_Series() || side != 3 || Divisor == -1) {
		return -1;
	}
	return Divisor > 0 ? 1 : 0;
}

int Fourth_Base_Defenses(int side)
{
	return In_Series() && side == 3 ? DefenseCount : -1;
}

BuildingTypeClass * Fourth_Base_Defense(int index)
{
	if (index < 0 || index >= DefenseCount) {
		return nullptr;
	}
	int const found = BuildingTypeClass::FindIndex(Defenses[index]);
	return found != -1 ? BuildingTypeClass::Array.Items[found] : nullptr;
}

void Reset()
{
	CountCount = -1;
	Crew[0] = '\0';
	Divisor = -1;
	DefenseCount = -1;
}

} // namespace Alpha3
} // namespace Library
