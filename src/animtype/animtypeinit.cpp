// AnimTypeClass::Init: every animation type's art for a theater (wave 18,
// lower range).

#include "animtype/animtypeclass.h"

#include "mix/mixfileclass.h"
#include "theater/theater.h"

#include <cstring>

namespace {

// _makepath(name, null, null, file, extension) (0x7C9FF0): the name, a dot
// unless the extension begins with one, the extension; nothing after the
// name for an empty extension.
void MakePath(char * name, char const * file, char const * extension)
{
	std::strcpy(name, file);
	if (extension[0] != '\0' && extension[0] != '.') {
		std::strcat(name, ".");
	}
	std::strcat(name, extension);
}

// The type's own picture freed (0x7C8B3D, only when it loaded it) and the
// picture forgotten.
void Forget(AnimTypeClass * type)
{
	if (type->Image != nullptr && type->ImageAllocated) { // +0xA4, +0xA8
		::operator delete(static_cast<void *>(type->Image));
		type->ImageAllocated = false;
	}
	type->Image = nullptr;
}

} // namespace

// gamemd 0x427940 AnimTypeClass::Init(TheaterType) (?)
void AnimTypeClass::Init(int theater)
{
	// The theater arrives in ECX.
	for (int i = 0; i < Array.Count; ++i) { // 0x8B4160, read anew each time
		AnimTypeClass * const type = Array.Items[i]; // 0x8B4154
		if (type->DemandLoad) { // +0x35E
			if (type->Theater || type->NewTheater) { // +0x22C, +0x237
				Forget(type);
			}
			continue;
		}
		if (type->Theater) {
			Forget(type);
			char name[0x200];
			// The theater's extension (0x7E1BC6 + theater * 0x70); none
			// for an index outside the six (the executable reads past the
			// table there).
			MakePath(name, type->ID, theater >= 0 && theater < 6 ? Theater::Array[theater].Extension : ""); // +0x24
			type->Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // 0x5B40B0
			if (type->Image == nullptr) {
				MakePath(name, type->ID, ".SHP"); // 0x81834C
				type->Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
			}
		} else if (type->NewTheater) {
			type->Load2DArt(theater); // slot 40
		}
	}
}
