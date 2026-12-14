// Library Gamma 11 (Ares 2.0): Wave.Color= and Wave.Intensity= (added and
// multiplied, gamemd's look by wave type, hexadecimal and negative
// values), Bolt.ParticleSystem=none, the Splits retargeting pool and
// RetargetSelf=, AttachEffect.ROFMultiplier=, TiberiumExplosiveAnim=,
// EMPAIRecoverMission=, magnetron-held feet and EMP.Threshold=inair, the
// Carryall's released cargo and -AFFINITY. The hooks (WaveClass's
// drawers through Gamma 1, EBolt::Fire, Gamma 6's retargeting,
// TechnoClass::GetROF, Gamma 5's explosion, TechnoClass::Update's EMP
// countdown, the Carryall's pickup and drop, the start) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ebolt/ebolt.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/affinity.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "wave/waveclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

struct TestWave : WaveClass
{
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	void UnInit() override {}
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// A unit the test puts in the air.
struct Flyer : FakeUnit
{
	bool IsInAir() const override { return true; }
};

// The owner: every weapon slot is the test's.
struct Shooter : FakeUnit
{
	WeaponStruct * GetWeapon(int) override { return &Weapon; }
	WeaponStruct Weapon{};
};

WeaponTypeClass & Weapon(char const * id)
{
	WeaponTypeClass & weapon = *new WeaponTypeClass; // kept, as the other tests' types
	std::strcpy(weapon.ID, id);
	return weapon;
}

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept
	std::strcpy(warhead.ID, id);
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	return warhead;
}

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

int Shaded(int amount, int red, int green, int blue, int channel)
{
	int rgb[3] = {red, green, blue};
	Library::Gamma11::Shade_Pixel(amount, rgb[0], rgb[1], rgb[2]);
	return rgb[channel];
}

void TestWaves()
{
	static UnitTypeClass unitType;
	WeaponTypeClass & plain = Weapon("G11WPLAIN");
	WeaponTypeClass & red = Weapon("G11WRED");
	WeaponTypeClass & bright = Weapon("G11WBRIGHT");
	WeaponTypeClass & house = Weapon("G11WHOUSE");
	WeaponTypeClass & broken = Weapon("G11WBROKEN");
	CCINIClass ini;
	ini.WriteString("G11WRED", "Wave.Color", "40h, -16, 0");
	ini.WriteString("G11WBRIGHT", "Wave.Intensity", "512,0,0");
	ini.WriteString("G11WHOUSE", "Wave.IsHouseColor", "yes");
	ini.WriteString("G11WBROKEN", "Wave.Color", "1,2");
	auto const read = [&]() {
		for (WeaponTypeClass * weapon : {&plain, &red, &bright, &house, &broken}) {
			Library::Read_Weapon_Type(weapon, &ini);
		}
	};
	HouseClass & owners = *new HouseClass; // kept
	owners.Color = ColorStruct{10, 20, 30};
	Shooter owner;
	owner.Type = &unitType;
	owner.Owner = &owners;
	TestWave wave;
	wave.Owner = &owner;
	wave.Type = WaveType::Sonic;

	Choose(Library::Id::Gamma10);
	read();
	owner.Weapon.WeaponType = &red;
	Check("gamma10: 40h is no colour", !Library::Gamma1::Drawing_Wave(&wave));

	Choose(Library::Id::Gamma11);
	read();
	owner.Weapon.WeaponType = &plain;
	Check("no keys: gamemd's shading", !Library::Gamma1::Drawing_Wave(&wave) && Library::Gamma1::Wave_Tint() == nullptr);
	owner.Weapon.WeaponType = &broken;
	Check("two numbers: none", !Library::Gamma1::Drawing_Wave(&wave));

	owner.Weapon.WeaponType = &red;
	Check("Wave.Color=: shaded", Library::Gamma1::Drawing_Wave(&wave) && Library::Gamma1::Wave_Tint() != nullptr);
	// 64 (40h) times 128 over 256 added; -16 the same way; the intensity
	// cleared once a colour is given.
	CheckIs("40h added by the amount", Shaded(128, 100, 100, 100, 0), 132);
	CheckIs("-16 darkens", Shaded(128, 100, 100, 100, 1), 92);
	CheckIs("no intensity left", Shaded(128, 100, 100, 100, 2), 100);
	CheckIs("cut at 0", Shaded(255, 100, 5, 100, 1), 0);
	CheckIs("through Gamma 1's laser", [] {
		int r = 250, g = 0, b = 0;
		Library::Gamma1::Tint_Laser(255, r, g, b);
		return r;
	}(), 255);

	owner.Weapon.WeaponType = &bright;
	Library::Gamma1::Drawing_Wave(&wave);
	// Sonic: no colour of its own; the three intensities given (512,0,0).
	CheckIs("sonic, Wave.Intensity=: red doubled by the amount", Shaded(128, 100, 100, 100, 0), 200);
	CheckIs("sonic: green's 0 given", Shaded(128, 100, 100, 100, 1), 100);
	wave.Type = WaveType::Laser;
	Library::Gamma1::Drawing_Wave(&wave);
	// 100 + 64 * 128 / 256 + 100 * 512 * 128 / 65536.
	CheckIs("laser: gamemd's red colour with it", Shaded(128, 100, 100, 100, 0), 232);
	CheckIs("laser: gamemd's blue colour", Shaded(128, 100, 100, 100, 2), 148);
	wave.Type = WaveType::Magnetron;
	Library::Gamma1::Drawing_Wave(&wave);
	CheckIs("magnetron: no colour of its own", Shaded(64, 100, 100, 100, 2), 100);
	wave.Type = WaveType::Sonic;

	owner.Weapon.WeaponType = &house;
	Check("Wave.IsHouseColor=", Library::Gamma1::Drawing_Wave(&wave));
	CheckIs("the house's colour added", Shaded(256, 0, 0, 0, 2), 30);
	CheckIs("no intensity", Shaded(256, 0, 100, 0, 1), 120);

	wave.Owner = nullptr;
	Library::Clear();
}

