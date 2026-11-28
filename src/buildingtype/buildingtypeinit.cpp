// BuildingTypeClass::Init: every building type's art for a theater (wave
// 18, lower range).

#include "buildingtype/buildingtypeclass.h"

#include "building/buildingclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "theater/theater.h"

#include <cstring>

SHPStruct * BuildingClass::PowerOffShape = nullptr; // 0x89DDC4
SHPStruct * BuildingClass::WrenchShape = nullptr;   // 0x89DDC8

namespace {

// _makepath(name, null, null, file, the theater's extension) (0x7C9FF0;
// 0x7E1BC6 + theater * 0x70): the name, a dot, the extension; the bare
// name for an index outside the six theaters (the executable reads past
// the table there).
void TheaterName(char * name, char const * file, int theater)
{
	std::strcpy(name, file);
	if (theater >= 0 && theater < 6) {
		std::strcat(name, ".");
		std::strcat(name, Theater::Array[theater].Extension);
	}
}

// A shape given up (0x7C8B3D, then the pointer and its flag cleared): the
// executable frees whatever the pointer holds, its flag unread. (Defined
// after Init, the function its fix is listed under.)
void GiveUp(SHPStruct *& shape, bool & owned);

} // namespace

// gamemd 0x45E970 BuildingTypeClass::Init(TheaterType) (?)
void BuildingTypeClass::Init(int theater)
{
	// The theater arrives in ECX.
	LoadBuildingZShape(); // 0x45E8F0
	BuildingClass::PowerOffShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("POWEROFF.SHP", false)); // 0x819410
	BuildingClass::WrenchShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("WRENCH.SHP", false));     // 0x819404
	if (Array.Count <= 0) { // 0xA83C78
		return;
	}
	int largest = 0;
	for (int i = 0; i < Array.Count; ++i) { // read anew each time
		BuildingTypeClass * const type = Array.Items[i]; // 0xA83C6C
		int const radius = static_cast<signed char>(type->CloakRadiusInCells); // +0x1707
		if (largest <= radius) {
			largest = radius;
		}
		char name[0x200];
		if (type->Theater) { // +0x22C
			if (!type->DemandLoad) { // +0x1760
				// A shape held before is dropped, not freed (quirk kept).
				TheaterName(name, type->ImageFile, theater); // +0x1F8
				type->Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // +0xA4
			} else {
				GiveUp(type->Image, type->ImageAllocated); // +0xA4, +0xA8
			}
			if (!type->DemandLoadBuildup) { // +0x1761
				TheaterName(name, type->BuildupFile, theater); // +0xE5C
				type->Buildup = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // +0xE00
			} else {
				GiveUp(type->Buildup, type->BuildupLoaded); // +0xE00, +0xE04
			}
			if (type->Buildup != nullptr) {
				int const frames = type->Buildup->Frames; // +0x06, signed
				type->BuildingAnimFrame[0].Start = 0;        // +0xF04
				type->BuildingAnimFrame[0].Count = frames;   // +0xF08
				type->BuildingAnimFrame[0].Duration = frames != 0 ? 75 / frames : 1; // +0xF0C, idiv
			}
		} else if (type->NewTheater) { // +0x237
			if (type->DemandLoad) {
				GiveUp(type->Image, type->ImageAllocated);
			}
			if (type->DemandLoadBuildup) {
				GiveUp(type->Buildup, type->BuildupLoaded);
			}
			type->LoadArt(theater); // 0x45F230
		}
	}
	if (largest != 0) {
		// As Init_Cloak_And_ToTile: the old mask deleted (slot 0 with 1),
		// a new BSurface of one byte a pixel, the largest radius plus 16
		// wide and high (operator new(0x20), vtables 0x7E2104, 0x7E2070).
		delete BuildingClass::CloakMask; // 0x89DDC0
		int const size = largest + 16;
		BuildingClass::CloakMask = GameNew<BSurface>(size, size, 1, nullptr);
	}
}

namespace {

void GiveUp(SHPStruct *& shape, bool & owned)
{
	if (shape == nullptr) {
		return;
	}
	bool release = true;
	if constexpr (Fixes::Enabled) {
		// FIX TypeInitFreesArchiveShape: the executable frees whatever the
		// pointer holds, its flag unread (a shape from the archives is no
		// block of its own: the heap is corrupted); this frees only one
		// the type loaded itself (`owned`).
		release = owned;
	}
	if (release) {
		::operator delete(static_cast<void *>(shape)); // 0x7C8B3D
	}
	shape = nullptr;
	owned = false;
}

} // namespace
