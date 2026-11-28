// VERIFIES 0x535B30 (CCINIClass::CCINIClass)
// VERIFIES 0x40DFB0 (CCINIClass::INI_Art initializer)
// VERIFIES 0x40E060 (CCINIClass::INI_UIMD initializer)
// VERIFIES 0x40E110 (CCINIClass::INI_AI initializer)
// VERIFIES 0x40E1C0 (CCINIClass::INI_Unused initializer)
// VERIFIES 0x40E270 (CCINIClass::INI_RA2MD initializer)
//
// The CCINIClass constructor and the five static INIs (wave 24a central
// pass). Expected values by hand from the disassembly of 0x535B30 and the
// initializers:
//
// - The constructor over memory filled with 0xAB: no section, the index
//   empty, no cached section or name, no line comments, Digested (+0x40
//   in the executable) cleared, and the 20 bytes of Digest (+0x41) still
//   0xAB (the executable never writes them).
// - The five statics, read first thing in main: empty the same way,
//   Digested clear, Digest zero (zeroed storage).

#include "ini/cciniclass.h"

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

bool Empty(CCINIClass const & ini)
{
	GenericNode const * const first = ini.Sections.FirstLink();
	return first != nullptr && first->Next() == nullptr // the far sentinel
		&& ini.SectionIndex.Count() == 0 && ini.CurrentSection == nullptr && ini.CurrentSectionName == nullptr
		&& ini.LineComments == nullptr && !ini.Digested;
}

bool DigestIs(CCINIClass const & ini, unsigned char value)
{
	for (unsigned char const byte : ini.Digest) {
		if (byte != value) {
			return false;
		}
	}
	return true;
}

void TestStatics()
{
	CCINIClass * const statics[5] = {&CCINIClass::INI_Art, &CCINIClass::INI_UIMD, &CCINIClass::INI_AI,
		&CCINIClass::INI_Unused, &CCINIClass::INI_RA2MD};
	char const * const names[5] = {"INI_Art", "INI_UIMD", "INI_AI", "INI_Unused", "INI_RA2MD"};
	for (int i = 0; i < 5; ++i) {
		char what[64];
		std::snprintf(what, sizeof(what), "%s: empty, digest zero", names[i]);
		Check(what, Empty(*statics[i]) && DigestIs(*statics[i], 0));
	}
}

void TestConstructor()
{
	alignas(CCINIClass) unsigned char storage[sizeof(CCINIClass)];
	std::memset(storage, 0xAB, sizeof(storage));
	CCINIClass * const ini = new (storage) CCINIClass;
	Check("constructor: empty", Empty(*ini));
	Check("constructor: Digested cleared", !ini->Digested);
	Check("constructor: Digest untouched", DigestIs(*ini, 0xAB));
	ini->~CCINIClass();
}

} // namespace

int main()
{
	TestStatics();
	TestConstructor();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
