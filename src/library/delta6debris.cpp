// Library Delta 6 (Phobos 0.5): "Debris voxel animations limitation"
// (DebrisMinimums=, DebrisTypes.Limit=); delta6.h.
//
// gamemd spends a dying techno's MinDebris..MaxDebris-1 pieces type by
// type over its DebrisTypes=, each drawing 0..its DebrisMaximums= entry
// (at most what is left), and starts the types again until the pieces run
// out (TechnoClass's death); Delta 2 makes it one pass when DebrisMaximums=
// has more than one entry. From Delta 6 [TechnoType] DebrisMinimums= (a
// list of integers) raises each type's draw to its range: the one random
// number gamemd draws picks from minimum..maximum (a minimum above the
// maximum stands for both; a type past the list's end has 0, gamemd's),
// and DebrisTypes.Limit= says whether the types are gone through once
// (default: Delta 2's, DebrisMaximums= with more than one entry).

#include "library/delta2.h"
#include "library/delta6.h"

#include "ini/iniclass.h"
#include "types/technotypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	std::vector<int> Minimums; // DebrisMinimums=
	int Limit = -1;            // DebrisTypes.Limit= (-1: Delta 2's)
};

std::unordered_map<TechnoTypeClass const *, Keys> types;

Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (types.empty() || !In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Debris_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool const minimums = ini->Exists(section, "DebrisMinimums");
	bool const limit = ini->Exists(section, "DebrisTypes.Limit");
	if (!minimums && !limit) {
		return;
	}
	Keys & keys = types[type];
	if (minimums) {
		char value[0x200];
		ini->ReadString(section, "DebrisMinimums", "", value, sizeof(value));
		keys.Minimums.clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			keys.Minimums.push_back(static_cast<int>(std::strtol(piece, nullptr, 10)));
		}
	}
	if (limit) {
		keys.Limit = ini->ReadBool(section, "DebrisTypes.Limit", keys.Limit > 0) ? 1 : 0;
	}
}

int Debris_Count(TechnoTypeClass const * type, int index, int maximum, int magnitude)
{
	Keys const * const keys = Keys_Of(type);
	int const minimum = keys != nullptr && index >= 0 && index < static_cast<int>(keys->Minimums.size())
		? keys->Minimums[static_cast<std::size_t>(index)]
		: 0;
	if (minimum <= 0) {
		return magnitude % (maximum + 1);
	}
	int const top = maximum > minimum ? maximum : minimum;
	return minimum + magnitude % (top - minimum + 1);
}

bool Debris_Limited(TechnoTypeClass const * type)
{
	Keys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Limit >= 0) {
		return keys->Limit > 0;
	}
	return Delta2::Debris_One_Pass(type);
}

void Reset_Debris()
{
	types.clear();
}

} // namespace Delta6
} // namespace Library