void TestBolts()
{
	WeaponTypeClass & dark = Weapon("G11BDARK");
	WeaponTypeClass & usual = Weapon("G11BUSUAL");
	CCINIClass ini;
	ini.WriteString("G11BDARK", "Bolt.ParticleSystem", "none");
	EBolt first;
	EBolt second;
	CoordStruct const at{0, 0, 0};

	Choose(Library::Id::Gamma10);
	Library::Read_Weapon_Type(&dark, &ini);
	Library::Gamma11::Bolt_Weapon(&first, &dark);
	Check("gamma10: gamemd's sparks", !Library::Gamma11::Bolt_Sparks(&first, at));

	Choose(Library::Id::Gamma11);
	Library::Read_Weapon_Type(&dark, &ini);
	Library::Read_Weapon_Type(&usual, &ini);
	Library::Gamma11::Bolt_Weapon(&first, &usual);
	Check("no key: gamemd's sparks", !Library::Gamma11::Bolt_Sparks(&first, at));
	Library::Gamma11::Bolt_Weapon(&first, &dark);
	Check("another bolt: gamemd's", !Library::Gamma11::Bolt_Sparks(&second, at));
	Library::Gamma11::Bolt_Weapon(&first, &dark);
	Check("none: no sparks", Library::Gamma11::Bolt_Sparks(&first, at));
	Check("once", !Library::Gamma11::Bolt_Sparks(&first, at));
	Library::Clear();
}

