// Library Gamma 1 (Ares 0.1), part h2: the weapons' beam, bolt and wave
// keys (Beam.*, Bolt.Color1-3, Wave.IsLaser/IsBigLaser, Wave.Color,
// Wave.IsHouseColor, Wave.ReverseAgainst*) and every wave's ambient
// damage.

#include "w12n_common.h"

#include "drawing/drawing.h"
#include "ebolt/ebolt.h"
#include "ini/cciniclass.h"
#include "library/alpha5.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "radbeam/radbeam.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "wave/waveclass.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
int unInits = 0;

struct TestWave : WaveClass
{
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	void UnInit() override { ++unInits; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

std::vector<int> hits; // the damage each hit carried

struct Victim : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass *, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		hits.push_back(*damage);
		return DamageState::Unchanged;
	}
};

// The owner: every weapon slot is the test's.
struct Shooter : Victim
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

bool Same(ColorStruct const & a, ColorStruct const & b)
{
	return a.R == b.R && a.G == b.G && a.B == b.B;
}

void TestBeams()
{
	WeaponTypeClass & red = Weapon("G1REDBEAM");
	WeaponTypeClass & house = Weapon("G1HOUSEBEAM");
	WeaponTypeClass & plain = Weapon("G1PLAINBEAM");
	CCINIClass ini;
	ini.WriteString("G1REDBEAM", "Beam.Color", "250,20,300");
	ini.WriteString("G1REDBEAM", "Beam.Duration", "7");
	ini.WriteString("G1REDBEAM", "Beam.Amplitude", "12.5");
	ini.WriteString("G1HOUSEBEAM", "Beam.Color", "1,2,3");
	ini.WriteString("G1HOUSEBEAM", "Beam.IsHouseColor", "yes");
	ini.WriteString("G1PLAINBEAM", "Beam.Color", "bad");

	ColorStruct const gamemd{9, 8, 7};
	auto const fresh = [&gamemd](RadBeam & beam) {
		beam.Color = gamemd;
		beam.Period = 15;
		beam.Amplitude = 40.0;
	};
	RadBeam beam(RadBeamType::RadBeam);
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Read_Weapon_Type(&red, &ini);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &red, nullptr);
	Check("beta3: gamemd's beam", Same(beam.Color, gamemd) && beam.Period == 15 && beam.Amplitude == 40.0);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Weapon_Type(&red, &ini);
	Library::Read_Weapon_Type(&house, &ini);
	Library::Read_Weapon_Type(&plain, &ini);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &red, nullptr);
	Check("beam: its colour (cut to 255), duration and amplitude",
		Same(beam.Color, ColorStruct{250, 20, 255}) && beam.Period == 7 && beam.Amplitude == 12.5);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &house, nullptr);
	Check("beam: the house colour over Beam.Color, black without a house",
		Same(beam.Color, ColorStruct{0, 0, 0}) && beam.Period == 15 && beam.Amplitude == 40.0);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &plain, nullptr);
	Check("beam: a colour that is not three numbers, gamemd's",
		Same(beam.Color, gamemd) && beam.Period == 15 && beam.Amplitude == 40.0);
	CCINIClass map;
	map.WriteString("G1REDBEAM", "Beam.Duration", "30");
	Library::Read_Weapon_Type(&red, &map);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &red, nullptr);
	Check("beam: a later read changes its keys only",
		Same(beam.Color, ColorStruct{250, 20, 255}) && beam.Period == 30 && beam.Amplitude == 12.5);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	fresh(beam);
	Library::Gamma1::Style_Beam(&beam, &red, nullptr);
	Check("beam: cleared, gamemd's", Same(beam.Color, gamemd) && beam.Period == 15);
	Library::Clear();
}

