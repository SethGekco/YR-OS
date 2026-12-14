// Library Gamma 7 (Ares 0.B): the wave fixes. A magnetron wave ends when
// its target leaves the weapon's range (gamemd kept it); a sonic wave
// ends at the weapon's range (gamemd: six cell diagonals); a laser wave
// draws at every detail level. The hooks (WaveClass::Update_Wave,
// DrawLaser) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "library/gamma7.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "wave/waveclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestWaves()
{
	UnitTypeClass & type = *new UnitTypeClass("G7WTANK"); // kept
	WeaponTypeClass & beam = *new WeaponTypeClass("G7WBEAM"); // kept
	beam.Range = 10 * 256;
	type.Weapon[0].WeaponType = &beam;
	FakeUnit owner;
	owner.Type = &type;
	Place(owner, Centre(1, 1));
	FakeUnit target;
	Place(target, Centre(1, 10)); // nine cells off
	owner.Target = &target;
	WaveClass * const wave = static_cast<WaveClass *>(::operator new(sizeof(WaveClass))); // never constructed: the fields only
	wave->Type = WaveType::Magnetron;
	wave->Owner = &owner;
	wave->Target = &target;
	wave->WaveEC = 64;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: gamemd's answer", !Library::Gamma7::Wave_Lost(wave, false) && !Library::Gamma7::Laser_Every_Detail());
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: a magnetron in range holds", !Library::Gamma7::Wave_Lost(wave, false));
	target.Location = Centre(1, 12);
	Check("gamma7: out of range, ends", Library::Gamma7::Wave_Lost(wave, false));
	wave->Type = WaveType::Sonic;
	target.Location = Centre(1, 10);
	Check("gamma7: a sonic wave past six diagonals, in range", !Library::Gamma7::Wave_Lost(wave, true));
	target.Location = Centre(1, 12);
	Check("gamma7: past the range, ends", Library::Gamma7::Wave_Lost(wave, false));
	wave->Type = WaveType::Laser;
	Check("gamma7: a laser as gamemd", !Library::Gamma7::Wave_Lost(wave, false));
	wave->Type = WaveType::Sonic;
	owner.Target = nullptr;
	Check("gamma7: no longer aimed at, ends", Library::Gamma7::Wave_Lost(wave, false));
	Check("gamma7: lasers at every detail", Library::Gamma7::Laser_Every_Detail());
	Library::Clear();
	::operator delete(static_cast<void *>(wave));
	owner.Target = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestWaves();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
