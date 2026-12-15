// Library Delta 4 (Phobos 0.4): chrono sparkle animation customization
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [General] ChronoSparkleDisplayDelay= (24 frames; below 1 read as 1): the
// frames between the ChronoSparkle1 animations on a techno being warped
// (Sparkle_Delay where aircraft, infantry and vehicles count their 24).
// [General] ChronoSparkleBuildingDisplayPositions= (occupantslots; a list
// of building, occupants, occupantslots, all): a building's sparkles
// (Building_Sparkles, BuildingClass::Update's own given up by
// Sparkles_Own) at its centre (its GetCoords; gamemd: its Location), at
// the MuzzleFlashX of each of its occupants, or of each occupant slot
// (Delta 3's Muzzle_Flash: past the tenth too), each slot i on the frames
// where frame + i is a multiple of the delay as gamemd's; occupants or
// slots listed without building still give one at the centre when the
// building has none of them.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>

namespace Library {
namespace Delta4 {

namespace {

enum { AtBuilding = 1, AtOccupants = 2, AtSlots = 4 };

int sparkleDelay = 24;          // ChronoSparkleDisplayDelay=
int sparklePositions = AtSlots; // ChronoSparkleBuildingDisplayPositions=

void Sparkle_At(CoordStruct const & at, int zAdjust)
{
	AnimClass * const anim = new AnimClass(RulesClass::Instance->ChronoSparkle1, at, 0, 1, 0x600, 0, false);
	if (zAdjust != 0) {
		anim->ZAdjust = zAdjust;
	}
}

} // namespace

void Read_Sparkle_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	int const delay = ini->ReadInteger("General", "ChronoSparkleDisplayDelay", sparkleDelay);
	sparkleDelay = delay < 1 ? 1 : delay;
	char value[0x80];
	if (ini->ReadString("General", "ChronoSparkleBuildingDisplayPositions", "", value, sizeof(value)) > 0) {
		int positions = 0;
		bool known = true;
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			while (*word == ' ' || *word == '\t') {
				++word;
			}
			char * end = word + std::strlen(word);
			while (end > word && (end[-1] == ' ' || end[-1] == '\t')) {
				*--end = '\0';
			}
			if (Platform_Stricmp(word, "building") == 0) {
				positions |= AtBuilding;
			} else if (Platform_Stricmp(word, "occupants") == 0) {
				positions |= AtOccupants;
			} else if (Platform_Stricmp(word, "occupantslots") == 0) {
				positions |= AtSlots;
			} else if (Platform_Stricmp(word, "all") == 0) {
				positions |= AtBuilding | AtOccupants | AtSlots;
			} else {
				known = false;
			}
		}
		if (known) {
			sparklePositions = positions;
		}
	}
}

int Sparkle_Delay()
{
	return In_Series() ? sparkleDelay : 24;
}

bool Sparkles_Own()
{
	return In_Series();
}

void Building_Sparkles(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr
		|| RulesClass::Instance->ChronoSparkle1 == nullptr) {
		return;
	}
	BuildingTypeClass const * const type = building->Type;
	int const frame = Unsorted::CurrentFrame;
	bool centre = (sparklePositions & AtBuilding) != 0;
	int muzzles = 0;
	if ((sparklePositions & AtSlots) != 0) {
		if (type->MaxNumberOccupants > 0) {
			muzzles = type->MaxNumberOccupants;
		} else {
			centre = true;
		}
	} else if ((sparklePositions & AtOccupants) != 0) {
		if (building->Occupants.Count > 0) {
			muzzles = building->Occupants.Count;
		} else {
			centre = true;
		}
	}
	if (TacticalClass::Instance != nullptr) {
		for (int i = 0; i < muzzles; ++i) {
			if ((frame + i) % sparkleDelay != 0) {
				continue;
			}
			Point2D pixel;
			TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, Delta3::Muzzle_Flash(type, i));
			CoordStruct render;
			building->GetRenderCoords(&render);
			Sparkle_At(CoordStruct{pixel.X + render.X, pixel.Y + render.Y, render.Z}, -200);
		}
	}
	if (centre && frame % sparkleDelay == 0) {
		CoordStruct at;
		building->GetCoords(&at);
		Sparkle_At(at, 0);
	}
}

void Reset_Sparkles()
{
	sparkleDelay = 24;
	sparklePositions = AtSlots;
}

} // namespace Delta4
} // namespace Library
