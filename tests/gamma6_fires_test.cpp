// Library Gamma 6 (Ares 0.8): an expiring [Animation] Scorch=yes
// animation leaves an [AudioVisual] SmallFire= on its object; Flamer=yes a
// SmallFire close by, half the time another farther off, half the time a
// LargeFire between; none on water, beach, ice or rock, none when the
// fire is not set. The hook (AnimClass::Update's end) is checked by the
// code review.

#include "w12n_common.h"
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <vector>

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

// Library Delta 4 (Phobos 0.4): the Scorch= and Flamer= fire keys, in
// Gamma 6's place in the series (Expired_Fires makes the animations).
void TestDelta4Fires(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	AnimTypeClass * const savedSmall = rules.SmallFire;
	AnimTypeClass * const savedLarge = rules.LargeFire;
	AnimTypeClass & small = *AnimTypeClass::FindOrAllocate("D4SMALLFIRE");
	AnimTypeClass & large = *AnimTypeClass::FindOrAllocate("D4LARGEFIRE");
	AnimTypeClass & other = *AnimTypeClass::FindOrAllocate("D4OTHERFIRE");
	AnimTypeClass & napalm = *AnimTypeClass::FindOrAllocate("D4NAPALM");
	AnimTypeClass & flames = *AnimTypeClass::FindOrAllocate("D4FLAMES");
	AnimTypeClass & plain = *AnimTypeClass::FindOrAllocate("D4PLAIN");
	for (AnimTypeClass * type : {&small, &large, &other, &napalm, &flames, &plain}) {
		type->End = 10;
		type->LoopEnd = 10;
	}
	napalm.Scorch = true;
	flames.Flamer = true;
	rules.SmallFire = &small;
	rules.LargeFire = &large;
	CoordStruct const land = Centre(5, 5);
	CellClass & wet = world.At(12, 12);
	LandType const before = wet.Land;
	wet.Land = LandType::Water;
	CoordStruct const water = Centre(12, 12);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	static FakeUnit unit;
	CCINIClass art;
	auto read = [&]() {
		Library::Clear();
		Library::Select(Library::Id::Gamma6);
		Library::Select(Library::Id::Delta4);
		for (AnimTypeClass * type : {&napalm, &flames}) {
			Library::Read_Anim_Type(type, &art);
		}
	};
	// An expiring animation of `type` at `at`; the fires it leaves.
	std::vector<AnimClass *> made;
	// (An animation takes its place only in a running game.)
	auto expire = [&](AnimTypeClass & type, CoordStruct const & at, ObjectClass * owner) {
		Game::IsActive = true;
		AnimClass * const parent = new AnimClass(&type, at, 0, 1, 0x600, 0, false);
		parent->OwnerObject = owner;
		int const first = AnimClass::Array.Count;
		bool const ours = Library::Delta4::Expired_Fires(parent);
		Game::IsActive = false;
		made.clear();
		for (int i = first; i < AnimClass::Array.Count; ++i) {
			made.push_back(AnimClass::Array.Items[i]);
		}
		parent->OwnerObject = nullptr;
		return ours;
	};
	auto clean = [&]() {
		for (AnimClass * const fire : made) {
			fire->OwnerObject = nullptr;
		}
		made.clear();
		for (int i = anims; i < AnimClass::Array.Count; ++i) {
			AnimClass * const anim = AnimClass::Array.Items[i];
			if (Alive(anim) && anim->IsOnMap) {
				DisplayClass::Instance.Remove(anim);
			}
		}
		DropAnims(anims, destroyed);
	};
	auto reach = [&](AnimClass const * fire) {
		double const dx = fire->Location.X - land.X;
		double const dy = fire->Location.Y - land.Y;
		return std::sqrt(dx * dx + dy * dy);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6 only: not Delta 4's", !expire(napalm, land, nullptr) && made.empty());
	clean();
	read();
	Check("delta4 Scorch=: one SmallFire on its object", expire(napalm, land, &unit) && made.size() == 1
		&& made[0]->Type == &small && made[0]->OwnerObject == &unit);
	clean();
	Check("delta4 Scorch=: not on water", expire(napalm, water, nullptr) && made.empty());
	clean();
	Check("delta4 neither: none, nor Gamma 6's", expire(plain, land, nullptr) && made.empty());
	clean();

	// Flamer=: two small (the second half the time), one large half the
	// time, none attached; unconstrained, at 64, 160 and 112 leptons.
	art.WriteString("D4FLAMES", "ConstrainFireAnimsToCellSpots", "no");
	read();
	bool shape = true;
	bool seen[4] = {};
	for (int n = 0; n < 48; ++n) {
		expire(flames, land, &unit);
		int smalls = 0;
		for (AnimClass * const fire : made) {
			shape = shape && fire->OwnerObject == nullptr;
			if (fire->Type == &small) {
				double const want = smalls == 0 ? 64.0 : 160.0;
				shape = shape && std::abs(reach(fire) - want) <= 2.0;
				++smalls;
			} else {
				shape = shape && fire->Type == &large && std::abs(reach(fire) - 112.0) <= 2.0;
			}
		}
		shape = shape && smalls >= 1 && made.size() <= 3;
		seen[made.size() <= 3 ? made.size() : 0] = true;
		clean();
	}
	Check("delta4 Flamer=: one to three fires at their distances", shape && seen[1] && seen[2] && seen[3]);

	// Custom: three small fires of either type at one cell, always; no
	// large; water allowed; attached.
	art.WriteString("D4NAPALM", "SmallFireCount", "3");
	art.WriteString("D4NAPALM", "SmallFireAnims", "D4SMALLFIRE, D4OTHERFIRE");
	art.WriteString("D4NAPALM", "SmallFireChances", "100%");
	art.WriteString("D4NAPALM", "SmallFireDistances", "1.0");
	art.WriteString("D4NAPALM", "ConstrainFireAnimsToCellSpots", "no");
	art.WriteString("D4NAPALM", "FireAnimDisallowedLandTypes", "rock");
	read();
	expire(napalm, land, &unit);
	bool custom = made.size() == 3;
	for (AnimClass * const fire : made) {
		custom = custom && (fire->Type == &small || fire->Type == &other) && std::abs(reach(fire) - 256.0) <= 2.0
			&& fire->OwnerObject == &unit;
	}
	Check("delta4 custom: three of the listed, one cell off, attached", custom);
	clean();
	expire(napalm, water, nullptr);
	Check("delta4 custom: water allowed now", made.size() <= 3 && !made.empty());
	clean();

	// A Flamer= animation in the air makes none.
	{
		Game::IsActive = true;
		AnimClass * const parent = new AnimClass(&flames, land, 0, 1, 0x600, 0, false);
		Game::IsActive = false;
		CoordStruct const ground = parent->Location;
		parent->Location.Z = land.Z + 2000;
		int const first = AnimClass::Array.Count;
		Check("delta4 Flamer= in the air: none", parent->IsOnMap && Library::Delta4::Expired_Fires(parent)
			&& AnimClass::Array.Count == first);
		parent->Location = ground;
	}
	clean();

	Library::Clear();
	wet.Land = before;
	rules.SmallFire = savedSmall;
	rules.LargeFire = savedLarge;
	napalm.Scorch = false;
	flames.Flamer = false;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFires(world);
	TestDelta4Fires(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