void TestSplits()
{
	static UnitTypeClass tankType;
	BulletTypeClass & ground = *new BulletTypeClass; // kept
	BulletTypeClass & flak = *new BulletTypeClass;   // kept
	flak.AA = true;
	WarheadTypeClass & friendly = Warhead("G11SFRIENDLY");
	friendly.AffectsAllies = true; // the rules' default
	WarheadTypeClass & careful = Warhead("G11SCAREFUL");
	careful.AffectsAllies = false;
	WarheadTypeClass & soft = Warhead("G11SSOFT");
	soft.Verses[tankType.Armor] = 0.0;
	WeaponTypeClass & bombs = Weapon("G11SBOMBS");
	bombs.Projectile = &ground;
	bombs.Warhead = &friendly;
	HouseClass & home = *new HouseClass; // kept
	home.ArrayIndex = 0;
	HouseClass & enemy = *new HouseClass; // kept
	enemy.ArrayIndex = 1;
	FakeUnit firer;
	firer.Type = &tankType;
	firer.Owner = &home;
	FakeUnit mate;
	mate.Type = &tankType;
	mate.Owner = &home;
	FakeUnit foe;
	foe.Type = &tankType;
	foe.Owner = &enemy;
	Flyer flyer;
	flyer.Type = &tankType;
	flyer.Owner = &enemy;
	FakeBullet & bullet = *new FakeBullet; // kept: a bullet's end announces it
	bullet.Type = &ground;
	bullet.Owner = &firer;
	using Library::Gamma11::Split_Candidate;

	Choose(Library::Id::Gamma11);
	Check("an enemy", Split_Candidate(&bullet, &bombs, &foe, true));
	Check("an ally with AffectsAllies=yes", Split_Candidate(&bullet, &bombs, &mate, true));
	Check("the firer with RetargetSelf=yes", Split_Candidate(&bullet, &bombs, &firer, true));
	Check("not with RetargetSelf=no", !Split_Candidate(&bullet, &bombs, &firer, false)
		&& Split_Candidate(&bullet, &bombs, &mate, false));
	Check("in the air: not without AA=", !Split_Candidate(&bullet, &bombs, &flyer, true));
	bombs.Projectile = &flak;
	Check("in the air: AA=yes", Split_Candidate(&bullet, &bombs, &flyer, true));
	bombs.Warhead = &careful;
	Check("AffectsAllies=no: enemies only", Split_Candidate(&bullet, &bombs, &foe, true)
		&& !Split_Candidate(&bullet, &bombs, &mate, true) && !Split_Candidate(&bullet, &bombs, &firer, true));
	bombs.Warhead = &soft;
	Check("Verses 0%: nothing", !Split_Candidate(&bullet, &bombs, &foe, true));
	Library::Clear();
}

void TestRof()
{
	static UnitTypeClass fast;
	std::strcpy(fast.ID, "G11RFAST");
	CCINIClass ini;
	ini.WriteString("G11RFAST", "AttachEffect.Duration", "-1");
	ini.WriteString("G11RFAST", "AttachEffect.ROFMultiplier", "0.5");
	FakeUnit unit;
	unit.Type = &fast;
	Place(unit, Centre(4, 4));

	Choose(Library::Id::Gamma10);
	Library::Read_Techno_Type(&fast, &ini);
	Library::Gamma4::Update_Effects(&unit);
	CheckIs("gamma10: no ROFMultiplier=", Library::Gamma4::Effect_Rof(&unit, 30), 30);
	Library::Gamma4::Forget_Effects(&unit);

	Choose(Library::Id::Gamma11);
	Library::Read_Techno_Type(&fast, &ini);
	Library::Gamma4::Update_Effects(&unit);
	CheckIs("ROFMultiplier=0.5: half the delay", Library::Gamma4::Effect_Rof(&unit, 30), 15);
	FakeUnit other;
	CheckIs("another unit: its own", Library::Gamma4::Effect_Rof(&other, 30), 30);
	Library::Gamma4::Forget_Effects(&unit);
	Library::Clear();
}

void TestTiberiumAnim(World & world)
{
	static UnitTypeClass truckType;
	FakeUnit truck;
	truck.Type = &truckType;
	Place(truck, Centre(7, 7));
	CCINIClass ini;
	ini.WriteString("CombatDamage", "TiberiumExplosiveAnim", "G11BOOM");
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	world.Rules.TiberiumExplosive = true;

	Choose(Library::Id::Gamma10);
	Library::Read_General(&ini);
	truck.Tiberium.AddAmount(5.0f, 0);
	Check("gamma10: none", !Library::Gamma11::Tiberium_Anim(&truck));

	Choose(Library::Id::Gamma11);
	Library::Read_General(&ini);
	Check("loaded: the animation", Library::Gamma11::Tiberium_Anim(&truck) && AnimClass::Array.Count == anims + 1);
	world.Rules.TiberiumExplosive = false;
	Check("TiberiumExplosive=no: none", !Library::Gamma11::Tiberium_Anim(&truck));
	world.Rules.TiberiumExplosive = true;
	FakeUnit empty;
	empty.Type = &truckType;
	Check("empty: none", !Library::Gamma11::Tiberium_Anim(&empty));
	world.Rules.TiberiumExplosive = false;
	DropAnims(anims, destroyed);
	Library::Clear();
}

