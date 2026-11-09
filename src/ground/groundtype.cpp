#include "ground/groundtype.h"

#include "platform/stricmp.h"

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
	// The original compares with "<none>" (the string at 0x817474) before
	// testing the pointer for null, so a null name reaches _stricmp; here
	// the null test comes first with the same result for every non-null
	// name.
	if (name != nullptr && Platform_Stricmp(name, "<none>") != 0) {
		for (int i = 0; i < 12; ++i) {
			if (Platform_Stricmp(name, LandNames[i]) == 0) {
				return static_cast<LandType>(i);
			}
		}
	}
	return LandType::None;
}
