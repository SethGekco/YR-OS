// Wave 26, batch 12: the first Plug and Play modem's FriendlyName
// (ModemRegistry::Friendly_Name, no caller reaches it) over the lobby's
// key tree. Expected values by hand from the disassembly.
// VERIFIES 0x774310
#include "lobby/modemregistry.h"
#include "lobby/registrykeys.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

constexpr unsigned HKLM = RegistryKeys::LocalMachine;

} // namespace

int main()
{
	char buffer[0x20];

	// No keys at all: false, nothing written, nothing left open.
	RegistryKeys::Clear();
	std::memset(buffer, 'x', sizeof buffer);
	Check("empty: false", !ModemRegistry::Friendly_Name(buffer, sizeof buffer) && buffer[0] == 'x'
		&& RegistryKeys::Open_Handles() == 0);

	// The path stops at Modem: false, every key closed.
	RegistryKeys::Add_Key(HKLM, "Enum\\Root\\Modem\\0001");
	Check("no 0000: false", !ModemRegistry::Friendly_Name(buffer, sizeof buffer) && RegistryKeys::Open_Handles() == 0);

	// The key without the value: false, closed.
	RegistryKeys::Add_Key(HKLM, "Enum\\Root\\Modem\\0000");
	Check("no value: false", !ModemRegistry::Friendly_Name(buffer, sizeof buffer) && buffer[0] == 'x'
		&& RegistryKeys::Open_Handles() == 0);

	// The value with its NUL (6 bytes), names compared ignoring case.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, "ENUM\\root\\MODEM\\0000", "FriendlyName", "Hayes");
	Check("value: true", ModemRegistry::Friendly_Name(buffer, sizeof buffer));
	Check("value: copied with its NUL, the rest untouched", std::string(buffer) == "Hayes" && buffer[6] == 'x'
		&& RegistryKeys::Open_Handles() == 0);

	// A smaller size: only that many bytes, no NUL added.
	std::memset(buffer, 'x', sizeof buffer);
	Check("small: true", ModemRegistry::Friendly_Name(buffer, 3));
	Check("small: three bytes", std::memcmp(buffer, "Hayx", 4) == 0 && RegistryKeys::Open_Handles() == 0);

	// Size 0: true, nothing copied.
	std::memset(buffer, 'x', sizeof buffer);
	Check("zero: true, nothing", ModemRegistry::Friendly_Name(buffer, 0) && buffer[0] == 'x');

	// A value longer than 256 bytes cannot be read: false, closed.
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Modem\\0000", "FriendlyName", std::string(300, 'm').c_str());
	std::memset(buffer, 'x', sizeof buffer);
	Check("long: false", !ModemRegistry::Friendly_Name(buffer, sizeof buffer) && buffer[0] == 'x'
		&& RegistryKeys::Open_Handles() == 0);

	RegistryKeys::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
