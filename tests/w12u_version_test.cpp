// The version's name (wave 12b, upper range).
// VERIFIES 0x74FAE0
//
// Expected values by hand from the disassembly: "%d.%3.3d" of the global
// instance's major number and this object's minor number. No VERSION.TXT
// is in the working directory, so the texts read are empty.
#include "game/versionclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	VersionClass version;
	char const * const name = version.Version_Name();
	Check("first use: 1.001, the buffer's", name == version.VersionName && std::strcmp(name, "1.001") == 0);
	Check("first use: this minor and the text recorded", version.MinorInit && version.MinorVer == 1 && version.TextInit
		&& !version.MajorInit && version.VersionText[0] == '\0');
	Check("first use: the global's major recorded", VersionClass::Instance.MajorInit
		&& VersionClass::Instance.MajorVer == 1 && VersionClass::Instance.TextInit);

	version.MinorVer = 12;
	version.MajorVer = 7; // not read
	VersionClass::Instance.MajorVer = 3;
	Check("recorded numbers: 3.012", std::strcmp(version.Version_Name(), "3.012") == 0);
	version.MinorVer = 1234;
	Check("a wide minor number: 3.1234", std::strcmp(version.Version_Name(), "3.1234") == 0);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
