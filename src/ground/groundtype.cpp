#include "ground/groundtype.h"

#include "platform/stricmp.h"
#include "runtime/fixes.h"

namespace GroundType {

char const * const LandNames[12] = {
	"Clear", "Road", "Water", "Rock", "Wall", "Tiberium",
	"Beach", "Rough", "Ice", "Railroad", "Tunnel", "Weeds",
};

Data Array[12];

} // namespace GroundType

// gamemd 0x48DF80 GroundType::GetLandTypeFromName(char const *)
LandType GroundType::GetLandTypeFromName(char const * name)
{
	// The executable compares with "<none>" (the string at 0x817474)
	// before testing the pointer for null, so a null name reaches
	// _stricmp (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX GroundTypeNullName: the executable hands a null name to
		// _stricmp before its own null test (a fault); this answers None
		// for it.
		if (name == nullptr) {
			return LandType::None;
		}
	}
	if (Platform_Stricmp(name, "<none>") != 0 && name != nullptr) {
		for (int i = 0; i < 12; ++i) {
			if (Platform_Stricmp(name, LandNames[i]) == 0) {
				return static_cast<LandType>(i);
			}
		}
	}
	return LandType::None;
}
