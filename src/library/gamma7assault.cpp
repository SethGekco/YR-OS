// Library Gamma 7 (Ares 0.A): [TechnoType] Assaulter.Level=
// (new/buildings/assaulter); gamma7.h.

#include "library/gamma7.h"

#include "ini/iniclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> Levels; // Assaulter.Level=

int Level_Of(TechnoTypeClass const * type)
{
	auto const found = Levels.find(type);
	return found != Levels.end() ? found->second : 0;
}

} // namespace

void Read_Assault_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && ini != nullptr && ini->Exists(type->ID, "Assaulter.Level")) {
		Levels[type] = ini->ReadInteger(type->ID, "Assaulter.Level", 0);
	}
}

bool May_Assault(TechnoTypeClass const * building, TechnoTypeClass const * soldier)
{
	if (!In_Series() || Levels.empty()) {
		return true;
	}
	int const level = Level_Of(building);
	return level >= 0 && level <= Level_Of(soldier);
}

void Reset_Assault()
{
	Levels.clear();
}

} // namespace Gamma7
} // namespace Library
