// VERIFIES 0x65CA80
// VERIFIES 0x65D420
// VERIFIES 0x65CA80 (RawFileClass::RawFileClass) and 0x65D420
// (RawFileClass::HasHandle). Expected values read off the pseudocode.
#include "file/rawfileclass.h"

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

} // namespace

int main()
{
	char const * name = "RULESMD.INI";
	RawFileClass file(name);
	Check("name kept, not copied", file.FileName == name);
	Check("closed", file.Handle == -1 && !file.HasHandle());
	Check("no bias", file.FilePointer == 0 && file.FileSize == -1);
	Check("no access", file.FileAccess == FileAccessMode::None);
	Check("CD check on", !file.SkipCDCheck);
	Check("time zero", file.FatTime == 0 && file.FatDate == 0);
	Check("name not owned", !file.FileNameAllocated);
	file.Handle = 12;
	Check("has handle", file.HasHandle());
	file.Handle = 0;
	Check("handle 0 counts as open", file.HasHandle());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