void TestBolts()
{
	WeaponTypeClass & zap = Weapon("G1ZAP");
	WeaponTypeClass & plain = Weapon("G1PLAINZAP");
	CCINIClass ini;
	ini.WriteString("G1ZAP", "Bolt.Color1", "10,0,0");
	ini.WriteString("G1ZAP", "Bolt.Color3", "0,0,30");
	ini.WriteString("G1ZAP", "EBoltColor2", "0,99,0"); // Alpha 5's key: not Gamma 1's
	ini.WriteString("G1ZAP", "EBoltColor", "yes");
	alignas(EBolt) unsigned char storage[2][sizeof(EBolt)];
	EBolt const * const bolt = reinterpret_cast<EBolt const *>(storage[0]);
	EBolt const * const other = reinterpret_cast<EBolt const *>(storage[1]);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Weapon_Type(&zap, &ini);
	bool given[3] = {};
	ColorStruct colors[3] = {};
	Check("bolt: the keys by line (Color1, Color3 the middle, Color2)",
		Library::Gamma1::Bolt_Keys(&zap, given, colors) && given[0] && given[1] && !given[2]
			&& Same(colors[0], ColorStruct{10, 0, 0}) && Same(colors[1], ColorStruct{0, 0, 30}));
	Check("bolt: none for a weapon without keys", !Library::Gamma1::Bolt_Keys(&plain, given, colors));
	Library::Alpha5::Color_Bolt(bolt, &zap);
	Library::Alpha5::Color_Bolt(other, &plain);
	unsigned color = 7;
	Check("bolt: drawn with the first side line's colour", Library::Alpha5::Bolt_Color(bolt, 0, &color)
		&& color == Drawing::RGB_To_Int(10, 0, 0));
	Check("bolt: the middle with Color3", Library::Alpha5::Bolt_Color(bolt, 1, &color)
		&& color == Drawing::RGB_To_Int(0, 0, 30));
	color = 7;
	Check("bolt: the second side line gamemd's (no Color2)", !Library::Alpha5::Bolt_Color(bolt, 2, &color)
		&& color == 7);
	Check("bolt: a weapon without keys, gamemd's", !Library::Alpha5::Bolt_Color(other, 0, &color));
	Library::Alpha5::Forget_Bolt(bolt);
	Check("bolt: forgotten with the bolt", !Library::Alpha5::Bolt_Color(bolt, 0, &color));
	Library::Clear();
}

