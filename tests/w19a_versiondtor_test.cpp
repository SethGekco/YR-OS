// VERIFIES 0x4E7DE0 (VersionClass::~VersionClass)
//
// The version object's destructor (wave 19a, foundation pass): in the
// executable only the class's vtable put back (the exit destructor of
// VersionClass::Instance); every field after the vtable pointer is left
// as it was, and nothing else is touched. Expected values by hand from the
// disassembly (one store to 0xA8ECE0, then ret).
#include "game/versionclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	alignas(VersionClass) unsigned char storage[sizeof(VersionClass)];
	VersionClass * const version = new (storage) VersionClass();
	version->Version = 0x10001;
	version->MajorVer = 1;
	version->MinorVer = 1;
	std::strcpy(version->VersionName, "1.001");
	std::strcpy(version->VersionText, "Text");
	version->MinClipVer = 0x2000;
	version->MaxClipVer = 0x20000;
	version->VersionInit = 1;
	version->TextInit = 1;

	unsigned char before[sizeof(VersionClass)];
	std::memcpy(before, storage, sizeof(storage));
	unsigned char instanceBefore[sizeof(VersionClass)];
	std::memcpy(instanceBefore, static_cast<void const *>(&VersionClass::Instance), sizeof(VersionClass));

	version->~VersionClass();

	// The bytes after the vtable pointer are the object's fields as left.
	Check("the fields left as they were", std::memcmp(before + sizeof(void *), storage + sizeof(void *),
		sizeof(VersionClass) - sizeof(void *)) == 0);
	Check("Instance untouched", std::memcmp(instanceBefore, static_cast<void const *>(&VersionClass::Instance),
		sizeof(VersionClass)) == 0);

	// A second object made and let go the same way through a new-expression.
	VersionClass * const made = new VersionClass();
	made->Version = 7;
	delete made;
	Check("Instance still untouched", std::memcmp(instanceBefore, static_cast<void const *>(&VersionClass::Instance),
		sizeof(VersionClass)) == 0);

	if (failures == 0) {
		std::printf("w19a_versiondtor: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
