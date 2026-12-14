#include "library/gamma6.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"

#include <string>

// Not game functions: library Gamma 6, Ares 0.7's drop pods
// (new/droppod: [General] DropPodTrailer=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

std::string TrailerName = "SMOKEY"; // DropPodTrailer=
bool TrailerFound = false;          // looked up since the read
AnimTypeClass * Trailer = nullptr;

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
}

} // namespace Gamma6
} // namespace Library