void TestWaveKeys()
{
	WeaponTypeClass & laser = Weapon("G1LASER");
	WeaponTypeClass & big = Weapon("G1BIGLASER");
	WeaponTypeClass & sonic = Weapon("G1SONIC");
	WeaponTypeClass & magnet = Weapon("G1MAGNET");
	WeaponTypeClass & turned = Weapon("G1TURNED");
	magnet.IsMagBeam = true;
	turned.IsMagBeam = true;
	CCINIClass ini;
	ini.WriteString("G1LASER", "Wave.IsLaser", "yes");
	ini.WriteString("G1BIGLASER", "Wave.IsLaser", "yes");
	ini.WriteString("G1BIGLASER", "Wave.IsBigLaser", "yes");
	ini.WriteString("G1SONIC", "Wave.ReverseAgainstOthers", "yes");
	ini.WriteString("G1SONIC", "Wave.ReverseAgainstVehicles", "no");
	ini.WriteString("G1TURNED", "Wave.ReverseAgainstVehicles", "no");
	ini.WriteString("G1TURNED", "Wave.ReverseAgainstOthers", "yes");

	Victim vehicle;
	Library::Clear();
	Check("not chosen: no laser, gamemd's ends", Library::Gamma1::Laser_Wave(&laser) == 0
		&& !Library::Gamma1::Wave_Reversed(&magnet, nullptr));
	Library::Select(Library::Id::Gamma1);
	for (WeaponTypeClass * weapon : {&laser, &big, &sonic, &magnet, &turned}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	Check("laser: 1, big laser 2, none 0", Library::Gamma1::Laser_Wave(&laser) == 1
		&& Library::Gamma1::Laser_Wave(&big) == 2 && Library::Gamma1::Laser_Wave(&sonic) == 0);
	Check("ends: gamemd's without keys", !Library::Gamma1::Wave_Reversed(&laser, nullptr)
		&& !Library::Gamma1::Wave_Reversed(&laser, &vehicle));
	Check("ends: swapped against others only", Library::Gamma1::Wave_Reversed(&sonic, nullptr)
		&& !Library::Gamma1::Wave_Reversed(&sonic, &vehicle));
	Check("magnetic: gamemd's against a vehicle, swapped against the rest",
		!Library::Gamma1::Wave_Reversed(&magnet, &vehicle) && Library::Gamma1::Wave_Reversed(&magnet, nullptr));
	Check("magnetic: its keys turned, the other way round", Library::Gamma1::Wave_Reversed(&turned, &vehicle)
		&& !Library::Gamma1::Wave_Reversed(&turned, nullptr));
	Library::Clear();
}

void TestTints()
{
	world->Reset();
	static UnitTypeClass unitType;
	WeaponTypeClass & sonic = Weapon("G1TINTSONIC");
	WeaponTypeClass & laser = Weapon("G1TINTLASER");
	WeaponTypeClass & plain = Weapon("G1TINTPLAIN");
	CCINIClass ini;
	ini.WriteString("G1TINTSONIC", "Wave.Color", "0,64,64");
	ini.WriteString("G1TINTLASER", "Wave.Color", "64,0,96");
	Shooter owner;
	owner.Type = &unitType;
	TestWave wave;
	wave.Owner = &owner;

	Library::Clear();
	owner.Weapon.WeaponType = &sonic;
	Check("not chosen: no tint", !Library::Gamma1::Drawing_Wave(&wave) && Library::Gamma1::Wave_Tint() == nullptr);
	Library::Select(Library::Id::Gamma1);
	for (WeaponTypeClass * weapon : {&sonic, &laser, &plain}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	owner.Weapon.WeaponType = &plain;
	Check("no keys: no tint", !Library::Gamma1::Drawing_Wave(&wave) && Library::Gamma1::Wave_Tint() == nullptr);
	owner.Weapon.WeaponType = &sonic;
	Check("the weapon's tint", Library::Gamma1::Drawing_Wave(&wave) && Library::Gamma1::Wave_Tint() != nullptr
		&& Same(*Library::Gamma1::Wave_Tint(), ColorStruct{0, 64, 64}));
	// (0,64,64) is gamemd's sonic shading, every raise and channel.
	bool sonicSame = true;
	for (int raise : {0, 1, 17, 64, 128, 255}) {
		for (int value : {0, 1, 100, 200, 255}) {
			int r = value;
			int g = value;
			int b = value;
			Library::Gamma1::Tint_Ripple(raise, r, g, b);
			int const shaded = std::min(value + ((value * raise) >> 8), 255);
			sonicSame = sonicSame && r == value && g == shaded && b == shaded;
		}
	}
	Check("ripple: (0,64,64) gamemd's sonic shading", sonicSame);
	owner.Weapon.WeaponType = &laser;
	Library::Gamma1::Drawing_Wave(&wave);
	bool laserSame = true;
	for (int strength : {32, 100, 160}) {
		for (int value : {0, 100, 255}) {
			int r = value;
			int g = value;
			int b = value;
			Library::Gamma1::Tint_Laser(strength, r, g, b);
			laserSame = laserSame && r == std::min(((strength << 6) >> 8) + value, 255) && g == value
				&& b == std::min(((strength * 3 << 5) >> 8) + value, 255);
		}
	}
	Check("laser: (64,0,96) gamemd's laser shading", laserSame);
	owner.Weapon.WeaponType = &plain;
	Library::Gamma1::Drawing_Wave(&wave);
	Check("the next wave without keys: no tint", Library::Gamma1::Wave_Tint() == nullptr);
	wave.Owner = nullptr;
	Library::Clear();
}

void TestAmbientDamage()
{
	world->Reset();
	static UnitTypeClass unitType;
	static WarheadTypeClass warhead;
	WeaponTypeClass & weapon = Weapon("G1AMBIENT");
	weapon.AmbientDamage = 20;
	weapon.Warhead = &warhead;
	Shooter owner;
	owner.Type = &unitType;
	owner.Weapon.WeaponType = &weapon;
	Victim a;
	a.Type = &unitType;
	Place(a, Centre(4, 4));
	Place(owner, Centre(9, 9));
	world->At(4, 4).FirstObject = &a;
	a.NextObject = nullptr;

	TestWave wave;
	wave.Owner = &owner;
	wave.Type = WaveType::Laser;
	wave.Cells.AddItem(&world->At(4, 4));
	wave.LaserEC = 160;
	Library::Clear();
	hits.clear();
	wave.WaveClass::Update();
	Check("not chosen: a laser hurts nothing", hits.empty() && wave.LaserEC == 154);
	Library::Select(Library::Id::Gamma1);
	hits.clear();
	wave.WaveClass::Update();
	Check("laser: the cell's object hurt, then a frame", hits.size() == 1 && hits[0] == 20 && wave.LaserEC == 148);
	Check("magnetron, laser: ambient damage asked", Library::Gamma1::Wave_Damages(&wave));
	weapon.AmbientDamage = 0;
	hits.clear();
	wave.WaveClass::Update();
	Check("no AmbientDamage: nothing", hits.empty() && !Library::Gamma1::Wave_Damages(&wave));
	wave.Owner = nullptr;
	Check("no owner: none", !Library::Gamma1::Wave_Damages(&wave));
	world->At(4, 4).FirstObject = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestBeams();
	TestBolts();
	TestWaveKeys();
	TestTints();
	TestAmbientDamage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
