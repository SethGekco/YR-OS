// Library Delta 4 (Phobos 0.4): airburst and splits reimplemented.
// Splits= (Cluster= projectiles: the original target by
// RetargetAccuracy=, else a techno within Splits.TargetingDistance= of the
// centre, each once, the firer kept by RetargetSelf.Probability=, else a
// cell within Splits.TargetCellRange=; by house the AirburstWeapon's
// warhead decides), AirburstSpread= with Airburst.UseCluster= (evenly
// from the centre out, or Airburst.RandomClusters=), AroundTarget= and
// AirburstWeapon.ApplyFirepowerMult=; and the AirburstWeapon's laser and
// rad beam drawn from the burst to each bomblet's target (Airburst_Visuals,
// gamemd's airburst too). The projectiles are the class factory's,
// recorded as they are made. The hooks (BulletClass::Detonate, ahead of
// Gamma 6's, and the bomblet launches) are checked by the code review.

#include "w10a_world.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "platform/com.h"
#include "radbeam/radbeam.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

using namespace W10a;

namespace {

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

struct Recorder : FakeBullet
{
	bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity) override
	{
		From = where;
		(void)velocity;
		return true;
	}
	CoordStruct From{};
};

std::vector<Recorder *> made;

long Make(ClassID const &, void ** out)
{
	Recorder * const bullet = new Recorder; // kept: a bullet's end announces it
	made.push_back(bullet);
	*out = static_cast<BulletClass *>(bullet);
	return 0;
}

BulletTypeClass & Projectile(char const * id)
{
	BulletTypeClass & type = *new BulletTypeClass; // kept
	std::strcpy(type.ID, id);
	return type;
}

HouseClass & House(int index)
{
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = index;
	house.Allies = 0;
	return house;
}

CellStruct Cell_At(AbstractClass * target)
{
	CoordStruct at;
	target->GetCenterCoords(&at);
	return CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
}

int Distance2(CellStruct const & a, CellStruct const & b)
{
	return (a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y);
}

} // namespace

