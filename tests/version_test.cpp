// VERIFIES 0x74F730
// VERIFIES 0x74FD20
// VERIFIES 0x74FD50
// VERIFIES 0x74FD60
// VERIFIES 0x74FDA0
// VERIFIES 0x74FDB0
// VERIFIES 0x74F730 (VersionClass::VersionClass), 0x74FD20 (Version_Protocol),
// 0x74FD50 (Init_Clipping), 0x74FD60 (Clip_Version), 0x74FDA0 (Min_Version),
// 0x74FDB0 (Max_Version). Expected values worked out by hand from the
// pseudocode and the table bytes at 0x846140.
#include "game/versionclass.h"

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
	VersionClass version;
	Check("constructor zeroes the version", version.Version == 0 && version.MajorVer == 0 && version.MinorVer == 0);
	Check("constructor zeroes the clip range", version.MinClipVer == 0 && version.MaxClipVer == 0);
	Check("constructor clears the flags", !version.VersionInit && !version.MajorInit && !version.MinorInit && !version.TextInit);
	Check("constructor empties the texts", version.VersionName[0] == 0 && version.VersionText[0] == 0);

	Check("Min_Version", VersionClass::Min_Version() == 0x20000);
	Check("Max_Version", VersionClass::Max_Version() == 0x20000);

	Check("protocol of 2.0", VersionClass::Version_Protocol(0x20000) == VersionClass::MultiEventCompression);
	Check("protocol of 1.0", VersionClass::Version_Protocol(0x10000) == VersionClass::MultiEventCompression);
	Check("protocol of 0.2000", VersionClass::Version_Protocol(0x2000) == VersionClass::SingleEventCompression);
	Check("protocol of 0.1800", VersionClass::Version_Protocol(0x1800) == VersionClass::SingleNoCompression);
	Check("protocol of 0.1000", VersionClass::Version_Protocol(0x1000) == VersionClass::SingleNoCompression);
	Check("protocol below the table", VersionClass::Version_Protocol(0x500) == VersionClass::MultiEventCompression);

	version.Init_Clipping();
	Check("Init_Clipping", version.MinClipVer == 0x20000 && version.MaxClipVer == 0x20000);
	Check("clip inside keeps the range", version.Clip_Version(0x10000, 0x30000) == 0x20000
		&& version.MinClipVer == 0x20000 && version.MaxClipVer == 0x20000);
	Check("clip above the range", version.Clip_Version(0x30000, 0x40000) == 0xFFFFFFFFu
		&& version.MinClipVer == 0x20000 && version.MaxClipVer == 0x20000);
	Check("clip below the range", version.Clip_Version(0x1000, 0x1FFFF) == 0
		&& version.MinClipVer == 0x20000 && version.MaxClipVer == 0x20000);

	version.MinClipVer = 0x10000;
	version.MaxClipVer = 0x30000;
	Check("clip narrows both ends", version.Clip_Version(0x18000, 0x28000) == 0x28000
		&& version.MinClipVer == 0x18000 && version.MaxClipVer == 0x28000);
	Check("clip narrows the top only", version.Clip_Version(0x10000, 0x20000) == 0x20000
		&& version.MinClipVer == 0x18000 && version.MaxClipVer == 0x20000);
	Check("clip to a point", version.Clip_Version(0x20000, 0x20000) == 0x20000
		&& version.MinClipVer == 0x20000 && version.MaxClipVer == 0x20000);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
