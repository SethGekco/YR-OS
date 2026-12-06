// VERIFIES 0x5176D0 (WOLAPIOptions::Write)
//
// The Westwood Online options word written (wave 25b, middle range),
// through the registry shims (platform/registry.h and the created keys of
// platform/serverregistration.h). Expected values by hand from the
// pseudocode. The shim's write takes only a created key's handle, so the
// key is made here each time (no value before it: the open fails, the
// create succeeds).
#include "platform/registry.h"
#include "platform/serverregistration.h"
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

long refusedCreates = 0;

long Refuse(unsigned, char const *, unsigned, void ** key)
{
	++refusedCreates;
	*key = nullptr;
	return 5; // ERROR_ACCESS_DENIED
}

} // namespace

int main()
{
	Platform::Registry_Clear();
	Platform::Registry_Clear_Created();

	WOLAPIOptions options;
#ifndef _WIN32
	// Not on Windows (wave 28d): without a handler the keys are the system's there, not the shim's table. It would write the game's own key.
	// No key: made, the value set, then read back.
	options.Options = 77;
	options.IsRead = false;
	Check("write: made and set", options.Write(0x15));
	Check("write: the key made", Platform::Registry_Key_Created(Platform::RegistryLocalMachine, Path));
	Check("write: read back", options.IsRead && options.Options == 0x15);
	unsigned stored = 0;
	unsigned type = 0;
	unsigned size = 4;
	void * key = nullptr;
	Check("write: the value a DWORD", Platform::Registry_Open_Key(Platform::RegistryLocalMachine, Path, 0xF003F, &key) == 0
		&& Platform::Registry_Query_Value(key, "Options", &type, &stored, &size) == 0 && type == 4 && size == 4
		&& stored == 0x15);
	Platform::Registry_Close_Key(key);

#endif
	// Neither opened nor made: false, nothing read again.
	Platform::Registry_Clear();
	Platform::Registry_Clear_Created();
	auto const saved = Platform::RegistryCreateKeyHandler;
	Platform::RegistryCreateKeyHandler = &Refuse;
	options.Options = 9;
	options.IsRead = true;
	Check("write: refused", !options.Write(3) && refusedCreates == 1);
	Check("write: refused, IsRead and Options as they were", options.IsRead && options.Options == 9);
	Platform::RegistryCreateKeyHandler = saved;

	Platform::Registry_Clear();
	Platform::Registry_Clear_Created();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