int main()
{
	static World world;
	UnitTypeClass & tankType = *new UnitTypeClass("D4ABTANK"); // kept
	BulletTypeClass & bomblet = Projectile("D4ABBOMBLET");
	WarheadTypeClass & careful = *new WarheadTypeClass("D4ABCAREFUL"); // kept
	careful.AffectsAllies = false;
	WeaponTypeClass & payload = *new WeaponTypeClass("D4ABPAYLOAD"); // kept
	payload.Projectile = &bomblet;
	payload.Warhead = &careful;
	payload.Damage = 10;
	payload.Speed = 40;
	BulletTypeClass & splitter = Projectile("D4ABSPLITTER");
	BulletTypeClass & even = Projectile("D4ABEVEN");
	BulletTypeClass & scatter = Projectile("D4ABSCATTER");
	BulletTypeClass & usual = Projectile("D4ABUSUAL");
	for (BulletTypeClass * type : {&splitter, &even, &scatter, &usual}) {
		type->AirburstWeapon = &payload;
	}
	splitter.Cluster = 3;
	even.Airburst = true;
	even.Cluster = 4;
	scatter.Airburst = true;
	scatter.Cluster = 4;
	usual.Airburst = true;
	CCINIClass rules;
	rules.WriteString("D4ABSPLITTER", "Splits", "yes");
	rules.WriteString("D4ABSPLITTER", "RetargetSelf.Probability", "0%");
	rules.WriteString("D4ABSPLITTER", "Splits.TargetCellRange", "1");
	rules.WriteString("D4ABEVEN", "AirburstSpread", "2.5");
	rules.WriteString("D4ABEVEN", "Airburst.UseCluster", "yes");
	rules.WriteString("D4ABSCATTER", "AirburstSpread", "2.5");
	rules.WriteString("D4ABSCATTER", "Airburst.UseCluster", "yes");
	rules.WriteString("D4ABSCATTER", "Airburst.RandomClusters", "yes");
	rules.WriteString("D4ABUSUAL", "AirburstWeapon.ApplyFirepowerMult", "yes");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (BulletTypeClass * type : {&splitter, &even, &scatter, &usual}) {
			Library::Read_Bullet_Type(type, &rules);
		}
	};

	HouseClass & home = House(0);
	HouseClass & enemy = House(1);
	auto const place = [](FakeUnit & unit, UnitTypeClass & type, HouseClass & house, int x, int y) {
		unit.Type = &type;
		unit.Owner = &house;
		unit.IsAlive = true;
		unit.IsOnMap = true;
		unit.InLimbo = false;
		unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	};
	FakeUnit firer;
	place(firer, tankType, home, 9, 9);
	FakeUnit mate;
	place(mate, tankType, home, 8, 9);
	FakeUnit near;
	place(near, tankType, enemy, 10, 9);
	FakeUnit farther;
	place(farther, tankType, enemy, 9, 12);
	FakeUnit away;
	place(away, tankType, enemy, 9, 15);
	firer.FirepowerMultiplier = 2.0;

	Platform_RegisterComClass(BulletClassId, Make);
	FakeBullet & bullet = *new FakeBullet; // kept
	bullet.Owner = &firer;
	bullet.Location = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0x400};
	bullet.TargetCoords = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0};
	auto const burst = [&](BulletTypeClass & type) {
		bullet.Type = &type;
		made.clear();
		return Library::Delta4::Burst(&bullet);
	};

	read(Library::Id::Delta3);
	Check("delta3: none", !burst(splitter) && made.empty());

	read(Library::Id::Delta4);
	// The pool: the two enemies within 5 cells; the ally is spared
	// (AffectsAllies=no), the firer kept at 0%, the far one out of reach;
	// the third projectile takes a cell within 1 of the target's.
	Check("splits: Cluster= projectiles", burst(splitter) && made.size() == 3);
	{
		std::set<AbstractClass *> aims;
		int cells = 0;
		bool near1 = true;
		for (Recorder * one : made) {
			aims.insert(one->Target);
			if (one->Target != &near && one->Target != &farther) {
				++cells;
				near1 = near1 && one->Target != nullptr && Distance2(Cell_At(one->Target), CellStruct{9, 9}) <= 2
					&& one->Target != &firer && one->Target != &mate && one->Target != &away;
			}
		}
		Check("splits: each enemy in reach once, then a cell near", aims.count(&near) == 1 && aims.count(&farther) == 1
			&& cells == 1 && near1);
		Check("splits: from the burst point", made[0]->From.Z == 0x400 && made[0]->Health == 10);
	}
	// Allies affected: the mate joins; the firer still never kept.
	careful.AffectsAllies = true;
	{
		bool mateSeen = false;
		bool firerSeen = false;
		for (int round = 0; round < 8; ++round) {
			burst(splitter);
			for (Recorder * one : made) {
				mateSeen = mateSeen || one->Target == &mate;
				firerSeen = firerSeen || one->Target == &firer;
			}
		}
		Check("splits: AffectsAllies=yes, the ally; RetargetSelf.Probability=0%, never the firer", mateSeen && !firerSeen);
	}
	careful.AffectsAllies = false;
	rules.WriteString("D4ABSPLITTER", "RetargetAccuracy", "1.0");
	read(Library::Id::Delta4);
	FakeUnit target;
	place(target, tankType, enemy, 11, 11);
	bullet.Target = &target;
	{
		burst(splitter);
		bool all = made.size() == 3;
		for (Recorder * one : made) {
			all = all && one->Target == &target;
		}
		Check("splits: RetargetAccuracy=1.0, the original target", all);
	}
	bullet.Target = nullptr;
	rules.WriteString("D4ABSPLITTER", "RetargetAccuracy", "0.0");
	// Phobos 0.5 (Delta 6): Splits.TargetCellRange= below 0 fires no
	// split at a cell once the two enemies are taken; before, as 0.
	rules.WriteString("D4ABSPLITTER", "Splits.TargetCellRange", "-1");
	target.IsOnMap = false;
	read(Library::Id::Delta5);
	{
		burst(splitter);
		int cells = 0;
		for (Recorder * one : made) {
			cells += one->Target != &near && one->Target != &farther ? 1 : 0;
		}
		Check("delta5: TargetCellRange=-1: the third at the middle cell", made.size() == 3 && cells == 1
			&& made[2]->Target != nullptr && Cell_At(made[2]->Target) == (CellStruct{9, 9}));
	}
	read(Library::Id::Delta6);
	burst(splitter);
	Check("delta6: TargetCellRange=-1: the two enemies only", made.size() == 2);
	target.IsOnMap = true;
	rules.WriteString("D4ABSPLITTER", "Splits.TargetCellRange", "1");
	read(Library::Id::Delta4);

	// Evenly spread: the 21 cells within 2.5, by distance; 4 of them at
	// 0, 5, 10 and 15 of the list (distances 0, 2, 4 and 5).
	Check("even: Cluster= cells", burst(even) && made.size() == 4);
	{
		int const expected[4] = {0, 2, 4, 5};
		bool ok = made.size() == 4;
		for (std::size_t i = 0; ok && i < made.size(); ++i) {
			ok = Distance2(Cell_At(made[i]->Target), CellStruct{9, 9}) == expected[i];
		}
		Check("even: from the centre out", ok);
	}
	Check("random: Cluster= cells", burst(scatter) && made.size() == 4);
	{
		std::set<AbstractClass *> cells;
		bool within = true;
		for (Recorder * one : made) {
			cells.insert(one->Target);
			within = within && Distance2(Cell_At(one->Target), CellStruct{9, 9}) <= 6;
		}
		Check("random: distinct cells within 2.5", cells.size() == 4 && within);
	}
	// The firer's firepower on gamemd's nine.
	Check("firepower: the nine, doubled", burst(usual) && made.size() == 9 && made[0]->Health == 20);

	// The visuals: a laser and a rad beam to each bomblet's target.
	payload.IsLaser = true;
	payload.IsRadBeam = true;
	int const lasers = LaserDrawClass::Array.Count;
	int const beams = RadBeam::Array.Count;
	burst(even);
	Check("visuals: a laser and a beam each", LaserDrawClass::Array.Count == lasers + 4
		&& RadBeam::Array.Count == beams + 4);
	if (LaserDrawClass::Array.Count > lasers && !made.empty()) {
		CoordStruct at;
		made[0]->Target->GetCenterCoords(&at);
		LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
		Check("visuals: from the burst to the target", laser->Source.Z == 0x400 && laser->Target.X == at.X
			&& laser->Target.Y == at.Y);
	} else {
		Check("visuals: a laser to check", false);
	}
	read(Library::Id::Delta3);
	int const before = LaserDrawClass::Array.Count;
	Library::Delta4::Airburst_Visuals(&bullet, made.empty() ? nullptr : made[0], &payload);
	Check("visuals: none before Delta 4", LaserDrawClass::Array.Count == before);
	payload.IsLaser = false;
	payload.IsRadBeam = false;

	Library::Clear();
	Check("cleared", !burst(splitter) && made.empty());
	Platform_ClearComClasses();
	for (FakeUnit * unit : {&firer, &mate, &near, &farther, &away, &target}) {
		RetireVehicle(*unit);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