void TestEmp()
{
	static UnitTypeClass tankType;
	static UnitTypeClass minerType;
	minerType.Harvester = true;
	HouseClass & ai = *new HouseClass; // kept
	HouseClass & human = *new HouseClass; // kept
	human.IsHumanPlayer = true;
	human.IsInPlayerControl = true;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &ai;
	tank.IsAlive = true;
	FakeUnit miner;
	miner.Type = &minerType;
	miner.Owner = &ai;
	miner.IsAlive = true;
	FakeUnit mine;
	mine.Type = &tankType;
	mine.Owner = &human;
	mine.IsAlive = true;
	CCINIClass ini;

	Choose(Library::Id::Gamma10);
	Library::Gamma11::Emp_Recovered(&tank);
	Check("gamma10: no mission", tank.QueuedMission == Mission::None);
	tank.IsAttackedByLocomotor = true;
	Check("gamma10: held is no matter", !Library::Gamma11::Magnet_Held(&tank));

	Choose(Library::Id::Gamma11);
	Check("held by a magnetron", Library::Gamma11::Magnet_Held(&tank));
	tank.IsAttackedByLocomotor = false;
	tank.IsLetGoByLocomotor = true;
	Check("let go", Library::Gamma11::Magnet_Held(&tank));
	tank.IsLetGoByLocomotor = false;
	Check("neither", !Library::Gamma11::Magnet_Held(&tank));

	Library::Gamma11::Emp_Recovered(&tank);
	Check("the computer's: Hunt", tank.QueuedMission == Mission::Hunt);
	Library::Gamma11::Emp_Recovered(&miner);
	Check("a harvester: Harvest", miner.QueuedMission == Mission::Harvest);
	Library::Gamma11::Emp_Recovered(&mine);
	Check("a human's: none", mine.QueuedMission == Mission::None);
	ini.WriteString("CombatDamage", "EMPAIRecoverMission", "Sleep");
	Library::Read_General(&ini);
	tank.QueuedMission = Mission::None;
	Library::Gamma11::Emp_Recovered(&tank);
	Check("EMPAIRecoverMission=Sleep", tank.QueuedMission == Mission::Sleep);
	ini.WriteString("CombatDamage", "EMPAIRecoverMission", "Nothing");
	Library::Read_General(&ini);
	tank.QueuedMission = Mission::None;
	Library::Gamma11::Emp_Recovered(&tank);
	Check("an unknown name: none", tank.QueuedMission == Mission::None);
	Library::Clear();
}

void TestCargo()
{
	static UnitTypeClass cargoType;
	FakeUnit cargo;
	cargo.Type = &cargoType;
	Choose(Library::Id::Gamma10);
	Library::Gamma11::Cargo_Picked(&cargo);
	Library::Gamma11::Cargo_Released(&cargo);
	Check("gamma10: gamemd's", cargo.QueuedMission == Mission::None);

	Choose(Library::Id::Gamma11);
	// A team gone while it was carried is not looked into.
	cargo.Team = reinterpret_cast<TeamClass *>(&cargoType);
	Library::Gamma11::Cargo_Picked(&cargo);
	cargo.Team = nullptr;
	Library::Gamma11::Cargo_Released(&cargo);
	Check("Guard", cargo.QueuedMission == Mission::Guard && cargo.Team == nullptr);
	Library::Clear();
}

unsigned asked = 0;
int calls = 0;

int Affinity(unsigned mask)
{
	asked = mask;
	++calls;
	return 1;
}

void TestAffinity()
{
	char const * none[] = {"gamemd.exe"};
	char const * two[] = {"gamemd.exe", "-AFFINITY:3"};
	char const * off[] = {"gamemd.exe", "-affinity:0", "-LOG"};
	CheckIs("not given: the first", static_cast<int>(Library::Gamma11::Affinity_Mask(1, none)), 1);
	CheckIs("-AFFINITY:3", static_cast<int>(Library::Gamma11::Affinity_Mask(2, two)), 3);
	CheckIs("0, any case", static_cast<int>(Library::Gamma11::Affinity_Mask(3, off)), 0);
	Platform::SetAffinityHandler = &Affinity;
	Choose(Library::Id::Gamma10);
	Library::Gamma11::Start_Up(2, two);
	Check("gamma10: left", calls == 0);
	Choose(Library::Id::Gamma11);
	Library::Gamma11::Start_Up(2, two);
	Check("set", calls == 1 && asked == 3);
	Library::Gamma11::Start_Up(3, off);
	Check("0: left", calls == 1);
	Library::Gamma11::Start_Up(1, none);
	Check("not given: the first processor", calls == 2 && asked == 1);
	Platform::SetAffinityHandler = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestWaves();
	TestBolts();
	TestSplits();
	TestRof();
	TestTiberiumAnim(world);
	TestEmp();
	TestCargo();
	TestAffinity();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
