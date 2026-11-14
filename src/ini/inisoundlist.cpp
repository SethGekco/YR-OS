// INIClass's TypeList<int> reader for lists of sounds.

#include "ini/iniclass.h"

#include "audio/vocclass.h"
#include "runtime/vectorclass.h"

#include <cstring>

// gamemd 0x525430 INIClass::ReadSoundList(char const *, char const *, TypeList<int>) (?)
DynamicVectorClass<int> * INIClass::ReadSoundList(DynamicVectorClass<int> * result, char const * section,
	char const * key, DynamicVectorClass<int> const & defaults)
{
	char buffer[128];
	if (ReadString(section, key, "", buffer, sizeof buffer) == 0) { // 0x889F64; 0x528A10
		// A vector made empty (no storage, initialized), given the
		// defaults' storage by VectorClass's assignment (0x478720), then
		// their Count and CapacityIncrement.
		*result = defaults;
		return result;
	}
	// A local list (VectorClass(0, null), 0x477BE0; growth 10), filled
	// with AddItem in line.
	DynamicVectorClass<int> list(0, nullptr);
	list.CapacityIncrement = 10;
	// The C runtime's strtok (0x7C9CC2) with "," (0x817F70).
	for (char * name = std::strtok(buffer, ","); name != nullptr && *name != '\0'; name = std::strtok(nullptr, ",")) {
		if (VocClass * const sound = VocClass::Find(name)) { // 0x751520
			list.AddItem(VocClass::IndexOf(sound));         // 0x7515C0
		}
	}
	// The answer is a copy of the list (0x477B60 and the two counts); the
	// list is freed.
	*result = list;
	return result;
}
