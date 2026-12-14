// Library Gamma 6 (Ares 0.8): an expiring [Animation] Scorch=yes
// animation leaves an [AudioVisual] SmallFire= on its object; Flamer=yes a
// SmallFire close by, half the time another farther off, half the time a
// LargeFire between; none on water, beach, ice or rock, none when the
// fire is not set. The hook (AnimClass::Update's end) is checked by the
// code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <cstdlib>

using namespace W12n;

namespace {

void TestFires(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	AnimTypeClass * const savedSmall = rules.SmallFire;
	AnimTypeClass * const savedLarge = rules.LargeFire;
	AnimTypeClass & small = *AnimTypeClass::FindOrAllocate("G6SMALLFIRE");
	AnimTypeClass & large = *AnimTypeClass::FindOrAllocate("G6LARGEFIRE");
	AnimTypeClass & napalm = *AnimTypeClass::FindOrAllocate("G6NAPALM");
	AnimTypeClass & flames = *AnimTypeClass::FindOrAllocate("G6FLAMES");
	AnimTypeClass & plain = *AnimTypeClass::FindOrAllocate("G6PLAINANIM");
	AnimTypeClass & both = *AnimTypeClass::FindOrAllocate("G6BOTHANIM");
	napalm.Scorch = true;
	flames.Flamer = true;
	both.Scorch = true;
	both.Flamer = true;
	rules.SmallFire = &small;
	rules.LargeFire = &large;
	CoordStruct const land = Centre(5, 5);
	CellClass & wet = world.At(12, 12);
	LandType const before = wet.Land;
	wet.Land = LandType::Water;
	CoordStruct const water = Centre(12, 12);
	Randomizer random(5);
	Library::Gamma6::ExpiryFire fires[3];

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: no fires", Library::Gamma6::Expiry_Fires(&napalm, land, random, fires) == 0
		&& Library::Gamma6::Expiry_Fires(&flames, land, random, fires) == 0);
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: Scorch=, a SmallFire on its object", Library::Gamma6::Expiry_Fires(&napalm, land, random, fires) == 1
		&& fires[0].Type == &small && fires[0].Attached && fires[0].Where.X == land.X && fires[0].Where.Y == land.Y);
	Check("gamma6: not on water", Library::Gamma6::Expiry_Fires(&napalm, water, random, fires) == 0);
	// Flamer=: over many expiries, one to three fires, the first a
	// SmallFire within a quarter cell, every count seen, LargeFire only
	// within half a cell, none attached.
	bool shape = true;
	bool seen[4] = {};
	for (int n = 0; n < 64; ++n) {
		int const count = Library::Gamma6::Expiry_Fires(&flames, land, random, fires);
		shape = shape && count >= 1 && count <= 3 && fires[0].Type == &small && std::abs(fires[0].Where.X - land.X) <= 64
			&& std::abs(fires[0].Where.Y - land.Y) <= 64;
		for (int i = 0; i < count && shape; ++i) {
			shape = !fires[i].Attached && (fires[i].Type != &large || (std::abs(fires[i].Where.X - land.X) <= 128
				&& std::abs(fires[i].Where.Y - land.Y) <= 128));
		}
		if (count >= 1 && count <= 3) {
			seen[count] = true;
		}
	}
	Check("gamma6: Flamer=, one to three fires", shape && seen[1] && seen[2] && seen[3]);
	Check("gamma6: Scorch= with Flamer=, only Flamer's", Library::Gamma6::Expiry_Fires(&both, land, random, fires) >= 1
		&& !fires[0].Attached);
	Check("gamma6: neither, none", Library::Gamma6::Expiry_Fires(&plain, land, random, fires) == 0);
	rules.SmallFire = nullptr;
	bool onlyLarge = true;
	for (int n = 0; n < 16; ++n) {
		int const count = Library::Gamma6::Expiry_Fires(&flames, land, random, fires);
		onlyLarge = onlyLarge && count <= 1 && (count == 0 || fires[0].Type == &large);
	}
	Check("gamma6: no SmallFire set, none of it (no crash)",
		Library::Gamma6::Expiry_Fires(&napalm, land, random, fires) == 0 && onlyLarge);
	Library::Clear();
	wet.Land = before;
	rules.SmallFire = savedSmall;
	rules.LargeFire = savedLarge;
	napalm.Scorch = false;
	flames.Flamer = false;
	both.Scorch = false;
	both.Flamer = false;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFires(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
