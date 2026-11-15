// VERIFIES 0x5175F0 (WOLAPIOptions::Read)
// VERIFIES 0x5176A0 (WOLAPIOptions::IsBit0Clear)
// VERIFIES 0x5176B0 (WOLAPIOptions::IsBit1Clear)
// VERIFIES 0x5176C0 (WOLAPIOptions::IsBit2Clear)
//
// The Westwood Online options word, wave 17b (middle range), read through
// the registry shim. Expected values by hand from the pseudocode.
#include "platform/registry.h"
#include "ui/wolapioptions.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

char const Path[] = "SOFTWARE\\Westwood\\WOLAPI";

} // namespace

int main()
{
	Platform::Registry_Clear();

	// No key: not read, Options as it was.
	WOLAPIOptions options;
	options.Options = 77;
	options.IsRead = true;
	Check("no key", !options.Read() && !options.IsRead && options.Options == 77);

	// A DWORD: read.
	unsigned const value = 0x15;
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, Path, "Options", Platform::RegistryDword, &value, 4);
	Check("a DWORD", options.Read() && options.IsRead && options.Options == 0x15);

	// The bits: 0x15 has bits 0 and 2.
	Check("bit 0 set", !options.IsBit0Clear());
	Check("bit 1 clear", options.IsBit1Clear());
	Check("bit 2 set", !options.IsBit2Clear());
	options.Options = 2;
	Check("only bit 1", options.IsBit0Clear() && !options.IsBit1Clear() && options.IsBit2Clear());

	// Another type: not read, the old word kept.
	unsigned const text = 0x31;
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, Path, "Options", 1, &text, 4); // REG_SZ
	options.Options = 9;
	Check("a value of another type", !options.Read() && !options.IsRead && options.Options == 9);

	// Too long for the four bytes: the query fails.
	unsigned char const wide[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, Path, "Options", Platform::RegistryDword, wide, 8);
	Check("eight bytes", !options.Read() && options.Options == 9);

	// The key under another root is not looked at.
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryClassesRoot, Path, "Options", Platform::RegistryDword, &value, 4);
	Check("another root", !options.Read());

	Platform::Registry_Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17m_woloptions: all passed\n");
	return 0;
}
