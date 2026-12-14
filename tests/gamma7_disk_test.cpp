// Library Gamma 7 (Ares 0.A): [AudioVisual] DiskLaserAnimEnabled=, as
// the library reads it. The hook (DiskLaserClass's strike: the
// animation and the weapon's Bright flash) is checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	CCINIClass rules;
	rules.WriteString("AudioVisual", "DiskLaserAnimEnabled", "yes");

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	Check("gamma6: no animations", !Library::Gamma7::Disk_Anims());

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: off by default", !Library::Gamma7::Disk_Anims());
	Library::Read_General(&rules);
	Check("gamma7: DiskLaserAnimEnabled=yes", Library::Gamma7::Disk_Anims());
	Library::Gamma7::Disk_Laser_Struck(nullptr, 100, CoordStruct{0, 0, 0}); // no weapon: nothing

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("cleared: off", !Library::Gamma7::Disk_Anims());
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
