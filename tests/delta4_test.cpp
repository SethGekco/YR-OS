// Library Delta 4 (Phobos 0.4 and 0.4.0.1): the series and its changes to
// Delta 1 to 3's keys. EffectsRequireVerses= (critical hits, RemoveDisguise=,
// the shield keys through a non-zero Verses=); CellSpread reaching a
// building through any foundation cell; LaunchSW='s cost asked for any
// launch; the jumpjet layer and turning keys retired (a jumpjet vehicle
// faces its target for a weapon that is not OmniFire=); trigger action
// 125's buildup whatever its third parameter; ExtraShadow= on debris.

#include "w12n_common.h"

#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "layer/logicclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta5.h"
#include "library/delta6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "ebolt/ebolt.h"
#include "overlaytype/overlaytypeclass.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxeltables.h"
#include "particle/particletypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "spawn/slavemanagerclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <string>
#include <cstring>
#include <memory>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Super_Launch)(SuperClass *, CellStruct const &, bool);
extern void (*Relight)();
} // namespace Delta3
} // namespace Library

using namespace W12n;


namespace Library::Delta4 {
extern void (*Anim_Maker)(AnimTypeClass *, CoordStruct const &, HouseClass *, TechnoClass *, bool);
extern bool (*Full_Detonator)(WarheadTypeClass *, int, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *);
extern void (*Area_Detonator)(WarheadTypeClass *, int, CoordStruct const &, TechnoClass *, HouseClass *, AbstractClass *);
extern void (*Range_Circle)(CoordStruct const &, ColorStruct const &, int);
extern void (*Variables_Saver)();
} // namespace Library::Delta4

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

struct Blow
{
	void const * Victim;
	int Damage;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		blows.push_back(Blow{this, *damage});
		return DamageState::Unaffected;
	}
};

template<class T>
void Place(T & techno, int x, int y)
{
	techno.IsAlive = true;
	techno.IsOnMap = true;
	techno.InLimbo = false;
	techno.Health = 100;
	techno.Location = CoordStruct{x, y, 0};
}

int Blows_On(void const * victim)
{
	int count = 0;
	for (Blow const & blow : blows) {
		count += blow.Victim == victim ? 1 : 0;
	}
	return count;
}

void TestSeries()
{
	Series(Library::Id::Delta4);
	CheckIs("Delta_Series", Library::Delta_Series(), 4);
	Check("Delta 3's changes go on", Library::Delta3::In_Series() && Library::Delta4::In_Series());
	Check("the name", std::strcmp(Library::Name(Library::Id::Delta4), "Delta4") == 0
		&& Library::Find("Delta4") == Library::Id::Delta4);
	Series(Library::Id::Delta3);
	Check("Delta3: not the series", !Library::Delta4::In_Series());
	// LIBRARY Delta5 (Phobos 0.4.0.2): Delta 4's changes go on.
	Series(Library::Id::Delta5);
	CheckIs("Delta5: Delta_Series", Library::Delta_Series(), 5);
	Check("Delta5: Delta 4's changes go on", Library::Delta4::In_Series() && Library::Delta5::In_Series());
	Check("Delta5: the name", std::strcmp(Library::Name(Library::Id::Delta5), "Delta5") == 0
		&& Library::Find("Delta5") == Library::Id::Delta5);
	Series(Library::Id::Delta4);
	Check("Delta4: not Delta 5", !Library::Delta5::In_Series());
	// LIBRARY Delta6 (Phobos 0.5): Delta 5's changes go on.
	Series(Library::Id::Delta6);
	CheckIs("Delta6: Delta_Series", Library::Delta_Series(), 6);
	Check("Delta6: Delta 4 and 5 go on", Library::Delta4::In_Series() && Library::Delta5::In_Series()
		&& Library::Delta6::In_Series());
	Check("Delta6: the name", Library::Find("Delta6") == Library::Id::Delta6);
	Series(Library::Id::Delta5);
	Check("Delta5: not Delta 6", !Library::Delta6::In_Series());
	// The renamed keys (Phobos 0.5): before Delta 6 the old name; from it
	// the new, the old one read when only it is given.
	CCINIClass renames;
	renames.WriteString("D6OLD", "Crit.Affects", "all");
	renames.WriteString("D6BOTH", "Crit.Affects", "all");
	renames.WriteString("D6BOTH", "Crit.AffectsTarget", "none");
	auto const key = [&](char const * section) {
		return std::string(Library::Delta6::Key(&renames, section, "Crit.AffectsTarget", "Crit.Affects"));
	};
	Check("Delta5: the old name", key("D6BOTH") == "Crit.Affects");
	Series(Library::Id::Delta6);
	Check("Delta6: only the old given: the old", key("D6OLD") == "Crit.Affects");
	Check("Delta6: both given: the new", key("D6BOTH") == "Crit.AffectsTarget");
	Check("Delta6: neither: the new", key("D6NONE") == "Crit.AffectsTarget");
	Check("Delta6: Given", Library::Delta6::Given(&renames, "D6BOTH", "Crit.AffectsTarget")
		&& !Library::Delta6::Given(&renames, "D6OLD", "Crit.AffectsTarget"));
	Library::Clear();
}

void TestVerses()
{
	LentRules lent;
	UnitTypeClass & tank = *new UnitTypeClass("D4VTANK"); // kept
	tank.Strength = 200;
	tank.Armor = 2;
	InfantryTypeClass & spyType = *new InfantryTypeClass("D4VSPY"); // kept
	spyType.CanDisguise = true;
	spyType.Strength = 100;
	spyType.Armor = 0;
	WarheadTypeClass & crit = *new WarheadTypeClass("D4VCRIT"); // kept
	crit.CellSpread = 2.0f;
	WarheadTypeClass & free = *new WarheadTypeClass("D4VFREE"); // kept
	free.CellSpread = 2.0f;
	for (WarheadTypeClass * warhead : {&crit, &free}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
		warhead->Verses[2] = 0.0; // the tank's armor
	}
	CCINIClass ini;
	for (char const * name : {"D4VCRIT", "D4VFREE"}) {
		ini.WriteString(name, "RemoveDisguise", "yes");
		ini.WriteString(name, "Crit.Chance", "100%");
		ini.WriteString(name, "Crit.ExtraDamage", "30");
	}
	ini.WriteString("D4VFREE", "EffectsRequireVerses", "no");

	HouseTypeClass & country = *new HouseTypeClass("D4VLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	Struck tankOne;
	tankOne.Type = &tank;
	Place(tankOne, 1000, 1000);
	tankOne.Owner = house.get();
	FakeInfantry spy;
	spy.Type = &spyType;
	Place(spy, 900, 1000);
	spy.Owner = house.get();

	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&crit, &ini);
	Library::Read_Warhead_Type(&free, &ini);
	blows.clear();
	spy.Disguised = true;
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta3: the crit whatever the Verses", Blows_On(&tankOne) == 1);
	Check("delta3: the disguise off", !spy.Disguised);

	Series(Library::Id::Delta4);
	Library::Read_Warhead_Type(&crit, &ini);
	Library::Read_Warhead_Type(&free, &ini);
	Check("delta4: a Verses of 0 stops the effects", !Library::Delta4::Effects_Reach(&crit, &tankOne));
	Check("delta4: a non-zero Verses lets them", Library::Delta4::Effects_Reach(&crit, &spy));
	Check("delta4: EffectsRequireVerses=no", Library::Delta4::Effects_Reach(&free, &tankOne));
	blows.clear();
	spy.Disguised = true;
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta4: no crit through a Verses of 0", Blows_On(&tankOne) == 0);
	Check("delta4: the disguise off through a non-zero one", !spy.Disguised);
	blows.clear();
	Library::Delta2::Detonated(&free, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta4: EffectsRequireVerses=no: the crit", Blows_On(&tankOne) == 1);
	crit.Verses[2] = -0.5;
	Check("delta4: a negative Verses is not 0", Library::Delta4::Effects_Reach(&crit, &tankOne));
	crit.Verses[2] = 0.0;
	Library::Clear();
	Check("none: always", Library::Delta4::Effects_Reach(&crit, &tankOne));
}

void TestSpread()
{
	BuildingTypeClass & type = *new BuildingTypeClass("D4SBLDG"); // kept
	static CellStruct foundation[] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationData = foundation;
	FakeBuilding building;
	building.Type = &type;
	Place(building, 10 * 256, 10 * 256);
	CoordStruct centre;
	building.GetCoords(&centre);
	// Beside the far cell (12, 11), more than a cell from the building's
	// centre.
	CoordStruct const beside{12 * 256 + 128 + 200, 11 * 256 + 128, centre.Z};
	Series(Library::Id::Delta3);
	Check("delta3: through the centre only", !Library::Delta4::Spread_Reaches(&building, beside, 256));
	Series(Library::Id::Delta4);
	Check("delta4: through a foundation cell", Library::Delta4::Spread_Reaches(&building, beside, 256));
	Check("delta4: not beyond reach", !Library::Delta4::Spread_Reaches(&building, beside, 150));
	FakeUnit tank;
	Place(tank, 12 * 256 + 128, 11 * 256 + 128);
	UnitTypeClass & tankType = *new UnitTypeClass("D4X1"); // kept
	tank.Type = &tankType;
	Check("delta4: anything else through its centre", Library::Delta4::Spread_Reaches(&tank, beside, 256)
		&& !Library::Delta4::Spread_Reaches(&tank, beside, 150));
	building.Type = nullptr;
	Library::Clear();
}

// Phobos' warhead effects on a damage area no projectile brought, and a
// warhead without CellSpread only on a target near the detonation (0.4).
void TestAreaEffects()
{
	LentRules lent;
	InfantryTypeClass & spyType = *new InfantryTypeClass("D4ASPY"); // kept
	spyType.CanDisguise = true;
	WarheadTypeClass & strip = *new WarheadTypeClass("D4ASTRIP"); // kept
	strip.CellSpread = 2.0f;
	WarheadTypeClass & point = *new WarheadTypeClass("D4APOINT"); // kept
	for (WarheadTypeClass * warhead : {&strip, &point}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
	}
	CCINIClass ini;
	ini.WriteString("D4ASTRIP", "RemoveDisguise", "yes");
	ini.WriteString("D4APOINT", "RemoveDisguise", "yes");
	HouseTypeClass & country = *new HouseTypeClass("D4ALAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	FakeInfantry spy;
	spy.Type = &spyType;
	Place(spy, 1000, 1000);
	spy.Owner = house.get();
	CoordStruct const there{1000, 1000, 0};
	Unsorted::CurrentFrame = 40;

	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&strip, &ini);
	spy.Disguised = true;
	Library::Delta4::Area_Effects(&strip, there, nullptr, nullptr);
	Check("delta3: a damage area brings none", spy.Disguised);

	Series(Library::Id::Delta4);
	Library::Read_Warhead_Type(&strip, &ini);
	Library::Read_Warhead_Type(&point, &ini);
	Library::Delta4::Area_Effects(&strip, there, nullptr, nullptr);
	Check("delta4: a damage area brings them", !spy.Disguised);
	spy.Disguised = true;
	{
		TypedFakeBullet shell;
		Library::Delta2::Detonated(&strip, there, nullptr, nullptr, &shell);
	}
	spy.Disguised = true;
	Library::Delta4::Area_Effects(&strip, there, nullptr, nullptr);
	Check("delta4: not twice for a projectile's own", spy.Disguised);
	Library::Delta4::Area_Effects(&strip, there, nullptr, nullptr);
	Check("delta4: the next damage area there does", !spy.Disguised);
	spy.Disguised = true;
	Library::Delta4::Hold_Area_Effects(true);
	Library::Delta4::Area_Effects(&strip, there, nullptr, nullptr);
	Library::Delta4::Hold_Area_Effects(false);
	Check("delta4: none while held", spy.Disguised);

	// No CellSpread: the target, only near the detonation.
	Library::Delta2::Detonated(&point, CoordStruct{1000 + 3 * 256, 1000, 0}, nullptr, &spy, nullptr);
	Check("delta4: no spread: not on a target three cells off", spy.Disguised);
	Library::Delta2::Detonated(&point, CoordStruct{1000 + 200, 1000, 0}, nullptr, &spy, nullptr);
	Check("delta4: no spread: on a target within the cell", !spy.Disguised);
	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&point, &ini);
	spy.Disguised = true;
	Library::Delta2::Detonated(&point, CoordStruct{1000 + 3 * 256, 1000, 0}, nullptr, &spy, nullptr);
	Check("delta3: no spread: the target wherever it went off", !spy.Disguised);

	// A mirage tank's disguise: Delta 4 keeps it off for
	// InfantryBlinkDisguiseTime= (UpdateDisguise would put it back).
	{
		UnitTypeClass & mirageType = *new UnitTypeClass("D4AMIRAGE"); // kept
		mirageType.CanDisguise = true;
		mirageType.DisguiseWhenStill = true;
		FakeUnit tank;
		tank.Type = &mirageType;
		Place(tank, 1000, 1000);
		tank.Owner = house.get();
		int const savedBlink = RulesClass::Instance->InfantryBlinkDisguiseTime;
		RulesClass::Instance->InfantryBlinkDisguiseTime = 45;
		tank.Disguised = true;
		Library::Delta2::Detonated(&point, CoordStruct{1000 + 200, 1000, 0}, nullptr, &tank, nullptr);
		Check("delta3: a vehicle's disguise off, the blink timer not started", !tank.Disguised
			&& tank.InfantryBlinkTimer.GetTimeLeft() == 0);
		Series(Library::Id::Delta4);
		Library::Read_Warhead_Type(&point, &ini);
		tank.Disguised = true;
		Library::Delta2::Detonated(&point, CoordStruct{1000 + 200, 1000, 0}, nullptr, &tank, nullptr);
		Check("delta4: a vehicle's disguise kept off for InfantryBlinkDisguiseTime", !tank.Disguised
			&& tank.InfantryBlinkTimer.GetTimeLeft() == 45);
		spy.InfantryBlinkTimer = CDTimerClass{};
		spy.Disguised = true;
		Library::Delta2::Detonated(&point, CoordStruct{1000 + 200, 1000, 0}, nullptr, &spy, nullptr);
		Check("delta4: a soldier's: no timer", !spy.Disguised && spy.InfantryBlinkTimer.GetTimeLeft() == 0);
		RulesClass::Instance->InfantryBlinkDisguiseTime = savedBlink;
		tank.Owner = nullptr;
		tank.InLimbo = true;
	}
	Library::Clear();
	spy.Owner = nullptr;
	Unsorted::CurrentFrame = 0;
}

// The layers besides the ground sorted each frame too (0.4).
void TestLayers()
{
	FakeUnit high;
	FakeUnit low;
	Place(high, 3000, 3000);
	Place(low, 1000, 1000);
	LayerClass & air = LayerArray[static_cast<int>(Layer::Air)];
	int const was = air.Count;
	air.AddItem(&high);
	air.AddItem(&low);
	Series(Library::Id::Delta3);
	Library::Delta4::Sort_Layers();
	Check("delta3: the air layer as it went in", air.Items[was] == &high && air.Items[was + 1] == &low);
	Series(Library::Id::Delta4);
	Library::Delta4::Sort_Layers();
	Check("delta4: the air layer sorted", air.Items[was] == &low && air.Items[was + 1] == &high);
	air.RemoveItem(was + 1);
	air.RemoveItem(was);
	Library::Clear();
}

// An AA-only building keeps its attack cursor over the air (0.4).
struct Aloft : FakeUnit
{
	bool Up = true;
	bool IsInAir() const override
	{
		return Up;
	}
};

void TestAirCursor()
{
	BulletTypeClass & flakShell = *new BulletTypeClass("D4CFLAK"); // kept
	flakShell.AA = true;
	flakShell.AG = false;
	WeaponTypeClass & flak = *new WeaponTypeClass("D4CFLAKW"); // kept
	flak.Projectile = &flakShell;
	BuildingTypeClass & nest = *new BuildingTypeClass("D4CNEST"); // kept
	nest.Weapon[0].WeaponType = &flak;
	FakeBuilding gun;
	gun.Type = &nest;
	Aloft plane;
	Series(Library::Id::Delta3);
	Check("delta3: never", !Library::Delta4::Fires_At_Air(&gun, &plane));
	Series(Library::Id::Delta4);
	Check("delta4: over the air", Library::Delta4::Fires_At_Air(&gun, &plane));
	plane.Up = false;
	Check("delta4: not over the ground", !Library::Delta4::Fires_At_Air(&gun, &plane));
	plane.Up = true;
	flakShell.AA = false;
	Check("delta4: not without AA", !Library::Delta4::Fires_At_Air(&gun, &plane));
	flakShell.AA = true;
	nest.EMPulseCannon = true;
	Check("delta4: not an EMPulseCannon", !Library::Delta4::Fires_At_Air(&gun, &plane));
	nest.EMPulseCannon = false;
	gun.Type = nullptr;
	Library::Clear();
}

// A passenger's place is not mirrored on the transport's burst (0.4).
void TestPassengerSide()
{
	UnitTypeClass & bus = *new UnitTypeClass("D4PBUS"); // kept
	bus.AlternativeFLH[0] = CoordStruct{100, 40, 30};
	bus.Weapon[0].FLH = CoordStruct{100, 40, 30};
	FakeUnit ride;
	ride.Type = &bus;
	Place(ride, 2560, 2560);
	ride.CurrentBurstIndex = 1;
	CoordStruct place;
	CoordStruct shot;
	Series(Library::Id::Delta3);
	ride.TechnoClass::GetFLH(&place, -1, CoordStruct{0, 0, 0});
	ride.TechnoClass::GetFLH(&shot, 0, CoordStruct{0, 0, 0});
	Check("delta3: the place mirrored as the shot", place.X == shot.X && place.Y == shot.Y);
	Series(Library::Id::Delta4);
	ride.TechnoClass::GetFLH(&place, -1, CoordStruct{0, 0, 0});
	ride.TechnoClass::GetFLH(&shot, 0, CoordStruct{0, 0, 0});
	ride.CurrentBurstIndex = 0;
	CoordStruct even;
	ride.TechnoClass::GetFLH(&even, 0, CoordStruct{0, 0, 0});
	Check("delta4: the place not mirrored, as an even shot", place.X == even.X && place.Y == even.Y);
	Check("delta4: the odd shot still mirrored", even.X != shot.X || even.Y != shot.Y);
	ride.Type = nullptr;
	Library::Clear();
}

void TestLightKept()
{
	Series(Library::Id::Delta3);
	Check("delta3: dropped", !Library::Delta4::Light_Kept());
	Series(Library::Id::Delta4);
	Check("delta4: kept", Library::Delta4::Light_Kept());
	Library::Clear();
}

// A techno being warped out drops the hover's health bar (0.4).
void TestWarpHover()
{
	LentRules lent;
	UnitTypeClass & tank = *new UnitTypeClass("D4WTANK"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	Place(unit, 2560, 2560);
	unit.BeingWarpedOut = true;
	unit.IsMouseHovering = true;
	Series(Library::Id::Delta3);
	unit.UnitClass::Update();
	Check("delta3: the hover kept through the warp", unit.IsMouseHovering);
	Series(Library::Id::Delta4);
	unit.UnitClass::Update();
	Check("delta4: the hover dropped", !unit.IsMouseHovering);
	unit.BeingWarpedOut = false;
	unit.Type = nullptr;
	Library::Clear();
}

// Under EMP the turret stands still and a jumpjet's wobble holds (0.4).
void TestEmpStill()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4ETANK"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.SecondaryFacing = FacingClass(4);
	unit.SecondaryFacing.SetCurrent(DirStruct{0x1000, 0});
	unit.SecondaryFacing.SetDesired(DirStruct{0x8000, 0});
	unit.EMPLockRemaining = 50;
	Series(Library::Id::Delta3);
	Check("delta3: the turret turns on", !Library::Delta4::Emp_Turret(&unit) && unit.SecondaryFacing.IsRotating());
	Check("delta3: the wobble steps", Library::Delta4::Emp_Wobble(&unit, 0.5) == 0.5);
	Series(Library::Id::Delta4);
	unsigned short const before = unit.SecondaryFacing.Current().Raw;
	Check("delta4: under EMP the turret stops where it is", Library::Delta4::Emp_Turret(&unit)
		&& !unit.SecondaryFacing.IsRotating() && unit.SecondaryFacing.Current().Raw == before);
	Check("delta4: the wobble holds", Library::Delta4::Emp_Wobble(&unit, 0.5) == 0.0);
	unit.EMPLockRemaining = 0;
	Check("delta4: no EMP, rotation as gamemd's", !Library::Delta4::Emp_Turret(&unit));
	Check("delta4: no EMP, the wobble steps", Library::Delta4::Emp_Wobble(&unit, 0.5) == 0.5);
	unit.Type = nullptr;
	Library::Clear();
}

int relights = 0;

void Count_Relight()
{
	++relights;
}

// RA2MD.INI [Phobos] RealTimeTimers=, RealTimeTimers.Adaptive=: the
// countdowns' seconds.
void TestRealTimeTimers()
{
	int const savedSpeed = GameOptionsClass::Instance.GameSpeed;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	GameOptionsClass::Instance.GameSpeed = 2;
	FPSCounter::CurrentFrameRate = 20;
	Library::Clear();
	CheckIs("gamemd: 15 frames a second", Library::Delta4::Timer_Seconds(900), 60);
	Series(Library::Id::Delta4);
	Library::Delta4::Read_Speed_Options();
	CheckIs("delta4 without RealTimeTimers: 15 a second", Library::Delta4::Timer_Seconds(900), 60);
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "RealTimeTimers", true);
	Library::Delta4::Read_Speed_Options();
	CheckIs("delta4 RealTimeTimers, speed 2: 30 a second", Library::Delta4::Timer_Seconds(900), 30);
	GameOptionsClass::Instance.GameSpeed = 1;
	CheckIs("delta4 RealTimeTimers, speed 1: 60 a second", Library::Delta4::Timer_Seconds(900), 15);
	CCINIClass rules;
	rules.WriteBool("General", "CustomGS", true);
	rules.WriteInteger("General", "CustomGS5.ChangeInterval", 2, false);
	Library::Delta4::Read_Speed_Rules(&rules);
	CheckIs("delta4 RealTimeTimers, a custom speed: the frames counted", Library::Delta4::Timer_Seconds(900), 45);
	Library::Delta4::Reset_Speed();
	Library::Delta4::Read_Speed_Options();
	GameOptionsClass::Instance.GameSpeed = 4;
	CheckIs("delta4 RealTimeTimers, speed 4: 15 a second", Library::Delta4::Timer_Seconds(900), 60);
	GameOptionsClass::Instance.GameSpeed = 0;
	CheckIs("delta4 RealTimeTimers, unlimited: the frames counted", Library::Delta4::Timer_Seconds(900), 45);
	GameOptionsClass::Instance.GameSpeed = 2;
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "RealTimeTimers.Adaptive", true);
	Library::Delta4::Read_Speed_Options();
	CheckIs("delta4 RealTimeTimers.Adaptive: the frames counted", Library::Delta4::Timer_Seconds(900), 45);
	FPSCounter::CurrentFrameRate = 0;
	CheckIs("delta4 adaptive, none counted yet: the speed's", Library::Delta4::Timer_Seconds(900), 30);
	CCINIClass::INI_RA2MD.Clear("Phobos", "RealTimeTimers");
	CCINIClass::INI_RA2MD.Clear("Phobos", "RealTimeTimers.Adaptive");
	Library::Delta4::Read_Speed_Options();
	Library::Clear();
	GameOptionsClass::Instance.GameSpeed = savedSpeed;
	FPSCounter::CurrentFrameRate = savedRate;
	SessionClass::Instance.GameMode = savedMode;
}

// RA2MD.INI [Phobos] CampaignDefaultGameSpeed=; rules [General] CustomGS=,
// CustomGSN.ChangeInterval=, .ChangeDelay=, .DefaultDelay=.
void TestGameSpeeds()
{
	int const savedMode = SessionClass::Instance.GameMode;
	int const savedFrame = Unsorted::CurrentFrame;
	SessionClass::Instance.GameMode = 0;
	CCINIClass rules;
	rules.WriteBool("General", "CustomGS", true);
	rules.WriteInteger("General", "CustomGS4.ChangeInterval", 3, false);
	rules.WriteInteger("General", "CustomGS4.ChangeDelay", 6, false);
	rules.WriteInteger("General", "CustomGS4.DefaultDelay", 3, false);
	rules.WriteInteger("General", "CustomGS1.ChangeInterval", 2, false);
	rules.WriteInteger("General", "CustomGS1.ChangeDelay", 9, false);
	CCINIClass::INI_RA2MD.WriteInteger("Phobos", "CampaignDefaultGameSpeed", 5, false);
	Library::Clear();
	Library::Delta4::Read_Speed_Rules(&rules);
	CheckIs("gamemd: the campaign at 2", Library::Delta4::Campaign_Speed(), 2);
	Unsorted::CurrentFrame = 9;
	CheckIs("gamemd: the speed's ticks", Library::Delta4::Frame_Ticks(2), 2);
	Series(Library::Id::Delta4);
	CheckIs("delta4 without the keys: the campaign at 2", Library::Delta4::Campaign_Speed(), 2);
	CheckIs("delta4 without CustomGS: the speed's ticks", Library::Delta4::Frame_Ticks(2), 2);
	Library::Delta4::Read_Speed_Rules(&rules);
	CheckIs("delta4 CampaignDefaultGameSpeed=5: GameSpeed 1", Library::Delta4::Campaign_Speed(), 1);
	CheckIs("delta4 CustomGS4, frame 9 of every 3: ChangeDelay GS6", Library::Delta4::Frame_Ticks(2), 0);
	Unsorted::CurrentFrame = 10;
	CheckIs("delta4 CustomGS4, frame 10: DefaultDelay GS3", Library::Delta4::Frame_Ticks(2), 3);
	CheckIs("delta4 a speed without ChangeInterval: its own", Library::Delta4::Frame_Ticks(3), 3);
	Unsorted::CurrentFrame = 12;
	CheckIs("delta4 CustomGS1, ChangeDelay=9 clamped to GS6", Library::Delta4::Frame_Ticks(5), 0);
	Unsorted::CurrentFrame = 13;
	CheckIs("delta4 CustomGS1, DefaultDelay unset: GS1", Library::Delta4::Frame_Ticks(5), 5);
	SessionClass::Instance.GameMode = 5;
	Unsorted::CurrentFrame = 9;
	CheckIs("delta4 a skirmish too", Library::Delta4::Frame_Ticks(2), 0);
	SessionClass::Instance.GameMode = 3;
	CheckIs("delta4 not online", Library::Delta4::Frame_Ticks(2), 2);
	CCINIClass::INI_RA2MD.WriteInteger("Phobos", "CampaignDefaultGameSpeed", 8, false);
	Library::Delta4::Read_Speed_Options();
	CheckIs("delta4 CampaignDefaultGameSpeed=8 clamped to GS6", Library::Delta4::Campaign_Speed(), 0);
	CCINIClass::INI_RA2MD.Clear("Phobos", "CampaignDefaultGameSpeed");
	Library::Clear();
	SessionClass::Instance.GameMode = savedMode;
	Unsorted::CurrentFrame = savedFrame;
}

// The retint's light rebuild: at once with Delta 3, once a frame with
// Delta 4 (0.4's optimization).
void TestRetint()
{
	void (*const saved)() = Library::Delta3::Relight;
	Library::Delta3::Relight = &Count_Relight;
	relights = 0;
	Series(Library::Id::Delta3);
	Library::Delta3::Retint_Cells();
	Library::Delta3::Retint_Cells();
	CheckIs("delta3: a rebuild for each action", relights, 2);
	Library::Delta3::Pending_Retint();
	CheckIs("delta3: none pending", relights, 2);
	Series(Library::Id::Delta4);
	relights = 0;
	for (int i = 0; i < 3; ++i) {
		Library::Delta3::Retint_Cells();
	}
	CheckIs("delta4: none during the frame", relights, 0);
	Library::Delta3::Pending_Retint();
	CheckIs("delta4: one after its logic", relights, 1);
	Library::Delta3::Pending_Retint();
	CheckIs("delta4: none the next frame", relights, 1);
	Library::Delta3::Retint_Cells();
	Library::Delta3::Reset_Light();
	Library::Delta3::Pending_Retint();
	CheckIs("delta4: a reset forgets it", relights, 1);
	// [AudioVisual] UseRetintFix=no: no rebuild at all.
	{
		CCINIClass ini;
		ini.WriteString("AudioVisual", "UseRetintFix", "no");
		Library::Delta4::Read_Looks_Rules(&ini);
		Check("delta4: UseRetintFix=no read", !Library::Delta4::Retint_Fix());
		Library::Delta3::Retint_Cells();
		Library::Delta3::Pending_Retint();
		CheckIs("delta4: UseRetintFix=no, no rebuild", relights, 1);
		Library::Delta4::Reset_Looks();
		Check("delta4: UseRetintFix back to yes", Library::Delta4::Retint_Fix());
		Library::Delta3::Retint_Cells();
		Library::Delta3::Pending_Retint();
		CheckIs("delta4: UseRetintFix=yes, the rebuild", relights, 2);
	}
	Library::Clear();
	Library::Delta3::Pending_Retint();
	Library::Delta3::Relight = saved;
}

// A techno that looks as told (VisualCharacter).
struct Looking : FakeUnit
{
	int Look = 0;
	int VisualCharacter(short, HouseClass *) const override
	{
		return Look;
	}
};

// TransactMoney.Display= and the rest: none over a techno hidden from the
// player (0.4.0.1).
void TestHiddenText()
{
	WarheadTypeClass & pay = *new WarheadTypeClass("D4HPAY"); // kept
	CCINIClass ini;
	ini.WriteString("D4HPAY", "TransactMoney", "100");
	ini.WriteString("D4HPAY", "TransactMoney.Display", "yes");
	ini.WriteString("D4HPAY", "TransactMoney.Display.AtFirer", "yes");
	HouseTypeClass & country = *new HouseTypeClass("D4HLAND"); // kept
	auto ours = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	ours->Type = theirs->Type = &country;
	ours->ArrayIndex = 0;
	theirs->ArrayIndex = 1;
	UnitTypeClass & gunType = *new UnitTypeClass("D4HGUN"); // kept
	Looking gun;
	gun.Type = &gunType;
	gun.Owner = ours.get();
	Place(gun, 1000, 1000);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::Observer = nullptr;
	HouseClass::CurrentPlayer = theirs.get();
	CoordStruct const here{1000, 1000, 0};

	gun.Look = 5;
	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&pay, &ini);
	int before = Library::Gamma7::Cash_Texts();
	Library::Delta3::Warhead_Effects(&pay, here, &gun, ours.get(), nullptr);
	Check("delta3: shown over a hidden firer", Library::Gamma7::Cash_Texts() == before + 1);
	Check("delta3: Text_Hidden never", !Library::Delta4::Text_Hidden(&gun));

	Series(Library::Id::Delta4);
	Library::Read_Warhead_Type(&pay, &ini);
	before = Library::Gamma7::Cash_Texts();
	Library::Delta3::Warhead_Effects(&pay, here, &gun, ours.get(), nullptr);
	Check("delta4: none over a hidden firer", Library::Gamma7::Cash_Texts() == before);
	gun.Look = 3;
	Library::Delta3::Warhead_Effects(&pay, here, &gun, ours.get(), nullptr);
	Check("delta4: shown over a shadowy one", Library::Gamma7::Cash_Texts() == before + 1);
	Check("delta4: not a techno, never hidden", !Library::Delta4::Text_Hidden(nullptr));

	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	gun.Owner = nullptr;
}

std::vector<SuperClass *> launched;

void Record_Launch(SuperClass * super, CellStruct const &, bool)
{
	launched.push_back(super);
}

void TestLaunch()
{
	SuperWeaponTypeClass & costly = *new SuperWeaponTypeClass("D4LSW"); // kept
	WarheadTypeClass & free = *new WarheadTypeClass("D4LWH"); // kept
	CCINIClass ini;
	ini.WriteString("D4LWH", "LaunchSW", "D4LSW");
	ini.WriteString("D4LWH", "LaunchSW.RealLaunch", "no");
	ini.WriteString("D4LSW", "Money.Amount", "-500");

	HouseTypeClass & country = *new HouseTypeClass("D4LLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	SuperClass hadNot{};
	hadNot.Type = &costly;
	hadNot.Owner = house.get();
	hadNot.IsPresent = false;
	house->Supers.AddItem(&hadNot);
	UnitTypeClass & gunType = *new UnitTypeClass("D4X2"); // kept
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = house.get();
	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &free;
	shot.Owner = &gun;
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Record_Launch;
	auto choose = [&](Library::Id delta) {
		Library::Clear();
		Library::Select(Library::Id::Gamma1);
		Library::Select(delta);
		Library::Read_Super_Weapon_Type(&costly, &ini);
		Library::Read_Warhead_Type(&free, &ini);
	};

	choose(Library::Id::Delta3);
	house->Balance = 100;
	launched.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta3: not real: launched, nothing asked", launched.size() == 1 && house->Balance == 100);

	choose(Library::Id::Delta4);
	launched.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: not real: a cost the house cannot meet, not launched", launched.empty() && house->Balance == 100);
	house->Balance = 800;
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: not real: met, paid and launched (not owned)", launched.size() == 1 && launched[0] == &hadNot
		&& house->Balance == 300);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = house.get();
	int const plain = Library::Gamma7::Cash_Texts();
	house->Balance = 800;
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: no money text without DisplayMoney=", Library::Gamma7::Cash_Texts() == plain);
	ini.WriteString("D4LWH", "LaunchSW.DisplayMoney", "yes");
	ini.WriteString("D4LWH", "LaunchSW.DisplayMoney.Houses", "owner");
	choose(Library::Id::Delta4);
	house->Balance = 800;
	launched.clear();
	int const before = Library::Gamma7::Cash_Texts();
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	int shown = 0;
	unsigned color = 0;
	Check("delta4: DisplayMoney=: the cost shown to its owner", launched.size() == 1 && house->Balance == 300
		&& Library::Gamma7::Cash_Texts() == before + 1 && Library::Gamma7::Last_Shown_Text(&shown, &color)
		&& shown == -500);
	auto other = std::make_unique<HouseClass>();
	other->Type = &country;
	HouseClass::CurrentPlayer = other.get();
	house->Balance = 800;
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: .Houses=owner: not shown to another", Library::Gamma7::Cash_Texts() == before + 1);
	HouseClass::CurrentPlayer = savedPlayer;

	Library::Delta3::Super_Launch = realLaunch;
	house->Supers.Clear();
	gun.Owner = nullptr;
	shot.Owner = nullptr;
	Library::Clear();
}

void TestJumpjet()
{
	WeaponTypeClass & omni = *new WeaponTypeClass("D4JOMNI"); // kept
	omni.OmniFire = true;
	omni.Range = 2560;
	WeaponTypeClass & ahead = *new WeaponTypeClass("D4JAHEAD"); // kept
	ahead.Range = 2560;
	UnitTypeClass & omniType = *new UnitTypeClass("D4JOT"); // kept
	omniType.Weapon[0].WeaponType = &omni;
	UnitTypeClass & aheadType = *new UnitTypeClass("D4JAT"); // kept
	aheadType.Weapon[0].WeaponType = &ahead;
	UnitTypeClass & spinType = *new UnitTypeClass("D4JST"); // kept
	spinType.Weapon[0].WeaponType = &ahead;
	spinType.TurretSpins = true;
	FakeUnit target;
	UnitTypeClass & targetType = *new UnitTypeClass("D4X3"); // kept
	target.Type = &targetType;
	Place(target, 3000, 3000);
	FakeUnit omniJet;
	omniJet.Type = &omniType;
	FakeUnit aheadJet;
	aheadJet.Type = &aheadType;
	FakeUnit spinJet;
	spinJet.Type = &spinType;
	CCINIClass rules;
	rules.WriteString("JumpjetControls", "TurnToTarget", "yes");
	rules.WriteString("JumpjetControls", "AllowLayerDeviation", "no");
	for (FakeUnit * jet : {&omniJet, &aheadJet, &spinJet}) {
		Place(*jet, 1000, 1000);
		jet->Target = &target;
	}

	Series(Library::Id::Delta3);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Check("delta3: TurnToTarget=yes turns either", Library::Delta3::Jumpjet_Turns(&omniJet)
		&& Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta3: AllowLayerDeviation=no", !Library::Delta3::Layer_Deviates(&aheadJet));

	Series(Library::Id::Delta4);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Check("delta4: an OmniFire= weapon: no turn", !Library::Delta3::Jumpjet_Turns(&omniJet));
	Check("delta4: any other weapon: the turn", Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta4: never TurretSpins", !Library::Delta3::Jumpjet_Turns(&spinJet));
	aheadJet.Target = nullptr;
	Check("delta4: no target, no turn", !Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta4: the layer keys retired", Library::Delta3::Layer_Deviates(&aheadJet));
	for (FakeUnit * jet : {&omniJet, &aheadJet, &spinJet}) {
		jet->Target = nullptr;
	}
	Library::Clear();
}

void TestBuildup()
{
	BuildingTypeClass & type = *new BuildingTypeClass("D4BBLDG"); // kept
	static SHPStruct shape{};
	type.Buildup = &shape;
	FakeBuilding building;
	building.Type = &type;
	building.IsAlive = true;
	TActionClass & action = *new TActionClass; // kept
	action.Param3 = 0;
	Series(Library::Id::Delta3);
	building.QueuedMission = Mission::None;
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta3: no third parameter, no buildup", building.QueuedMission == Mission::None);
	Series(Library::Id::Delta4);
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta4: the buildup all the same", building.QueuedMission == Mission::Construction);
	type.Buildup = nullptr;
	building.QueuedMission = Mission::None;
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta4: none without a buildup", building.QueuedMission == Mission::None);
	building.Type = nullptr;
	Library::Clear();
}

void TestShadow()
{
	AnimTypeClass & debris = *new AnimTypeClass("D4DEBRIS"); // kept
	debris.Shadow = false;
	AnimTypeClass & dark = *new AnimTypeClass("D4DARK"); // kept
	dark.Shadow = true;
	CCINIClass art;
	art.WriteString("D4DARK", "ExtraShadow", "no");
	Series(Library::Id::Delta3);
	Library::Read_Anim_Type(&debris, &art);
	Library::Read_Anim_Type(&dark, &art);
	Check("delta3: Shadow= asked", !Library::Delta1::Debris_Shadow(&debris) && Library::Delta1::Debris_Shadow(&dark));
	Series(Library::Id::Delta4);
	Library::Read_Anim_Type(&debris, &art);
	Library::Read_Anim_Type(&dark, &art);
	Check("delta4: ExtraShadow= (yes) asked instead", Library::Delta1::Debris_Shadow(&debris)
		&& !Library::Delta1::Debris_Shadow(&dark));
	Library::Clear();
	Check("cleared: ExtraShadow= forgotten", Library::Delta4::Extra_Shadow(&dark));
}

// Wave 4b: the damage's own warhead keys.
void TestDamageKeys()
{
	LentRules lent;
	lent.Rules.MaxDamage = 10000;
	WarheadTypeClass & plain = *new WarheadTypeClass("D4DPLAIN"); // kept
	WarheadTypeClass & piercing = *new WarheadTypeClass("D4DPIERCE"); // kept
	WarheadTypeClass & curtainOnly = *new WarheadTypeClass("D4DCURT"); // kept
	WarheadTypeClass & healer = *new WarheadTypeClass("D4DHEAL"); // kept
	WarheadTypeClass & calm = *new WarheadTypeClass("D4DCALM"); // kept
	WarheadTypeClass & keep = *new WarheadTypeClass("D4DKEEP"); // kept
	for (WarheadTypeClass * warhead : {&plain, &piercing, &curtainOnly, &healer, &calm, &keep}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
	}
	healer.Verses[3] = 0.5;
	healer.CellSpread = 2.0f;
	healer.PercentAtMax = 0.5f;
	CCINIClass ini;
	ini.WriteString("D4DPIERCE", "PenetratesIronCurtain", "yes");
	ini.WriteString("D4DPIERCE", "RemoveParasite", "yes");
	ini.WriteString("D4DCURT", "PenetratesIronCurtain", "yes");
	ini.WriteString("D4DCURT", "PenetratesForceShield", "no");
	ini.WriteString("D4DHEAL", "ApplyModifiersOnNegativeDamage", "yes");
	ini.WriteString("D4DCALM", "Nonprovocative", "yes");
	ini.WriteString("D4DKEEP", "RemoveParasite", "no");
	ini.WriteString("D4DWALL", "CanC4.AllowZeroDamage", "yes");
	BuildingTypeClass & wallType = *new BuildingTypeClass("D4DWALL"); // kept
	wallType.CanC4 = false;
	BuildingTypeClass & fortType = *new BuildingTypeClass("D4DFORT"); // kept
	fortType.CanC4 = false;
	auto read = [&](Library::Id id) {
		Series(id);
		for (WarheadTypeClass * warhead : {&plain, &piercing, &curtainOnly, &healer, &calm, &keep}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		Library::Read_Techno_Type(&wallType, &ini);
		Library::Read_Techno_Type(&fortType, &ini);
	};
	FakeUnit tank;
	FakeBuilding wall;
	wall.Type = &wallType;
	FakeBuilding fort;
	fort.Type = &fortType;

	read(Library::Id::Delta3);
	Check("delta3: no key read", !Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& !Library::Delta4::Nonprovocative(&calm) && !Library::Delta4::Negative_Modified(&healer));
	CheckIs("delta3: a heal untouched", MapClass::GetTotalDamage(-100, &healer, 3, 0), -100);
	CheckIs("delta3: nothing past distance 8", MapClass::GetTotalDamage(-100, &healer, 3, 300), 0);
	Check("delta3: a heal is a point of damage", !Library::Delta4::C4_Spared(&fort, -10));

	read(Library::Id::Delta4);
	tank.ForceShielded = 0;
	Check("delta4: the curtain pierced", Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& Library::Delta4::Curtain_Penetrated(&tank, &curtainOnly) && !Library::Delta4::Curtain_Penetrated(&tank, &plain));
	tank.ForceShielded = 1;
	Check("delta4: the force shield as the curtain unless set", Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& !Library::Delta4::Curtain_Penetrated(&tank, &curtainOnly));
	tank.ForceShielded = 0;
	Check("delta4: RemoveParasite=yes on any hit", Library::Delta4::Removes_Parasite(&piercing, false));
	Check("delta4: RemoveParasite=no not even on a heal", !Library::Delta4::Removes_Parasite(&keep, true));
	Check("delta4: unset: gamemd's (a heal)", Library::Delta4::Removes_Parasite(&plain, true)
		&& !Library::Delta4::Removes_Parasite(&plain, false));
	CheckIs("delta4: a heal at the centre through Verses", MapClass::GetTotalDamage(-100, &healer, 3, 0), -50);
	CheckIs("delta4: at the edge, PercentAtMax too", MapClass::GetTotalDamage(-100, &healer, 3, 512), -25);
	CheckIs("delta4: past distance 8 still a heal", MapClass::GetTotalDamage(-100, &healer, 0, 256), -75);
	CheckIs("delta4: without the key, gamemd's", MapClass::GetTotalDamage(-100, &plain, 3, 300), 0);
	Check("delta4: Nonprovocative=", Library::Delta4::Nonprovocative(&calm) && !Library::Delta4::Nonprovocative(&plain));
	Check("delta4: a heal spared", Library::Delta4::C4_Spared(&fort, -10));
	Check("delta4: Verses down to 0: a point", !Library::Delta4::C4_Spared(&fort, 0));
	Check("delta4: CanC4.AllowZeroDamage=yes: none", Library::Delta4::C4_Spared(&wall, 0));
	wall.Type = nullptr;
	fort.Type = nullptr;
	Library::Clear();
	Check("cleared", !Library::Delta4::Nonprovocative(&calm));
}

// Wave 4b2: the detonation's keys.
struct Made
{
	AnimTypeClass * Type;
	CoordStruct At;
	bool Explosion;
};
std::vector<Made> made;
void Record_Anim(AnimTypeClass * type, CoordStruct const & at, HouseClass *, TechnoClass *, bool explosion)
{
	made.push_back(Made{type, at, explosion});
}

struct Blast
{
	WarheadTypeClass * Warhead;
	int Damage;
	bool Full;
};
std::vector<Blast> blasts;
bool Record_Full(WarheadTypeClass * warhead, int damage, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *)
{
	blasts.push_back(Blast{warhead, damage, true});
	return true;
}
void Record_Area(WarheadTypeClass * warhead, int damage, CoordStruct const &, TechnoClass *, HouseClass *, AbstractClass *)
{
	blasts.push_back(Blast{warhead, damage, false});
}

struct Hit
{
	void const * Victim;
	int Damage;
	WarheadTypeClass * Warhead;
};
std::vector<Hit> hits;
struct Grazed : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		hits.push_back(Hit{this, *damage, warhead});
		return DamageState::Unaffected;
	}
};

void TestDetonation()
{
	LentRules lent;
	lent.Rules.MaxDamage = 10000;
	AnimTypeClass & one = *new AnimTypeClass("D4WANIM1"); // kept
	AnimTypeClass & two = *new AnimTypeClass("D4WANIM2"); // kept
	AnimTypeClass & three = *new AnimTypeClass("D4WANIM3"); // kept
	WarheadTypeClass & anims = *new WarheadTypeClass("D4WALL"); // kept
	WarheadTypeClass & interval = *new WarheadTypeClass("D4WINTV"); // kept
	WarheadTypeClass & zero = *new WarheadTypeClass("D4WZERO"); // kept
	WarheadTypeClass & sea = *new WarheadTypeClass("D4WSEA"); // kept
	WarheadTypeClass & crit = *new WarheadTypeClass("D4WCRIT"); // kept
	WarheadTypeClass & debris = *new WarheadTypeClass("D4WDEBR"); // kept
	WarheadTypeClass & rock = *new WarheadTypeClass("D4WROCK"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D4WPLAIN"); // kept
	WarheadTypeClass & ambient = *new WarheadTypeClass("D4WAMB"); // kept
	WarheadTypeClass & extra1 = *new WarheadTypeClass("D4WX1"); // kept
	WarheadTypeClass & extra2 = *new WarheadTypeClass("D4WX2"); // kept
	WarheadTypeClass & extra3 = *new WarheadTypeClass("D4WX3"); // kept
	(void)extra2; // listed, so ExtraWarheads= finds it
	for (AnimTypeClass * type : {&one, &two, &three}) {
		anims.AnimList.AddItem(type);
	}
	interval.AnimList.AddItem(&one);
	zero.AnimList.AddItem(&one);
	plain.AnimList.AddItem(&one);
	sea.Conventional = true;
	debris.MaxDebris = 3;
	WeaponTypeClass & gun = *new WeaponTypeClass("D4WGUN"); // kept
	gun.Warhead = &plain;
	gun.Damage = 70;
	gun.AmbientDamage = 9;
	WeaponTypeClass & bare = *new WeaponTypeClass("D4WBARE"); // kept
	bare.Warhead = &plain;
	bare.AmbientDamage = 9;

	CCINIClass ini;
	ini.WriteString("D4WALL", "AnimList.CreateAll", "yes");
	ini.WriteString("D4WALL", "AnimList.ScatterMin", "1.0");
	ini.WriteString("D4WALL", "AnimList.ScatterMax", "2.0");
	ini.WriteString("D4WINTV", "AnimList.CreationInterval", "2");
	ini.WriteString("D4WZERO", "CreateAnimsOnZeroDamage", "yes");
	ini.WriteString("D4WSEA", "Conventional.IgnoreUnits", "yes");
	ini.WriteString("D4WCRIT", "Crit.AffectsHouses", "enemies");
	ini.WriteString("D4WCRIT", "Crit.AnimList.CreateAll", "yes");
	ini.WriteString("D4WCRIT", "Crit.Warhead.FullDetonation", "no");
	ini.WriteString("D4WCRIT", "Crit.ActiveChanceAnims", "D4WANIM2, D4WANIM3");
	ini.WriteString("D4WDEBR", "DebrisAnims", "D4WANIM2, D4WANIM3");
	ini.WriteString("D4WDEBR", "Debris.Conventional", "yes");
	ini.WriteString("D4WROCK", "Rocker.AmplitudeOverride", "200");
	ini.WriteString("D4WROCK", "Rocker.AmplitudeMultiplier", "0.5");
	ini.WriteString("D4WGUN", "AmbientDamage.Warhead", "D4WAMB");
	ini.WriteString("D4WGUN", "AmbientDamage.IgnoreTarget", "yes");
	ini.WriteString("D4WGUN", "ExtraWarheads", "D4WX1, D4WX2, D4WX3, D4WNOTLISTED");
	ini.WriteString("D4WGUN", "ExtraWarheads.DamageOverrides", "50");
	ini.WriteString("D4WGUN", "ExtraWarheads.DetonationChances", "100%, 0%, 1.0");
	ini.WriteString("D4WGUN", "ExtraWarheads.FullDetonation", "no, yes");
	ini.WriteString("ShieldTypes", "0", "D4WSHLD");
	ini.WriteString("D4WSHLD", "ImmuneToCrit", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (WarheadTypeClass * warhead : {&anims, &interval, &zero, &sea, &crit, &debris, &rock, &plain}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		Library::Read_Weapon_Type(&gun, &ini);
		Library::Read_Weapon_Type(&bare, &ini);
		Library::Delta4::Read_Shield_Crit(&ini);
	};
	auto const realAnim = Library::Delta4::Anim_Maker;
	auto const realFull = Library::Delta4::Full_Detonator;
	auto const realArea = Library::Delta4::Area_Detonator;
	Library::Delta4::Anim_Maker = &Record_Anim;
	Library::Delta4::Full_Detonator = &Record_Full;
	Library::Delta4::Area_Detonator = &Record_Area;
	CoordStruct const where{5000, 5000, 0};
	BulletClass & shell = *new BulletClass; // kept
	shell.Health = 40;

	read(Library::Id::Delta3);
	Check("delta3: no animation for no damage", MapClass::SelectDamageAnimation(0, &zero, LandType::Clear, where) == nullptr);
	Check("delta3: a ship stays a ship", !Library::Delta4::Ignores_Units(&sea));
	shell.WH = &anims;
	Check("delta3: gamemd's one animation", !Library::Delta4::Detonation_Anims(&shell, &two, where) && made.empty());
	CheckIs("delta3: debris to MaxDebris - 1", Library::Delta4::Debris_Most(&debris), 2);
	CheckIs("delta3: the rocker by damage", static_cast<int>(Library::Delta4::Rocker_Amount(&rock, 100)), 100);
	Check("delta3: the weapon's warhead", Library::Delta4::Ambient_Warhead(&gun) == &plain);
	Check("delta3: no railgun change", !Library::Delta4::Railgun_Damage(nullptr, &gun, nullptr, 0, nullptr));

	read(Library::Id::Delta4);
	Check("delta4: CreateAnimsOnZeroDamage=", MapClass::SelectDamageAnimation(0, &zero, LandType::Clear, where) == &one);
	Check("delta4: not without it", MapClass::SelectDamageAnimation(0, &plain, LandType::Clear, where) == nullptr);
	Check("delta4: Conventional.IgnoreUnits=", Library::Delta4::Ignores_Units(&sea) && !Library::Delta4::Ignores_Units(&plain));
	sea.Conventional = false;
	Check("delta4: only for a Conventional= warhead", !Library::Delta4::Ignores_Units(&sea));
	sea.Conventional = true;

	Check("delta4: AnimList.CreateAll= made here", Library::Delta4::Detonation_Anims(&shell, &two, where));
	CheckIs("delta4: every entry", static_cast<int>(made.size()), 3);
	bool scattered = made.size() == 3;
	for (Made const & anim : made) {
		double const dx = anim.At.X - where.X;
		double const dy = anim.At.Y - where.Y;
		double const apart = std::sqrt(dx * dx + dy * dy);
		scattered = scattered && apart >= 250.0 && apart <= 520.0 && anim.Explosion;
	}
	Check("delta4: each scattered one to two cells", scattered);
	Check("delta4: in the list's order", made.size() == 3 && made[0].Type == &one && made[2].Type == &three);
	made.clear();
	AnimTypeClass & bolt = *new AnimTypeClass("D4WBOLT"); // kept
	Check("delta4: a pick from neither list is gamemd's", !Library::Delta4::Detonation_Anims(&shell, &bolt, where)
		&& made.empty());
	shell.WH = &interval;
	int created = 0;
	for (int i = 0; i < 7; ++i) {
		Check("delta4: an interval detonation is handled", Library::Delta4::Detonation_Anims(&shell, &one, where));
		created += static_cast<int>(made.size());
		made.clear();
	}
	CheckIs("delta4: CreationInterval=2: one in three", created, 3);
	shell.WH = &zero;
	Check("delta4: keys without animation keys: gamemd's", !Library::Delta4::Detonation_Anims(&shell, &one, where));

	HouseTypeClass & country = *new HouseTypeClass("D4WLAND"); // kept
	auto ours = std::make_unique<HouseClass>();
	ours->Type = &country;
	ours->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	FakeUnit friendly;
	friendly.Owner = ours.get();
	FakeUnit enemy;
	enemy.Owner = theirs.get();
	Check("delta4: Crit.AffectsHouses=enemies", !Library::Delta4::Crit_House_Affected(&crit, ours.get(), &friendly)
		&& Library::Delta4::Crit_House_Affected(&crit, ours.get(), &enemy));
	Check("delta4: unset: all", Library::Delta4::Crit_House_Affected(&plain, ours.get(), &friendly));
	Check("delta4: Crit.AnimList.CreateAll= set", Library::Delta4::Crit_Creates_All(&crit, false)
		&& Library::Delta4::Crit_Creates_All(&crit, true));
	Check("delta4: as AnimList.CreateAll= in its place only", Library::Delta4::Crit_Creates_All(&anims, false)
		&& !Library::Delta4::Crit_Creates_All(&anims, true));
	Check("delta4: no shield, not immune", !Library::Delta4::Crit_Immune_Shield(&enemy));
	Check("delta4: FullDetonation=no: Delta 3's", !Library::Delta4::Crit_Full_Detonation(&crit, &extra1, 10, &enemy, nullptr)
		&& blasts.empty());
	Check("delta4: by default a full one", Library::Delta4::Crit_Full_Detonation(&plain, &extra1, 10, &enemy, nullptr)
		&& blasts.size() == 1 && blasts[0].Warhead == &extra1 && blasts[0].Damage == 10 && blasts[0].Full);
	blasts.clear();
	Library::Delta4::Active_Chance_Anim(&crit, where, nullptr);
	Check("delta4: Crit.ActiveChanceAnims=", made.size() == 1 && (made[0].Type == &two || made[0].Type == &three)
		&& !made[0].Explosion);
	made.clear();
	Library::Delta4::Active_Chance_Anim(&plain, where, nullptr);
	Check("delta4: none without", made.empty());

	CheckIs("delta4: debris to MaxDebris", Library::Delta4::Debris_Most(&debris), 3);
	AnimTypeClass * metal[] = {&one};
	CheckIs("delta4: DebrisAnims=", Library::Delta4::Debris_Total(&debris, 1), 2);
	CheckIs("delta4: without, MetallicDebris=", Library::Delta4::Debris_Total(&plain, 1), 1);
	Check("delta4: entry by entry", Library::Delta4::Debris_Pick(&debris, 1, metal) == &three
		&& Library::Delta4::Debris_Pick(&plain, 0, metal) == &one);
	Check("delta4: no Debris.Conventional=: debris", !Library::Delta4::Debris_Skipped(&plain, where));
	CheckIs("delta4: Rocker.AmplitudeOverride= times the multiplier",
		static_cast<int>(Library::Delta4::Rocker_Amount(&rock, 100)), 100);
	CheckIs("delta4: unkeyed: the damage", static_cast<int>(Library::Delta4::Rocker_Amount(&plain, 70)), 70);

	Check("delta4: AmbientDamage.Warhead=", Library::Delta4::Ambient_Warhead(&gun) == &ambient
		&& Library::Delta4::Ambient_Warhead(&bare) == &plain);
	Grazed aimed;
	Grazed passed;
	Check("delta4: AmbientDamage.IgnoreTarget=", Library::Delta4::Ambient_Spares(&gun, &aimed, &aimed)
		&& !Library::Delta4::Ambient_Spares(&gun, &passed, &aimed) && !Library::Delta4::Ambient_Spares(&bare, &aimed, &aimed));
	ObjectClass * line[] = {&aimed, &passed};
	Check("delta4: the railgun's damage here", Library::Delta4::Railgun_Damage(nullptr, &gun, line, 2, &aimed));
	Check("delta4: the target spared, the other hit with the warhead", hits.size() == 1 && hits[0].Victim == &passed
		&& hits[0].Damage == 9 && hits[0].Warhead == &ambient);
	hits.clear();

	shell.WeaponType = &gun;
	shell.Owner = nullptr;
	Library::Delta4::Extra_Warheads(&shell, where);
	Check("delta4: ExtraWarheads=: a chance of 0 skips, the unlisted dropped", blasts.size() == 2);
	Check("delta4: the first not full, the last value full", blasts.size() == 2 && blasts[0].Warhead == &extra1
		&& !blasts[0].Full && blasts[1].Warhead == &extra3 && blasts[1].Full);
	Check("delta4: the damage override's last value", blasts.size() == 2 && blasts[0].Damage == 50 && blasts[1].Damage == 50);
	blasts.clear();
	shell.WeaponType = &bare;
	Library::Delta4::Extra_Warheads(&shell, where);
	Check("delta4: none without", blasts.empty());
	shell.WeaponType = nullptr;
	shell.WH = nullptr;

	Library::Delta4::Anim_Maker = realAnim;
	Library::Delta4::Full_Detonator = realFull;
	Library::Delta4::Area_Detonator = realArea;
	Library::Clear();
}

// Wave 4c1: weapon selection and firing.
void TestWeapons()
{
	WeaponTypeClass & fixed = *new WeaponTypeClass("D4FFIXED"); // kept
	WeaponTypeClass & ranged = *new WeaponTypeClass("D4FRANGE"); // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("D4FPLAIN"); // kept
	WeaponTypeClass & keep = *new WeaponTypeClass("D4FKEEP"); // kept
	UnitTypeClass & carrierType = *new UnitTypeClass("D4FCARRY"); // kept
	carrierType.Weapon[0].WeaponType = &keep;
	carrierType.Weapon[1].WeaponType = &plain;
	UnitTypeClass & hunterType = *new UnitTypeClass("D4FHUNT"); // kept
	CCINIClass ini;
	ini.WriteString("D4FFIXED", "ROF.RandomDelay", "5");
	ini.WriteString("D4FRANGE", "ROF.RandomDelay", "4, 1");
	ini.WriteString("D4FKEEP", "KickOutPassengers", "no");
	ini.WriteString("CombatDamage", "ROF.RandomDelay", "7");
	ini.WriteString("D4FHUNT", "ForceWeapon.Cloaked", "1");
	ini.WriteString("D4FHUNT", "ForceWeapon.Disguised", "0");
	auto read = [&](Library::Id id) {
		Series(id);
		for (WeaponTypeClass * weapon : {&fixed, &ranged, &plain, &keep}) {
			Library::Read_Weapon_Type(weapon, &ini);
		}
		Library::Read_Techno_Type(&hunterType, &ini);
		Library::Delta4::Read_Combat(&ini);
	};
	FakeUnit carrier;
	carrier.Type = &carrierType;
	FakeUnit hunter;
	hunter.Type = &hunterType;
	FakeUnit quarry;
	quarry.Type = &carrierType;

	read(Library::Id::Delta3);
	bool stock = true;
	for (int i = 0; i < 20; ++i) {
		int const delay = Library::Delta4::ROF_Random_Delay(&fixed);
		stock = stock && delay >= 0 && delay <= 2;
	}
	Check("delta3: gamemd's 0 to 2", stock);
	Check("delta3: the passengers dropped", Library::Delta4::Kicks_Out(&carrier, 0));
	quarry.CloakState = 2;
	CheckIs("delta3: no forced weapon", Library::Delta4::Forced_Weapon(&hunter, &quarry), -1);

	read(Library::Id::Delta4);
	CheckIs("delta4: ROF.RandomDelay=5", Library::Delta4::ROF_Random_Delay(&fixed), 5);
	bool within = true;
	bool low = false;
	bool high = false;
	for (int i = 0; i < 60; ++i) {
		int const delay = Library::Delta4::ROF_Random_Delay(&ranged);
		within = within && delay >= 1 && delay <= 4;
		low = low || delay == 1;
		high = high || delay == 4;
	}
	Check("delta4: a range, in either order", within && low && high);
	CheckIs("delta4: [CombatDamage]'s for the rest", Library::Delta4::ROF_Random_Delay(&plain), 7);
	Check("delta4: KickOutPassengers=no: the shot", !Library::Delta4::Kicks_Out(&carrier, 0));
	Check("delta4: other weapons drop them", Library::Delta4::Kicks_Out(&carrier, 1));
	CheckIs("delta4: ForceWeapon.Cloaked=", Library::Delta4::Forced_Weapon(&hunter, &quarry), 1);
	quarry.CloakState = 0;
	CheckIs("delta4: uncloaked: none", Library::Delta4::Forced_Weapon(&hunter, &quarry), -1);
	CheckIs("delta4: no keys: none", Library::Delta4::Forced_Weapon(&carrier, &quarry), -1);
	carrier.Type = nullptr;
	hunter.Type = nullptr;
	quarry.Type = nullptr;
	Library::Clear();
	CheckIs("cleared: [CombatDamage]'s gone", Library::Delta4::ROF_Random_Delay(&plain) <= 2 ? 1 : 0, 1);

	// LIBRARY Delta5 (Phobos 0.4.0.2): without [CombatDamage]'s key,
	// Delta 4 adds nothing (0.4.0.1's default), Delta 5 0 to 2.
	CCINIClass bare;
	auto spread = [&](Library::Id id, int & least, int & most) {
		Series(id);
		Library::Read_Weapon_Type(&plain, &bare);
		Library::Delta4::Read_Combat(&bare);
		least = 99;
		most = -1;
		for (int i = 0; i < 60; ++i) {
			int const delay = Library::Delta4::ROF_Random_Delay(&plain);
			least = delay < least ? delay : least;
			most = delay > most ? delay : most;
		}
	};
	int least = 0;
	int most = 0;
	spread(Library::Id::Delta4, least, most);
	Check("delta4: no key: no delay", least == 0 && most == 0);
	spread(Library::Id::Delta5, least, most);
	Check("delta5: no key: 0 to 2", least == 0 && most == 2);
	Library::Clear();
}

// Wave 4c2: weapon choice, AAOnly=, scatter, Bolt.Arcs=.
struct Flier : FakeUnit
{
	bool IsInAir() const override { return Flying; }
	bool Flying = false;
};

void TestSelection()
{
	BulletTypeClass & ground = *new BulletTypeClass("D4SGROUND"); // kept
	BulletTypeClass & flak = *new BulletTypeClass("D4SFLAK"); // kept
	flak.AA = true;
	BulletTypeClass & skyOnly = *new BulletTypeClass("D4SSKY"); // kept
	skyOnly.AA = true;
	BulletTypeClass & burst = *new BulletTypeClass("D4SBURST"); // kept
	WarheadTypeClass & plainHead = *new WarheadTypeClass("D4SWH"); // kept
	WarheadTypeClass & wallHead = *new WarheadTypeClass("D4SWALL"); // kept
	wallHead.Wall = true;
	WarheadTypeClass & noHarm = *new WarheadTypeClass("D4SNOHARM"); // kept
	for (double & verse : noHarm.Verses) {
		verse = 0.0;
	}
	auto weapon = [](char const * id, BulletTypeClass & projectile, WarheadTypeClass & warhead) -> WeaponTypeClass & {
		WeaponTypeClass & made = *new WeaponTypeClass(id); // kept
		made.Projectile = &projectile;
		made.Warhead = &warhead;
		return made;
	};
	WeaponTypeClass & gun = weapon("D4SGUN", ground, plainHead);
	WeaponTypeClass & sam = weapon("D4SSAM", flak, plainHead);
	WeaponTypeClass & skyGun = weapon("D4SSKYGUN", skyOnly, plainHead);
	WeaponTypeClass & breaker = weapon("D4SBREAK", ground, wallHead);
	WeaponTypeClass & dud = weapon("D4SDUD", ground, noHarm);
	WeaponTypeClass & zapper = weapon("D4SZAP", ground, plainHead);
	UnitTypeClass & plainType = *new UnitTypeClass("D4SPLAIN"); // kept
	UnitTypeClass & stubbornType = *new UnitTypeClass("D4SSTUB"); // kept
	UnitTypeClass & lenientType = *new UnitTypeClass("D4SLEN"); // kept
	UnitTypeClass & gatType = *new UnitTypeClass("D4SGAT"); // kept
	gatType.IsGattling = true;
	gatType.Weapon[0].WeaponType = &sam;   // stage 0: Weapon1, Weapon2
	gatType.Weapon[1].WeaponType = &sam;
	gatType.Weapon[2].WeaponType = &dud;   // stage 1: Weapon3, Weapon4
	gatType.Weapon[3].WeaponType = &gun;
	gatType.Weapon[4].WeaponType = &gun;   // stage 2: Weapon5, Weapon6
	gatType.Weapon[5].WeaponType = &sam;
	CCINIClass ini;
	ini.WriteString("D4SSKY", "AAOnly", "yes");
	ini.WriteString("D4SBURST", "ClusterScatter.Min", "3.0");
	ini.WriteString("D4SBURST", "ClusterScatter.Max", "3.0");
	ini.WriteString("D4SFLAK", "BallisticScatter.Min", "1.0");
	ini.WriteString("D4SFLAK", "BallisticScatter.Max", "1.0");
	ini.WriteString("D4SZAP", "Bolt.Arcs", "40");
	ini.WriteString("D4SGUN", "Bolt.Arcs", "0");
	ini.WriteString("D4SSTUB", "NoSecondaryWeaponFallback", "yes");
	ini.WriteString("D4SLEN", "NoSecondaryWeaponFallback", "yes");
	ini.WriteString("D4SLEN", "NoSecondaryWeaponFallback.AllowAA", "yes");
	ini.WriteString("CombatDamage", "AllowWeaponSelectAgainstWalls", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (BulletTypeClass * type : {&ground, &flak, &skyOnly, &burst}) {
			Library::Read_Bullet_Type(type, &ini);
		}
		for (WeaponTypeClass * made : {&gun, &sam, &skyGun, &breaker, &dud, &zapper}) {
			Library::Read_Weapon_Type(made, &ini);
		}
		for (UnitTypeClass * type : {&plainType, &stubbornType, &lenientType, &gatType}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Delta4::Read_Combat(&ini);
	};
	Flier shooter;
	shooter.Type = &plainType;
	Flier stubborn;
	stubborn.Type = &stubbornType;
	Flier lenient;
	lenient.Type = &lenientType;
	Flier gat;
	gat.Type = &gatType;
	Flier tank;
	tank.Type = &plainType;
	Flier jet;
	jet.Type = &plainType;
	jet.Flying = true;
	OverlayTypeClass & wallType = *new OverlayTypeClass("D4SWALLO"); // kept
	wallType.Wall = true;
	OverlayTypeClass * overlays[1] = {&wallType};
	OverlayTypeClass ** const oldItems = OverlayTypeClass::Array.Items;
	int const oldCount = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.Items = overlays;
	OverlayTypeClass::Array.Count = 1;
	CellClass wall;
	wall.OverlayTypeIndex = 0;
	CellClass open;

	read(Library::Id::Delta3);
	CheckIs("delta3: no AAOnly= choice", Library::Delta4::Select_Weapon(&shooter, &tank, &skyGun, &gun), -1);
	CheckIs("delta3: AA secondary against the air", Library::Delta4::Air_Weapon(&shooter, &sam), 1);
	CheckIs("delta3: NoSecondaryWeaponFallback=", Library::Delta4::Air_Weapon(&stubborn, &gun), 0);
	CheckIs("delta3: AllowAA= not read", Library::Delta4::Air_Weapon(&lenient, &gun), 0);
	CheckIs("delta3: gamemd's gattling choice", Library::Delta4::Gattling_Weapon(&gat, &jet, 0), -1);
	Check("delta3: AAOnly= fires at the ground", Library::Delta4::Can_Fire_At(&skyGun, &tank));
	bool cluster = true;
	for (int i = 0; i < 20; ++i) {
		int const distance = Library::Delta4::Cluster_Distance(&burst);
		cluster = cluster && distance >= 256 && distance <= 512;
	}
	Check("delta3: gamemd's cluster distance", cluster);
	CheckIs("delta3: no wall choice", Library::Delta4::Select_Weapon(&shooter, &wall, &gun, &breaker), -1);

	read(Library::Id::Delta4);
	CheckIs("delta4: AAOnly= primary: the secondary on the ground", Library::Delta4::Select_Weapon(&shooter, &tank, &skyGun, &gun), 1);
	CheckIs("delta4: ... but not with NoSecondaryWeaponFallback=", Library::Delta4::Select_Weapon(&stubborn, &tank, &skyGun, &gun), 0);
	CheckIs("delta4: AAOnly= primary in the air: none", Library::Delta4::Select_Weapon(&shooter, &jet, &skyGun, &gun), -1);
	CheckIs("delta4: AAOnly= secondary: the primary", Library::Delta4::Select_Weapon(&shooter, &tank, &gun, &skyGun), 0);
	Check("delta4: AAOnly= not at the ground", !Library::Delta4::Can_Fire_At(&skyGun, &tank));
	Check("delta4: AAOnly= at the air", Library::Delta4::Can_Fire_At(&skyGun, &jet));
	Check("delta4: AAOnly= not at a cell", !Library::Delta4::Can_Fire_At(&skyGun, &open));
	CheckIs("delta4: an AA primary kept against the air", Library::Delta4::Air_Weapon(&shooter, &sam), 0);
	CheckIs("delta4: a ground primary: the AA secondary", Library::Delta4::Air_Weapon(&shooter, &gun), 1);
	CheckIs("delta4: NoSecondaryWeaponFallback=", Library::Delta4::Air_Weapon(&stubborn, &gun), 0);
	CheckIs("delta4: .AllowAA=yes gives way", Library::Delta4::Air_Weapon(&lenient, &gun), 1);
	CheckIs("delta4: gattling stage 0, both AA: the first", Library::Delta4::Gattling_Weapon(&gat, &jet, 0), 0);
	CheckIs("delta4: stage 2, AA second: the second", Library::Delta4::Gattling_Weapon(&gat, &jet, 2), 5);
	CheckIs("delta4: stage 1, the first harmless: the second", Library::Delta4::Gattling_Weapon(&gat, &tank, 1), 3);
	CheckIs("delta4: stage 2 on the ground: the first", Library::Delta4::Gattling_Weapon(&gat, &tank, 2), 4);
	CheckIs("delta4: a wall: the Wall=yes secondary", Library::Delta4::Select_Weapon(&shooter, &wall, &gun, &breaker), 1);
	CheckIs("delta4: open ground: none", Library::Delta4::Select_Weapon(&shooter, &open, &gun, &breaker), -1);
	CheckIs("delta4: a wall, NoSecondaryWeaponFallback=", Library::Delta4::Select_Weapon(&stubborn, &wall, &gun, &breaker), -1);
	CheckIs("delta4: both Wall=yes: none", Library::Delta4::Select_Weapon(&shooter, &wall, &breaker, &breaker), -1);
	CheckIs("delta4: ClusterScatter= 3 cells", Library::Delta4::Cluster_Distance(&burst), 768);
	cluster = true;
	for (int i = 0; i < 20; ++i) {
		int const distance = Library::Delta4::Cluster_Distance(&ground);
		cluster = cluster && distance >= 256 && distance <= 512;
	}
	Check("delta4: unset: 1 to 2 cells", cluster);
	CheckIs("delta4: BallisticScatter= 1 cell, twice", Library::Delta4::Flak_Spread(&flak, ScenarioClass::Instance->Random), 512);
	{
		EBolt zap;
		EBolt straight;
		EBolt plain;
		Library::Delta4::Mark_Bolt_Arcs(&zap, &zapper);
		Library::Delta4::Mark_Bolt_Arcs(&straight, &gun);
		Library::Delta4::Mark_Bolt_Arcs(&plain, &sam);
		CheckIs("delta4: Bolt.Arcs=40 held at 32", Library::Delta4::Bolt_Arcs(&zap), 32);
		CheckIs("delta4: Bolt.Arcs=0", Library::Delta4::Bolt_Arcs(&straight), 0);
		CheckIs("delta4: unset: 8", Library::Delta4::Bolt_Arcs(&plain), 8);
	}
	EBolt later;
	CheckIs("delta4: a gone bolt forgotten", Library::Delta4::Bolt_Arcs(&later), 8);

	OverlayTypeClass::Array.Items = oldItems;
	OverlayTypeClass::Array.Count = oldCount;
	for (Flier * unit : {&shooter, &stubborn, &lenient, &gat, &tank, &jet}) {
		unit->Type = nullptr;
	}
	Library::Clear();
	CheckIs("cleared: no choice", Library::Delta4::Select_Weapon(&shooter, &wall, &gun, &breaker), -1);
}

// Wave 4e: techno sounds and toggles.
void TestTechnos()
{
	BuildingTypeClass & quiet = *new BuildingTypeClass("D4TQUIET"); // kept
	BuildingTypeClass & loud = *new BuildingTypeClass("D4TLOUD"); // kept
	BuildingTypeClass & bomb = *new BuildingTypeClass("D4TBOMB"); // kept
	bomb.Explodes = true;
	BuildingTypeClass & keg = *new BuildingTypeClass("D4TKEG"); // kept
	keg.Explodes = true;
	InfantryTypeClass & slave = *new InfantryTypeClass("D4TSLAVE"); // kept
	UnitTypeClass & jet = *new UnitTypeClass("D4TJET"); // kept
	UnitTypeClass & carrier = *new UnitTypeClass("D4TCARRY"); // kept
	UnitTypeClass & launcher = *new UnitTypeClass("D4TLAUNCH"); // kept
	launcher.MissileSpawn = true;
	UnitTypeClass & plain = *new UnitTypeClass("D4TPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D4TQUIET", "Grinding.PlayDieSound", "no");
	ini.WriteString("D4TBOMB", "Explodes.DuringBuildup", "no");
	ini.WriteString("D4TSLAVE", "SlavesFreeSound", "none");
	ini.WriteString("D4TJET", "JumpjetRotateOnCrash", "no");
	ini.WriteString("D4TCARRY", "Spawner.DelayFrames", "5");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&quiet, &loud, &bomb, &keg, &slave, &jet,
				&carrier, &launcher, &plain}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	FakeBuilding quietGrinder;
	quietGrinder.Type = &quiet;
	FakeBuilding loudGrinder;
	loudGrinder.Type = &loud;
	FakeBuilding bomber;
	bomber.Type = &bomb;
	FakeBuilding kegger;
	kegger.Type = &keg;
	FakeInfantry freed;
	freed.Type = &slave;
	FakeUnit jetUnit;
	jetUnit.Type = &jet;
	FakeUnit plainUnit;
	plainUnit.Type = &plain;
	FakeUnit carrierUnit;
	carrierUnit.Type = &carrier;
	FakeUnit launcherUnit;
	launcherUnit.Type = &launcher;

	read(Library::Id::Delta3);
	Check("delta3: the grinder's sounds", !Library::Delta4::Grinder_Silent(&quietGrinder));
	jet.JumpJet = true;
	jetUnit.IsCrashing = true;
	plainUnit.IsCrashing = true;
	Check("delta3: a crashing jumpjet may fire", !Library::Delta4::Crash_Holds_Fire(&jetUnit));
	Check("delta3: a jumpjet's shadow under the bridge", !Library::Delta4::Jumpjet_Shadow_Bridge(&jetUnit));
	Check("delta3: the crash spins", Library::Delta4::Jumpjet_Spins(&jetUnit));
	CheckIs("delta3: gamemd's 20 frames", Library::Delta4::Spawn_Delay(&carrierUnit), 20);
	bomber.CurrentMission = Mission::Construction;
	Check("delta3: Explodes= while built up", Library::Delta4::Explodes(&bomber));

	read(Library::Id::Delta4);
	Check("delta4: Grinding.PlayDieSound=no", Library::Delta4::Grinder_Silent(&quietGrinder));
	Check("delta4: other grinders' sounds", !Library::Delta4::Grinder_Silent(&loudGrinder));
	CheckIs("delta4: SlavesFreeSound=none", Library::Delta4::Slaves_Free_Sound(&freed), -1);
	Check("delta4: JumpjetRotateOnCrash=no", !Library::Delta4::Jumpjet_Spins(&jetUnit));
	Check("delta4: others spin", Library::Delta4::Jumpjet_Spins(&plainUnit));
	Check("delta4: a crashing jumpjet holds fire", Library::Delta4::Crash_Holds_Fire(&jetUnit));
	Check("delta4: a jumpjet's shadow onto the bridge", Library::Delta4::Jumpjet_Shadow_Bridge(&jetUnit));
	Check("delta4: other shadows as gamemd's", !Library::Delta4::Jumpjet_Shadow_Bridge(&plainUnit));
	Check("delta4: other crashing units: gamemd's", !Library::Delta4::Crash_Holds_Fire(&plainUnit));
	jetUnit.IsCrashing = false;
	Check("delta4: not crashing: fires", !Library::Delta4::Crash_Holds_Fire(&jetUnit));
	plainUnit.IsCrashing = false;
	CheckIs("delta4: Spawner.DelayFrames=5", Library::Delta4::Spawn_Delay(&carrierUnit), 5);
	CheckIs("delta4: MissileSpawn=yes: 9", Library::Delta4::Spawn_Delay(&launcherUnit), 9);
	CheckIs("delta4: unset: 20", Library::Delta4::Spawn_Delay(&plainUnit), 20);
	Check("delta4: Explodes.DuringBuildup=no, built up: no", !Library::Delta4::Explodes(&bomber));
	bomber.CurrentMission = Mission::Selling;
	Check("delta4: ... sold: no", !Library::Delta4::Explodes(&bomber));
	bomber.CurrentMission = Mission::Guard;
	Check("delta4: ... standing: yes", Library::Delta4::Explodes(&bomber));
	kegger.CurrentMission = Mission::Construction;
	Check("delta4: unset: yes while built up", Library::Delta4::Explodes(&kegger));
	Check("delta4: Explodes=no: no", !Library::Delta4::Explodes(&loudGrinder));
	Check("delta4: no global voice without one", !Library::Delta4::Created_Voice_Global(&plainUnit));

	for (FakeBuilding * building : {&quietGrinder, &loudGrinder, &bomber, &kegger}) {
		building->Type = nullptr;
	}
	freed.Type = nullptr;
	for (FakeUnit * unit : {&jetUnit, &plainUnit, &carrierUnit, &launcherUnit}) {
		unit->Type = nullptr;
	}
	Library::Clear();
}

// Wave 4f: crates, crushing and Ivan bombs.
void TestToggles()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	UnitTypeClass & tank = *new UnitTypeClass("D4FTANK"); // kept
	tank.TiltsWhenCrushes = true;
	UnitTypeClass & flat = *new UnitTypeClass("D4FFLAT"); // kept
	flat.TiltsWhenCrushes = false;
	UnitTypeClass & plain = *new UnitTypeClass("D4FPLAIN"); // kept
	plain.TiltsWhenCrushes = true;
	UnitTypeClass & always = *new UnitTypeClass("D4FALWAYS"); // kept
	UnitTypeClass & never = *new UnitTypeClass("D4FNEVER"); // kept
	CCINIClass ini;
	ini.WriteString("D4FTANK", "TiltsWhenCrushes.Vehicles", "no");
	ini.WriteString("D4FTANK", "CrushForwardTiltPerFrame", "-0.1");
	ini.WriteString("D4FTANK", "CrushOverlayExtraForwardTilt", "0.5");
	ini.WriteString("D4FTANK", "CrushSlowdownMultiplier", "0.75");
	ini.WriteString("D4FFLAT", "TiltsWhenCrushes.Overlays", "yes");
	ini.WriteString("D4FALWAYS", "CrateGoodie.RerollChance", "100%");
	ini.WriteString("D4FNEVER", "CrateGoodie.RerollChance", "0.0");
	ini.WriteString("CrateRules", "UnitCrateVehicleCap", "3");
	ini.WriteString("CrateRules", "FreeMCV.CreditsThreshold", "200");
	ini.WriteString("CombatDamage", "IvanBombAttachToCenter", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &flat, &plain, &always, &never}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Read_General(&ini);
	};
	FakeUnit tankUnit;
	tankUnit.Type = &tank;
	FakeUnit flatUnit;
	flatUnit.Type = &flat;
	FakeUnit plainUnit;
	plainUnit.Type = &plain;
	HouseTypeClass & country = *new HouseTypeClass("D4FLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	house.OwnedUnits = 4;
	house.Balance = 1000;
	rules.FreeMCV = true;

	read(Library::Id::Delta3);
	Check("delta3: a crushed vehicle tilts, as gamemd", Library::Delta4::Tilts_When_Crushing(&tankUnit, true, true));
	Check("delta3: gamemd's tilt", Library::Delta4::Crush_Tilt(&tankUnit, -0.05f) == -0.05f);
	Check("delta3: gamemd's 0.02 back", Library::Delta4::Crush_Overlay_Tilt(&tankUnit) == 0.02f);
	Check("delta3: gamemd's 0.2 crawl", Library::Delta4::Crush_Slowdown(&tankUnit, 0.2) == 0.2);
	Check("delta3: 4 vehicles: not capped at 50", !Library::Delta4::Unit_Crate_Capped(&house));
	Check("delta3: 1000 credits: no MCV under 1500", !Library::Delta4::Free_MCV(&house));
	Check("delta3: no rerolls", !Library::Delta4::Crate_Reroll(&always));
	CoordStruct const there{1000, 2000, 30};
	plainUnit.Location = there;
	CoordStruct const bomb = Library::Delta4::Bomb_Coords(&plainUnit);
	Check("delta3: the bomb at the target's place", bomb.X == 1000 && bomb.Y == 2000 && bomb.Z == 30);
	Check("delta3: random crates anywhere", Library::Delta4::Crate_Cell_Allowed(CellStruct{1, 1}));

	read(Library::Id::Delta4);
	Check("delta4: TiltsWhenCrushes.Vehicles=no", !Library::Delta4::Tilts_When_Crushing(&tankUnit, true, true));
	Check("delta4: overlays from TiltsWhenCrushes=", Library::Delta4::Tilts_When_Crushing(&tankUnit, false, false));
	Check("delta4: TiltsWhenCrushes.Overlays=yes", Library::Delta4::Tilts_When_Crushing(&flatUnit, false, false));
	Check("delta4: vehicles from TiltsWhenCrushes=no", !Library::Delta4::Tilts_When_Crushing(&flatUnit, true, true));
	Check("delta4: unset: TiltsWhenCrushes=", Library::Delta4::Tilts_When_Crushing(&plainUnit, true, false));
	Check("delta4: CrushForwardTiltPerFrame=", Library::Delta4::Crush_Tilt(&tankUnit, -0.05f) == -0.1f);
	Check("delta4: unset: gamemd's", Library::Delta4::Crush_Tilt(&plainUnit, -0.02f) == -0.02f);
	Check("delta4: CrushOverlayExtraForwardTilt=", Library::Delta4::Crush_Overlay_Tilt(&tankUnit) == 0.5f);
	Check("delta4: CrushSlowdownMultiplier=", Library::Delta4::Crush_Slowdown(&tankUnit, 0.2) == 0.75);
	Check("delta4: unset crawl", Library::Delta4::Crush_Slowdown(&plainUnit, 0.2) == 0.2);
	Check("delta4: UnitCrateVehicleCap=3: capped", Library::Delta4::Unit_Crate_Capped(&house));
	Check("delta4: FreeMCV.CreditsThreshold=200", Library::Delta4::Free_MCV(&house));
	rules.FreeMCV = false;
	Check("delta4: FreeMCV=no: none", !Library::Delta4::Free_MCV(&house));
	rules.FreeMCV = true;
	int draws = 0;
	while (Library::Delta4::Crate_Reroll(&always)) {
		++draws;
	}
	CheckIs("delta4: 100%: drawn again, at most 1000 times", draws, 1000);
	Check("delta4: then again from the start", Library::Delta4::Crate_Reroll(&always));
	Check("delta4: 0.0: kept", !Library::Delta4::Crate_Reroll(&never));
	Check("delta4: unset: kept", !Library::Delta4::Crate_Reroll(&plain));
	CoordStruct const unitBomb = Library::Delta4::Bomb_Coords(&plainUnit);
	Check("delta4: a vehicle's bomb at its place", unitBomb.X == 1000 && unitBomb.Y == 2000);

	ini.WriteString("CrateRules", "UnitCrateVehicleCap", "-1");
	read(Library::Id::Delta4);
	house.OwnedUnits = 5000;
	Check("delta4: a negative cap: none", !Library::Delta4::Unit_Crate_Capped(&house));

	for (FakeUnit * unit : {&tankUnit, &flatUnit, &plainUnit}) {
		unit->Type = nullptr;
	}
	Library::Clear();
	RulesClass::Instance = savedRules;
}

// Wave 4g: factory bonuses, build area and spawns attacking at once.
void TestProduction()
{
	BuildingTypeClass & plantA = *new BuildingTypeClass("D4GPLANTA"); // kept
	plantA.InfantryCostBonus = 0.5f;
	plantA.UnitsCostBonus = 0.8f;
	BuildingTypeClass & plantB = *new BuildingTypeClass("D4GPLANTB"); // kept
	plantB.UnitsCostBonus = 0.9f;
	InfantryTypeClass & soldier = *new InfantryTypeClass("D4GSOLDIER"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D4GTANK"); // kept
	UnitTypeClass & jeep = *new UnitTypeClass("D4GJEEP"); // kept
	BuildingTypeClass & factory = *new BuildingTypeClass("D4GFACTORY"); // kept
	factory.Factory = AbstractType::UnitType;
	BuildingTypeClass & yard = *new BuildingTypeClass("D4GYARD"); // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("D4GSHED"); // kept
	BuildingTypeClass & picky = *new BuildingTypeClass("D4GPICKY"); // kept
	BuildingTypeClass & fussy = *new BuildingTypeClass("D4GFUSSY"); // kept
	BuildingTypeClass & slow = *new BuildingTypeClass("D4GSLOW"); // kept
	UnitTypeClass & carrier = *new UnitTypeClass("D4GCARRIER"); // kept
	CCINIClass ini;
	ini.WriteString("D4GPLANTA", "FactoryPlant.AllowTypes", "D4GSOLDIER");
	ini.WriteString("D4GPLANTB", "FactoryPlant.DisallowTypes", "d4gtank, none");
	ini.WriteString("D4GFACTORY", "ExcludeFromMultipleFactoryBonus", "yes");
	ini.WriteString("D4GPICKY", "Adjacent.Allowed", "D4GYARD");
	ini.WriteString("D4GFUSSY", "Adjacent.Disallowed", "D4GSHED");
	ini.WriteString("D4GSLOW", "NoBuildAreaOnBuildup", "yes");
	ini.WriteString("D4GCARRIER", "Spawner.AttackImmediately", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&plantA, &plantB, &soldier, &tank,
				&jeep, &factory, &yard, &shed, &picky, &fussy, &slow, &carrier}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	HouseTypeClass & country = *new HouseTypeClass("D4GLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	FakeBuilding plantOne;
	plantOne.Type = &plantA;
	FakeBuilding plantTwo;
	plantTwo.Type = &plantB;
	house.FactoryPlants.AddItem(&plantOne);
	house.FactoryPlants.AddItem(&plantTwo);
	house.CalculateCostMultipliers();
	FakeBuilding works;
	works.Type = &factory;
	works.InLimbo = false;
	house.Buildings.AddItem(&works);
	house.NumWarFactories = 2;
	house.NumShipyards = 1;
	FakeBuilding yardOne;
	yardOne.Type = &yard;
	FakeBuilding shedOne;
	shedOne.Type = &shed;
	FakeBuilding slowOne;
	slowOne.Type = &slow;
	FakeUnit carrierUnit;
	carrierUnit.Type = &carrier;

	read(Library::Id::Delta3);
	Check("delta3: gamemd's multiplier for a vehicle", Library::Delta4::Plant_Cost(&house, &tank) == static_cast<double>(house.CostUnitsMult) && house.CostUnitsMult < 0.73f);
	CheckIs("delta3: every war factory counts", Library::Delta4::Factory_Count(&house, static_cast<int>(AbstractType::Unit), false), 2);
	Check("delta3: any neighbour gives area", Library::Delta4::Gives_Build_Area(&picky, &shedOne));
	Check("delta3: spawns wait", !Library::Delta4::Attacks_At_Once(&carrierUnit));

	read(Library::Id::Delta4);
	Check("delta4: a soldier: both plants", Library::Delta4::Plant_Cost(&house, &soldier) == 0.5);
	Check("delta4: a disallowed, unlisted tank: none", Library::Delta4::Plant_Cost(&house, &tank) == 1.0);
	Check("delta4: a jeep: the second plant", Library::Delta4::Plant_Cost(&house, &jeep) == static_cast<double>(0.9f));
	CheckIs("delta4: the excluded factory left out", Library::Delta4::Factory_Count(&house, static_cast<int>(AbstractType::Unit), false), 1);
	CheckIs("delta4: ships not touched", Library::Delta4::Factory_Count(&house, static_cast<int>(AbstractType::Unit), true), 1);
	works.InLimbo = true;
	CheckIs("delta4: off the map: counted as gamemd", Library::Delta4::Factory_Count(&house, static_cast<int>(AbstractType::Unit), false), 2);
	works.InLimbo = false;
	Check("delta4: Adjacent.Allowed: the listed", Library::Delta4::Gives_Build_Area(&picky, &yardOne));
	Check("delta4: ... not the rest", !Library::Delta4::Gives_Build_Area(&picky, &shedOne));
	Check("delta4: Adjacent.Disallowed: the listed not", !Library::Delta4::Gives_Build_Area(&fussy, &shedOne));
	Check("delta4: ... the rest", Library::Delta4::Gives_Build_Area(&fussy, &yardOne));
	slowOne.CurrentMission = Mission::Construction;
	Check("delta4: NoBuildAreaOnBuildup: none while built up", !Library::Delta4::Gives_Build_Area(&shed, &slowOne));
	slowOne.CurrentMission = Mission::Guard;
	Check("delta4: ... then some", Library::Delta4::Gives_Build_Area(&shed, &slowOne));
	Check("delta4: Spawner.AttackImmediately=yes", Library::Delta4::Attacks_At_Once(&carrierUnit));

	house.FactoryPlants.Clear();
	house.Buildings.Clear();
	for (FakeBuilding * building : {&plantOne, &plantTwo, &works, &yardOne, &shedOne, &slowOne}) {
		building->Type = nullptr;
	}
	carrierUnit.Type = nullptr;
	Library::Clear();
}

// Wave 4h: building unit repair.
void TestRepair()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	rules.RepairStep = 5;
	rules.IRepairStep = 1;
	rules.RepairPercent = 0.25;
	BuildingTypeClass & depot = *new BuildingTypeClass("D4HDEPOT"); // kept
	BuildingTypeClass & clinic = *new BuildingTypeClass("D4HCLINIC"); // kept
	BuildingTypeClass & field = *new BuildingTypeClass("D4HFIELD"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("D4HPLAIN"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D4HTANK"); // kept
	tank.Strength = 100;
	tank.Cost = 800;
	InfantryTypeClass & man = *new InfantryTypeClass("D4HMAN"); // kept
	man.Strength = 100;
	man.Cost = 200;
	CCINIClass ini;
	ini.WriteString("D4HDEPOT", "Units.RepairRate", "0.5");
	ini.WriteString("D4HDEPOT", "Units.RepairStep", "10");
	ini.WriteString("D4HDEPOT", "Units.RepairPercent", "50%");
	ini.WriteString("D4HCLINIC", "Units.UseRepairCost", "yes");
	ini.WriteString("D4HFIELD", "Units.RepairRate", "-1");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&depot, &clinic, &field, &plain, &tank, &man}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	FakeBuilding depotOne;
	depotOne.Type = &depot;
	FakeBuilding clinicOne;
	clinicOne.Type = &clinic;
	FakeBuilding fieldOne;
	fieldOne.Type = &field;
	FakeBuilding plainOne;
	plainOne.Type = &plain;
	FakeUnit tankUnit;
	tankUnit.Type = &tank;
	FakeInfantry soldier;
	soldier.Type = &man;

	read(Library::Id::Delta3);
	Check("delta3: gamemd's rate", Library::Delta4::Repair_Rate(&depotOne, 0.016) == 0.016);
	CheckIs("delta3: gamemd's step", Library::Delta4::Repair_Step(&depotOne, 5), 5);
	CheckIs("delta3: gamemd's cost", Library::Delta4::Repair_Cost(&tankUnit, &depotOne, 10), 10);

	read(Library::Id::Delta4);
	Check("delta4: Units.RepairRate=", Library::Delta4::Repair_Rate(&depotOne, 0.016) == 0.5);
	Check("delta4: unset: the stock rate", Library::Delta4::Repair_Rate(&plainOne, 0.016) == 0.016);
	CheckIs("delta4: Units.RepairStep=", Library::Delta4::Repair_Step(&depotOne, 5), 10);
	CheckIs("delta4: unset: the type's step", Library::Delta4::Repair_Step(&plainOne, 5), 5);
	// 800 / (100 / 10) x 50% = 40.
	CheckIs("delta4: the step's cost from the keys", Library::Delta4::Repair_Cost(&tankUnit, &depotOne, 10), 40);
	CheckIs("delta4: infantry pay nothing by default", Library::Delta4::Repair_Cost(&soldier, &depotOne, 0), 0);
	// 200 / (100 / 1) x 25% = 0.5: at least 1.
	CheckIs("delta4: Units.UseRepairCost=yes: infantry pay, at least 1", Library::Delta4::Repair_Cost(&soldier, &clinicOne, 0), 1);
	CheckIs("delta4: no keys: gamemd's cost", Library::Delta4::Repair_Cost(&tankUnit, &plainOne, 10), 10);
	CheckIs("delta4: a negative airfield rate: no repair",
		Library::Delta4::Airfield_Repair(&fieldOne, &tankUnit), static_cast<int>(RadioCommand::AnswerNegative));

	for (FakeBuilding * building : {&depotOne, &clinicOne, &fieldOne, &plainOne}) {
		building->Type = nullptr;
	}
	tankUnit.Type = nullptr;
	soldier.Type = nullptr;
	Library::Clear();
	RulesClass::Instance = savedRules;
}

// Wave 4i: particles and two fixes.
void TestParticles()
{
	ParticleSystemTypeClass & flame = *new ParticleSystemTypeClass("D4IFLAME"); // kept
	ParticleSystemTypeClass & torch = *new ParticleSystemTypeClass("D4ITORCH"); // kept
	ParticleTypeClass & gas = *new ParticleTypeClass("D4IGAS"); // kept
	ParticleTypeClass & fog = *new ParticleTypeClass("D4IFOG"); // kept
	CCINIClass ini;
	ini.WriteString("D4IFLAME", "AdjustTargetCoordsOnRotation", "no");
	ini.WriteString("D4IGAS", "Gas.MaxDriftSpeed", "5");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Particle_System_Type(&flame, &ini);
		Library::Read_Particle_System_Type(&torch, &ini);
		Library::Read_Particle_Type(&gas, &ini);
		Library::Read_Particle_Type(&fog, &ini);
	};
	int const init = Unsorted::ScenarioInit;

	read(Library::Id::Delta3);
	Check("delta3: fire follows its firer", Library::Delta4::Fire_Follows(&flame));
	CheckIs("delta3: gas drifts at 2", Library::Delta4::Gas_Drift(&gas), 2);
	Unsorted::ScenarioInit = 1;
	Check("delta3: the map's buildings smoke", !Library::Delta4::Skip_Natural_System());

	read(Library::Id::Delta4);
	Check("delta4: AdjustTargetCoordsOnRotation=no", !Library::Delta4::Fire_Follows(&flame));
	Check("delta4: unset: follows", Library::Delta4::Fire_Follows(&torch));
	CheckIs("delta4: Gas.MaxDriftSpeed=5", Library::Delta4::Gas_Drift(&gas), 5);
	CheckIs("delta4: unset: 2", Library::Delta4::Gas_Drift(&fog), 2);
	Check("delta4: none while the map is read", Library::Delta4::Skip_Natural_System());
	Unsorted::ScenarioInit = 0;
	Check("delta4: built later: made", !Library::Delta4::Skip_Natural_System());
	FakeUnit loose;
	Library::Delta4::Free_Captured(&loose);
	Check("delta4: no controller: nothing", loose.MindControlledBy == nullptr);

	Unsorted::ScenarioInit = init;
	Library::Clear();
}

// Wave 4j: MCV redeploying in campaigns and some of 0.4's fixes.
void TestFixes()
{
	int const oldMode = SessionClass::Instance.GameMode;
	bool const oldRedeploy = SessionClass::Instance.Config.MCVRedeploy;
	BuildingTypeClass & yard = *new BuildingTypeClass("D4JYARD"); // kept
	BuildingTypeClass & base = *new BuildingTypeClass("D4JBASE"); // kept
	BuildingTypeClass & camp = *new BuildingTypeClass("D4JCAMP"); // kept
	UnitTypeClass & mcv = *new UnitTypeClass("D4JMCV"); // kept
	yard.ConstructionYard = true;
	yard.UndeploysInto = &mcv;
	base.UndeploysInto = &mcv;
	camp.UndeploysInto = &mcv;
	CCINIClass rules;
	rules.WriteString("D4JBASE", "UndeploysInto.Sellable", "yes");
	CCINIClass map;
	map.WriteString("Basic", "MCVRedeploys", "yes");
	HouseTypeClass & country = *new HouseTypeClass("D4JLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	house.IsHumanPlayer = true;
	FakeBuilding yardOne;
	yardOne.Type = &yard;
	yardOne.Owner = &house;
	FakeBuilding baseOne;
	baseOne.Type = &base;
	baseOne.Owner = &house;
	FakeBuilding campOne;
	campOne.Type = &camp;
	campOne.Owner = &house;
	auto read = [&](Library::Id id) {
		Series(id);
		for (BuildingTypeClass * type : {&yard, &base, &camp}) {
			Library::Read_Techno_Type(type, &rules);
		}
		Library::Delta4::Read_Map_Basic(&map);
	};
	int const wetFire = static_cast<int>(Sequence::SecondaryFire);
	int const wetProne = static_cast<int>(Sequence::SecondaryProne);
	int const wet = static_cast<int>(Sequence::WetAttack);
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Config.MCVRedeploy = false;

	read(Library::Id::Delta3);
	Check("delta3: no campaign redeploying", !Library::Delta4::Campaign_Redeploys());
	yardOne.ArchiveTarget = &yardOne;
	Check("delta3: a campaign yard cannot pack up", !yardOne.CanUndeploy());
	Check("delta3: a sold UndeploysInto building packs up", baseOne.CanUndeploy());
	CheckIs("delta3: SecondaryFire in water stays", Library::Delta4::Wet_Sequence(wetFire), wetFire);

	read(Library::Id::Delta4);
	Check("delta4: [Basic] MCVRedeploys=yes in a campaign", Library::Delta4::Campaign_Redeploys());
	Check("delta4: the campaign yard told where to go packs up", yardOne.CanUndeploy());
	Check("delta4: the yard is controllable", yardOne.IsControllable());
	yardOne.ArchiveTarget = nullptr;
	Check("delta4: sold with nowhere to go: sold", !yardOne.CanUndeploy());
	Check("delta4: the sold yard's EVA", Library::Delta4::Sale_Eva(&yardOne));
	Check("delta4: UndeploysInto.Sellable=yes: sold", !baseOne.CanUndeploy());
	Check("delta4: unset: packs up", campOne.CanUndeploy());
	Check("delta4: packing up: no EVA", !Library::Delta4::Sale_Eva(&campOne));
	baseOne.ArchiveTarget = &baseOne;
	Check("delta4: Sellable but told where to go: packs up", baseOne.CanUndeploy());
	baseOne.ArchiveTarget = nullptr;
	CheckIs("delta4: SecondaryFire in water: WetAttack", Library::Delta4::Wet_Sequence(wetFire), wet);
	CheckIs("delta4: SecondaryProne in water: WetAttack", Library::Delta4::Wet_Sequence(wetProne), wet);
	CheckIs("delta4: others stay", Library::Delta4::Wet_Sequence(static_cast<int>(Sequence::Walk)),
		static_cast<int>(Sequence::Walk));
	{
		// Delta 6 (Phobos 0.5) [General] SecondaryFireSequenceLandOnly=.
		CCINIClass general;
		general.WriteString("General", "SecondaryFireSequenceLandOnly", "no");
		Series(Library::Id::Delta5);
		Library::Read_General(&general);
		CheckIs("delta5 SecondaryFireSequenceLandOnly=no: WetAttack", Library::Delta4::Wet_Sequence(wetFire), wet);
		Series(Library::Id::Delta6);
		CheckIs("delta6 by default: WetAttack", Library::Delta4::Wet_Sequence(wetProne), wet);
		Library::Read_General(&general);
		CheckIs("delta6 SecondaryFireSequenceLandOnly=no: SecondaryFire", Library::Delta4::Wet_Sequence(wetFire), wetFire);
		CheckIs("delta6 SecondaryFireSequenceLandOnly=no: SecondaryProne", Library::Delta4::Wet_Sequence(wetProne), wetProne);
		read(Library::Id::Delta4);
	}
	Check("delta4: not selling: the rally line", !Library::Delta4::Hide_Rally_Line(&campOne));
	campOne.QueuedMission = Mission::Selling;
	Check("delta4: packing up: no rally line", Library::Delta4::Hide_Rally_Line(&campOne));
	campOne.QueuedMission = Mission::None;

	TActionClass & off = *new TActionClass; // kept
	off.ActionKind = 510;
	off.Param3 = 0;
	CheckIs("delta4: action 510 is ours", Library::Delta4::Trigger_Action(&off), 1);
	Check("delta4: action 510 no: no redeploying", !Library::Delta4::Campaign_Redeploys());
	SessionClass::Instance.GameMode = 5;
	off.Param3 = 1;
	Library::Delta4::Trigger_Action(&off);
	Check("delta4: action 510 outside a campaign: the game's MCVRedeploys", SessionClass::Instance.Config.MCVRedeploy);
	Check("delta4: outside a campaign the map's key is not asked", !Library::Delta4::Campaign_Redeploys());
	off.ActionKind = 509;
	CheckIs("delta4: other actions are not", Library::Delta4::Trigger_Action(&off), -1);

	for (FakeBuilding * building : {&yardOne, &baseOne, &campOne}) {
		building->ArchiveTarget = nullptr;
		building->Owner = nullptr;
		building->Type = nullptr;
	}
	SessionClass::Instance.GameMode = oldMode;
	SessionClass::Instance.Config.MCVRedeploy = oldRedeploy;
	Library::Clear();
}

// Wave 4k: the Iron Curtain on organics, shrapnel aiming.
void TestCurtain()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	WarheadTypeClass & c4 = *new WarheadTypeClass("D4KC4"); // kept
	rules.C4Warhead = &c4;
	InfantryTypeClass & man = *new InfantryTypeClass("D4KMAN"); // kept
	man.Strength = 100;
	UnitTypeClass & dog = *new UnitTypeClass("D4KDOG"); // kept
	dog.Organic = true;
	dog.Strength = 100;
	UnitTypeClass & tank = *new UnitTypeClass("D4KTANK"); // kept
	tank.Strength = 100;
	BulletTypeClass & frag = *new BulletTypeClass("D4KFRAG"); // kept
	BulletTypeClass & shell = *new BulletTypeClass("D4KSHELL"); // kept
	CCINIClass ini;
	ini.WriteString("CombatDamage", "IronCurtain.EffectOnOrganics", "invulnerable");
	ini.WriteString("CombatDamage", "ForceShield.KillOrganicsWarhead", "D4KSHIELDWH");
	ini.WriteString("D4KDOG", "IronCurtain.Effect", "ignore");
	ini.WriteString("D4KDOG", "ForceShield.KillWarhead", "D4KDOGWH");
	ini.WriteString("D4KFRAG", "Shrapnel.UseWeaponTargeting", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&man, &dog, &tank}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Read_Bullet_Type(&frag, &ini);
		Library::Read_Bullet_Type(&shell, &ini);
	};
	FakeInfantry soldier;
	soldier.Type = &man;
	soldier.Health = 100;
	FakeUnit hound;
	hound.Type = &dog;
	hound.Health = 100;
	FakeUnit armour;
	armour.Type = &tank;

	read(Library::Id::Delta3);
	CheckIs("delta3: gamemd's (kill)", Library::Delta4::Curtain_Effect(&soldier, false), -1);
	Check("delta3: C4Warhead=", Library::Delta4::Curtain_Warhead(&soldier, true, &c4) == &c4);

	read(Library::Id::Delta4);
	CheckIs("delta4: IronCurtain.EffectOnOrganics=invulnerable", Library::Delta4::Curtain_Effect(&soldier, false), 1);
	CheckIs("delta4: IronCurtain.Effect=ignore", Library::Delta4::Curtain_Effect(&hound, false), 2);
	CheckIs("delta4: not organic: gamemd's", Library::Delta4::Curtain_Effect(&armour, false), -1);
	CheckIs("delta4: the Force Shield unset: kill", Library::Delta4::Curtain_Effect(&soldier, true), -1);
	WarheadTypeClass const * const shieldHead = Library::Delta4::Curtain_Warhead(&soldier, true, &c4);
	Check("delta4: ForceShield.KillOrganicsWarhead=",
		shieldHead != nullptr && std::strcmp(shieldHead->ID, "D4KSHIELDWH") == 0);
	WarheadTypeClass const * const dogHead = Library::Delta4::Curtain_Warhead(&hound, true, &c4);
	Check("delta4: ForceShield.KillWarhead= first", dogHead != nullptr && std::strcmp(dogHead->ID, "D4KDOGWH") == 0);
	Check("delta4: the Iron Curtain unset: C4Warhead=", Library::Delta4::Curtain_Warhead(&soldier, false, &c4) == &c4);
	soldier.IronCurtain(200, nullptr, false);
	CheckIs("delta4: invulnerable: the curtain's time", soldier.IronCurtainTimer.TimeLeft, 200);
	CheckIs("delta4: invulnerable: unhurt", soldier.Health, 100);
	hound.IronCurtain(200, nullptr, false);
	CheckIs("delta4: ignore: no curtain", hound.IronCurtainTimer.TimeLeft, 0);
	CheckIs("delta4: ignore: unhurt", hound.Health, 100);

	// ForceShield.KeptOnDeploy= (Delta 3's carry).
	FakeUnit shielded;
	shielded.Type = &tank;
	FakeUnit unpacked;
	unpacked.Type = &dog;
	shielded.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	shielded.IronCurtainTimer.TimeLeft = 150;
	shielded.ForceShielded = 1;
	Library::Delta3::Keep_Iron_Curtain(&shielded, &unpacked);
	CheckIs("delta4: a force shield not kept by default", unpacked.IronCurtainTimer.GetTimeLeft(), 0);
	ini.WriteString("D4KTANK", "ForceShield.KeptOnDeploy", "yes");
	read(Library::Id::Delta4);
	Library::Delta3::Keep_Iron_Curtain(&shielded, &unpacked);
	Check("delta4: ForceShield.KeptOnDeploy=yes: kept",
		unpacked.IronCurtainTimer.GetTimeLeft() > 0 && unpacked.ForceShielded == 1);
	shielded.Type = nullptr;
	unpacked.Type = nullptr;

	// Shrapnel: the firer's house allied with nobody but itself.
	HouseTypeClass & country = *new HouseTypeClass("D4KLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	armour.Owner = &house;
	soldier.Owner = &house;
	WeaponTypeClass & splinter = *new WeaponTypeClass("D4KSPLINTER"); // kept
	TypedFakeBullet fragment;
	fragment.Type = &frag;
	fragment.Owner = &armour;
	TypedFakeBullet plain;
	plain.Type = &shell;
	plain.Owner = &armour;
	man.LegalTarget = false;
	Check("delta4: shrapnel aimed: LegalTarget=no is passed over",
		!Library::Delta4::Shrapnel_Hits(&fragment, &splinter, &soldier));
	man.LegalTarget = true;
	Check("delta4: shrapnel aimed: an ally is hit (CanTargetHouses= all)",
		Library::Delta4::Shrapnel_Hits(&fragment, &splinter, &soldier));
	Check("delta4: unset: gamemd's, no ally", !Library::Delta4::Shrapnel_Hits(&plain, &splinter, &soldier));
	fragment.Owner = nullptr;
	plain.Owner = nullptr;
	fragment.Type = nullptr;
	plain.Type = nullptr;

	soldier.Owner = nullptr;
	armour.Owner = nullptr;
	soldier.Type = nullptr;
	hound.Type = nullptr;
	armour.Type = nullptr;
	Library::Clear();
	RulesClass::Instance = savedRules;
}

// Wave 4m: projectiles blocked by land or water.
void TestSurface()
{
	BulletTypeClass & torpedo = *new BulletTypeClass("D4MTORP"); // kept
	BulletTypeClass & skimmer = *new BulletTypeClass("D4MSKIM"); // kept
	BulletTypeClass & shell = *new BulletTypeClass("D4MSHELL"); // kept
	CCINIClass ini;
	ini.WriteString("D4MTORP", "SubjectToLand", "yes");
	ini.WriteString("D4MSKIM", "SubjectToLand", "no");
	ini.WriteString("D4MSKIM", "SubjectToWater", "yes");
	ini.WriteString("D4MSKIM", "SubjectToWater.Detonate", "no");
	auto read = [&](Library::Id id) {
		Series(id);
		for (BulletTypeClass * type : {&torpedo, &skimmer, &shell}) {
			Library::Read_Bullet_Type(type, &ini);
		}
	};
	CellClass land;
	land.Land = LandType::Clear;
	CellClass sea;
	sea.Land = LandType::Water;
	CellClass from;
	from.Land = LandType::Water;
	CellClass to;
	to.Land = LandType::Clear;

	read(Library::Id::Delta3);
	Check("delta3: no surface keys", !Library::Delta4::Surface_Keys(&torpedo));
	Check("delta3: land does not block", !Library::Delta4::Surface_Blocks(&torpedo, &land, &from, &to));

	read(Library::Id::Delta4);
	Check("delta4: SubjectToLand=yes", Library::Delta4::Surface_Keys(&torpedo));
	Check("delta4: SubjectToWater=yes", Library::Delta4::Surface_Keys(&skimmer));
	Check("delta4: unset: none", !Library::Delta4::Surface_Keys(&shell));
	Check("delta4: land blocks a torpedo", Library::Delta4::Surface_Blocks(&torpedo, &land, &from, &to));
	Check("delta4: water does not", !Library::Delta4::Surface_Blocks(&torpedo, &sea, &from, &to));
	Check("delta4: not its target's cell", !Library::Delta4::Surface_Blocks(&torpedo, &to, &from, &to));
	Check("delta4: water blocks the skimmer", Library::Delta4::Surface_Blocks(&skimmer, &sea, &land, &to));
	Check("delta4: not its own start", !Library::Delta4::Surface_Blocks(&skimmer, &from, &from, &to));
	Check("delta4: SubjectToLand= given: Level's land test gives way", Library::Delta4::Level_Land_Set(&skimmer)
		&& Library::Delta4::Level_Land_Set(&torpedo) && !Library::Delta4::Level_Land_Set(&shell));
	Library::Clear();
}

// Wave 4n: the revenge weapon.
void TestRevenge()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4NTANK"); // kept
	UnitTypeClass & plainTank = *new UnitTypeClass("D4NPLAIN"); // kept
	WarheadTypeClass & bullet = *new WarheadTypeClass("D4NBULLET"); // kept
	WarheadTypeClass & quiet = *new WarheadTypeClass("D4NQUIET"); // kept
	WarheadTypeClass & picky = *new WarheadTypeClass("D4NPICKY"); // kept
	CCINIClass ini;
	ini.WriteString("D4NTANK", "RevengeWeapon", "D4NREVENGE");
	ini.WriteString("D4NTANK", "RevengeWeapon.AffectsHouses", "enemies");
	ini.WriteString("D4NQUIET", "SuppressRevengeWeapons", "yes");
	ini.WriteString("D4NPICKY", "SuppressRevengeWeapons", "yes");
	ini.WriteString("D4NPICKY", "SuppressRevengeWeapons.Types", "D4NOTHER");
	WeaponTypeClass * const revenge = WeaponTypeClass::FindOrAllocate("D4NREVENGE");
	revenge->Warhead = &bullet;
	revenge->Damage = 50;
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&tank, &ini);
		Library::Read_Techno_Type(&plainTank, &ini);
		for (WarheadTypeClass * warhead : {&bullet, &quiet, &picky}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	HouseTypeClass & country = *new HouseTypeClass("D4NLAND"); // kept
	HouseClass & mine = *new HouseClass; // kept
	mine.Type = &country;
	mine.ArrayIndex = 0;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.Type = &country;
	theirs.ArrayIndex = 1;
	FakeUnit victim;
	victim.Type = &tank;
	victim.Owner = &mine;
	FakeUnit killer;
	killer.Type = &plainTank;
	killer.Owner = &theirs;
	killer.IsAlive = true;
	FakeUnit friendly;
	friendly.Type = &plainTank;
	friendly.Owner = &mine;
	friendly.IsAlive = true;

	read(Library::Id::Delta3);
	Check("delta3: no revenge", Library::Delta4::Revenge_Weapon(&victim, &killer, &bullet) == nullptr);

	read(Library::Id::Delta4);
	Check("delta4: RevengeWeapon= at an enemy killer", Library::Delta4::Revenge_Weapon(&victim, &killer, &bullet) == revenge);
	Check("delta4: .AffectsHouses=enemies: not its own house",
		Library::Delta4::Revenge_Weapon(&victim, &friendly, &bullet) == nullptr);
	Check("delta4: not by itself", Library::Delta4::Revenge_Weapon(&victim, &victim, &bullet) == nullptr);
	Check("delta4: SuppressRevengeWeapons=yes", Library::Delta4::Revenge_Weapon(&victim, &killer, &quiet) == nullptr);
	Check("delta4: .Types= not listing it", Library::Delta4::Revenge_Weapon(&victim, &killer, &picky) == revenge);
	victim.Type = &plainTank;
	Check("delta4: a type without one", Library::Delta4::Revenge_Weapon(&victim, &killer, &bullet) == nullptr);
	victim.Type = &tank;
	killer.IsAlive = false;
	Check("delta4: a dead killer", Library::Delta4::Revenge_Weapon(&victim, &killer, &bullet) == nullptr);

	for (FakeUnit * unit : {&victim, &killer, &friendly}) {
		unit->Owner = nullptr;
		unit->Type = nullptr;
	}
	Library::Clear();
}

// Wave 4o: AutoDeath.TechnosExist=, .TechnosDontExist=.
void TestDeath()
{
	UnitTypeClass & sentry = *new UnitTypeClass("D4OSENTRY"); // kept
	UnitTypeClass & guard = *new UnitTypeClass("D4OGUARD"); // kept
	UnitTypeClass & beacon = *new UnitTypeClass("D4OBEACON"); // kept
	UnitTypeClass::Array.AddItem(&beacon);
	CCINIClass ini;
	ini.WriteString("D4OSENTRY", "AutoDeath.TechnosDontExist", "D4OBEACON");
	ini.WriteString("D4OGUARD", "AutoDeath.TechnosExist", "D4OBEACON");
	ini.WriteString("D4OGUARD", "AutoDeath.TechnosExist.AllowLimboed", "no");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&sentry, &ini);
		Library::Read_Techno_Type(&guard, &ini);
	};
	HouseTypeClass & country = *new HouseTypeClass("D4OLAND"); // kept
	HouseClass & mine = *new HouseClass; // kept
	mine.Type = &country;
	mine.ArrayIndex = 0;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.Type = &country;
	theirs.ArrayIndex = 1;
	FakeUnit post;
	post.Type = &sentry;
	post.Owner = &mine;
	FakeUnit watch;
	watch.Type = &guard;
	watch.Owner = &mine;

	read(Library::Id::Delta3);
	Check("delta3: no TechnosDontExist=", !Library::Delta4::Technos_Due(&post));

	read(Library::Id::Delta4);
	Check("delta4: no beacon: TechnosDontExist= kills", Library::Delta4::Technos_Due(&post));
	Check("delta4: no beacon: TechnosExist= spares", !Library::Delta4::Technos_Due(&watch));
	{
		FakeUnit light;
		light.Type = &beacon;
		light.Owner = &theirs;
		light.IsAlive = true;
		light.Health = 10;
		light.InLimbo = false;
		Check("delta4: an enemy's beacon: not the owner's (Houses=owner)", Library::Delta4::Technos_Due(&post));
		light.Owner = &mine;
		Check("delta4: its own beacon: spared", !Library::Delta4::Technos_Due(&post));
		Check("delta4: its own beacon: TechnosExist= kills", Library::Delta4::Technos_Due(&watch));
		light.InLimbo = true;
		Check("delta4: in limbo: not counted", !Library::Delta4::Technos_Due(&watch));
		light.Type = nullptr;
		light.Owner = nullptr;
	}
	post.Type = nullptr;
	post.Owner = nullptr;
	watch.Type = nullptr;
	watch.Owner = nullptr;
	for (int index = UnitTypeClass::Array.Count - 1; index >= 0; --index) {
		if (UnitTypeClass::Array.Items[index] == &beacon) {
			UnitTypeClass::Array.RemoveItem(index);
		}
	}
	Library::Clear();
}

// Wave 4p: buildup, selling, the selection flash, the timer's blink and
// the airstrike's spawn.
// [AudioVisual] VoxelLightSource= (delta4looks.cpp Voxel_Light): a world
// direction turned into the voxel camera's frame; gamemd's own light is
// about 0.201,-0.907,-0.362 in the world (the page); Delta 3 and a reset
// keep or bring back gamemd's.
void TestVoxelLight()
{
	Init_Voxel_Tables();
	VoxelDraw::SetLightAngle(0.7853749990463257F);
	Vector3D<float> const start = Unsorted::VoxelLightSource;
	auto near = [](Vector3D<float> const & a, Vector3D<float> const & b, float within) {
		return std::fabs(a.X - b.X) <= within && std::fabs(a.Y - b.Y) <= within && std::fabs(a.Z - b.Z) <= within;
	};
	CCINIClass ini;
	ini.WriteString("AudioVisual", "VoxelLightSource", "0.201,-0.907,-0.362");
	Series(Library::Id::Delta3);
	Library::Delta4::Read_Looks_Rules(&ini);
	Check("delta3: gamemd's light", near(Unsorted::VoxelLightSource, start, 0.0f));
	Series(Library::Id::Delta4);
	Library::Delta4::Read_Looks_Rules(&ini);
	Check("delta4: the page's vanilla direction, about gamemd's light",
		near(Unsorted::VoxelLightSource, start, 0.01f) && !near(Unsorted::VoxelLightSource, start, 0.0f));
	ini.WriteString("AudioVisual", "VoxelLightSource", "0.402,-1.814,-0.724");
	Library::Delta4::Read_Looks_Rules(&ini);
	Check("delta4: only the direction counts", near(Unsorted::VoxelLightSource, start, 0.01f));
	ini.WriteString("AudioVisual", "VoxelLightSource", "0,0,1");
	Library::Delta4::Read_Looks_Rules(&ini);
	Matrix3D const & camera = VoxelDefaultMatrix;
	Check("delta4: straight up, the camera's third column",
		near(Unsorted::VoxelLightSource, Vector3D<float>{camera.row[0][2], camera.row[1][2], camera.row[2][2]}, 0.0001f));
	ini.WriteString("AudioVisual", "VoxelLightSource", "0,0,0");
	Library::Delta4::Read_Looks_Rules(&ini);
	Check("delta4: no direction, kept", near(Unsorted::VoxelLightSource,
		Vector3D<float>{camera.row[0][2], camera.row[1][2], camera.row[2][2]}, 0.0001f));
	Library::Clear();
	Check("a reset: gamemd's light again", near(Unsorted::VoxelLightSource, start, 0.0f));
}

void TestLooks()
{
	BuildingTypeClass & yard = *new BuildingTypeClass("D4PYARD"); // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("D4PSHED"); // kept
	AircraftTypeClass & jet = *new AircraftTypeClass("D4PJET"); // kept
	AircraftTypeClass & plainJet = *new AircraftTypeClass("D4PPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D4PYARD", "SellBuildupLength", "10");
	ini.WriteString("D4PJET", "SpawnDistanceFromTarget", "5");
	ini.WriteString("D4PJET", "SpawnHeight", "600");
	ini.WriteString("AudioVisual", "SelectionFlashDuration", "12");
	ini.WriteString("AudioVisual", "TimerBlinkColorScheme", "D4PNOSUCHSCHEME");
	CCINIClass art;
	art.WriteString("D4PYARD", "ZShapePointMove.OnBuildup", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&yard, &shed, &jet, &plainJet}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Delta4::Read_Looks_Rules(&ini);
		Library::Delta4::Read_Building_Art(&yard, &art, "D4PYARD");
		Library::Delta4::Read_Building_Art(&shed, &art, "D4PSHED");
	};
	HouseTypeClass & country = *new HouseTypeClass("D4PLAND"); // kept
	HouseClass & mine = *new HouseClass; // kept
	mine.Type = &country;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.Type = &country;
	HouseClass * const player = HouseClass::CurrentPlayer;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = &mine;
	FakeUnit own;
	own.Owner = &mine;
	FakeUnit other;
	other.Owner = &theirs;
	FakeUnit goal;
	goal.Location = CoordStruct{10 * 256, 10 * 256, 0};
	CoordStruct const edge{30 * 256, 10 * 256, 0};
	ColorScheme * const stock = reinterpret_cast<ColorScheme *>(&ini);

	read(Library::Id::Delta3);
	CheckIs("delta3: sold in 23 frames", Library::Delta4::Sell_Length(&yard), 23);
	Check("delta3: no z shape in the buildup", !Library::Delta4::ZShape_On_Buildup(&yard));
	own.Flashing.DurationRemaining = 0;
	Library::Delta4::Selection_Flash(&own);
	CheckIs("delta3: no selection flash", own.Flashing.DurationRemaining, 0);
	Check("delta3: the edge", &Library::Delta4::Spawn_At(&jet, &goal, nullptr, edge) == &edge);

	read(Library::Id::Delta4);
	CheckIs("delta4: SellBuildupLength=10", Library::Delta4::Sell_Length(&yard), 10);
	CheckIs("delta4: 23 by default", Library::Delta4::Sell_Length(&shed), 23);
	Check("delta4: ZShapePointMove.OnBuildup=yes", Library::Delta4::ZShape_On_Buildup(&yard));
	Check("delta4: not by default", !Library::Delta4::ZShape_On_Buildup(&shed));
	Library::Delta4::Selection_Flash(&own);
	CheckIs("delta4: SelectionFlashDuration=12 on the player's own", own.Flashing.DurationRemaining, 12);
	other.Flashing.DurationRemaining = 0;
	Library::Delta4::Selection_Flash(&other);
	CheckIs("delta4: not on another house's", other.Flashing.DurationRemaining, 0);
	Check("delta4: a scheme not found keeps the stock one", Library::Delta4::Timer_Blink(stock) == stock);
	CoordStruct const spawn = Library::Delta4::Spawn_At(&jet, &goal, nullptr, edge);
	Check("delta4: SpawnDistanceFromTarget=5: five cells from the target toward the edge",
		spawn.X == 15 * 256 && spawn.Y == 10 * 256);
	Check("delta4: the destination when there is no target",
		Library::Delta4::Spawn_At(&jet, nullptr, &goal, edge).X == 15 * 256);
	Check("delta4: a type without it keeps the edge", &Library::Delta4::Spawn_At(&plainJet, &goal, nullptr, edge) == &edge);
	CoordStruct const near{12 * 256, 10 * 256, 0};
	Check("delta4: an edge nearer than the distance is kept",
		&Library::Delta4::Spawn_At(&jet, &goal, nullptr, near) == &near);

	own.Owner = nullptr;
	other.Owner = nullptr;
	HouseClass::CurrentPlayer = player;
	SessionClass::Instance.GameMode = mode;
	Library::Clear();
}

// Wave 4q: the landing direction.
void TestLanding()
{
	AircraftTypeClass & jet = *new AircraftTypeClass("D4QJET"); // kept
	AircraftTypeClass & free = *new AircraftTypeClass("D4QFREE"); // kept
	AircraftTypeClass & plain = *new AircraftTypeClass("D4QPLAIN"); // kept
	BuildingTypeClass & pad = *new BuildingTypeClass("D4QPAD"); // kept
	BuildingTypeClass & oldPad = *new BuildingTypeClass("D4QOLDPAD"); // kept
	pad.NumberOfDocks = 2;
	oldPad.NumberOfDocks = 1;
	free.AirportBound = false;
	jet.AirportBound = true;
	CCINIClass ini;
	ini.WriteString("D4QJET", "LandingDir", "64");
	ini.WriteString("D4QFREE", "LandingDir", "-1");
	ini.WriteString("D4QPAD", "AircraftDockingDir", "32");
	ini.WriteString("D4QPAD", "AircraftDockingDir1", "192");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&jet, &free, &plain, &pad, &oldPad}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	rules.PoseDir = 2;
	FakeAircraft plane;
	plane.Type = &jet;
	plane.SetLinkCount(1);
	FakeAircraft other;
	other.Type = &plain;
	FakeBuilding dock;
	dock.Type = &pad;
	dock.SetLinkCount(2);

	read(Library::Id::Delta3);
	CheckIs("delta3: gamemd's", Library::Delta4::Landing_Facing(&plane, 3), 3 << 13);

	read(Library::Id::Delta4);
	CheckIs("delta4: LandingDir=64", Library::Delta4::Landing_Facing(&plane, 3), 64 << 8);
	plane.Type = &plain;
	// 0.4's bug (0.5's migration notes): PoseDir=, LandingDir='s default,
	// taken as 256ths in the field.
	CheckIs("delta4: without it PoseDir as 256ths", Library::Delta4::Landing_Facing(&plane, 3), 2 << 8);
	plane.Type = &free;
	plane.PrimaryFacing.SetCurrent(DirStruct{0x5000, 0});
	CheckIs("delta4: LandingDir=-1 and AirportBound=no: its own facing", Library::Delta4::Landing_Facing(&plane, 3), 0x5000);
	plane.Type = &jet;

	plane.GetNthLink(0) = &dock;
	dock.GetNthLink(1) = &plane;
	CheckIs("delta4: the dock's AircraftDockingDir1=", Library::Delta4::Landing_Facing(&plane, 3), 192 << 8);
	dock.GetNthLink(1) = nullptr;
	dock.GetNthLink(0) = &plane;
	CheckIs("delta4: dock 0: AircraftDockingDir=", Library::Delta4::Landing_Facing(&plane, 3), 32 << 8);
	dock.Type = &oldPad;
	CheckIs("delta4: a dock without it: LandingDir=", Library::Delta4::Landing_Facing(&plane, 3), 64 << 8);
	plane.Type = &plain;
	CheckIs("delta4: neither: PoseDir (eighths)", Library::Delta4::Landing_Facing(&plane, 3), 2 << 13);
	other.Type = &plain;
	CheckIs("delta4: another aircraft in the field: PoseDir as 256ths", Library::Delta4::Landing_Facing(&other, 5), 2 << 8);
	// A spawn coming down on its spawner: the spawner's facing.
	FakeUnit carrier;
	carrier.PrimaryFacing.SetCurrent(DirStruct{0x3000, 0});
	other.SpawnOwner = &carrier;
	CheckIs("delta4: a spawn bound elsewhere: the field's", Library::Delta4::Landing_Facing(&other, 5), 2 << 8);
	other.Destination = &carrier;
	CheckIs("delta4: a spawn landing: its spawner's facing", Library::Delta4::Landing_Facing(&other, 5), 0x3000);
	Series(Library::Id::Delta3);
	CheckIs("delta3: a spawn landing: gamemd's", Library::Delta4::Landing_Facing(&other, 5), 5 << 13);
	other.Destination = nullptr;
	other.SpawnOwner = nullptr;

	// LIBRARY Delta5 (Phobos 0.4.0.2): a map redefining the pad without
	// its docking keys. Delta 4 (0.4.0.1) loses them, Delta 5 keeps them.
	CCINIClass map;
	map.WriteString("D4QPAD", "Strength", "900");
	plane.Type = &jet;
	dock.Type = &pad;
	auto mapped = [&](Library::Id id) {
		read(id);
		Library::Read_Techno_Type(&pad, &map);
	};
	mapped(Library::Id::Delta4);
	CheckIs("delta4: the map's section: dock 0's direction gone", Library::Delta4::Landing_Facing(&plane, 3), 64 << 8);
	mapped(Library::Id::Delta5);
	CheckIs("delta5: the map's section: dock 0's kept", Library::Delta4::Landing_Facing(&plane, 3), 32 << 8);

	// Phobos 0.5 (Delta 6): directions above 255 wrap (0.4 clamped them);
	// in the field PoseDir.Field= (32 times PoseDir=); a dock without a
	// direction AircraftDockingDir.DefaultToPoseDir= (no: gamemd's).
	ini.WriteString("D4QJET", "LandingDir", "300");
	ini.WriteString("D4QOLDPAD", "AircraftDockingDir.DefaultToPoseDir", "no");
	read(Library::Id::Delta5);
	plane.GetNthLink(0) = nullptr;
	dock.GetNthLink(0) = nullptr;
	CheckIs("delta5: LandingDir=300 clamped", Library::Delta4::Landing_Facing(&plane, 3), 255 << 8);
	plane.GetNthLink(0) = &dock;
	dock.GetNthLink(0) = &plane;
	dock.Type = &oldPad;
	plane.Type = &plain;
	CheckIs("delta5: a dock without a direction: PoseDir", Library::Delta4::Landing_Facing(&plane, 3), 2 << 13);
	plane.Type = &jet;
	dock.Type = &pad;
	read(Library::Id::Delta6);
	CheckIs("delta6: the dock's own first", Library::Delta4::Landing_Facing(&plane, 3), 32 << 8);
	plane.GetNthLink(0) = nullptr;
	dock.GetNthLink(0) = nullptr;
	CheckIs("delta6: LandingDir=300 wrapped", Library::Delta4::Landing_Facing(&plane, 3), (300 & 0xFF) << 8);
	CheckIs("delta6: the field without it: 32 times PoseDir", Library::Delta4::Landing_Facing(&other, 5), 2 << 13);
	CCINIClass audio;
	audio.WriteString("AudioVisual", "PoseDir.Field", "96");
	Library::Delta4::Read_Landing_Rules(&audio);
	CheckIs("delta6: PoseDir.Field=96", Library::Delta4::Landing_Facing(&other, 5), 96 << 8);
	plane.GetNthLink(0) = &dock;
	dock.GetNthLink(0) = &plane;
	dock.Type = &oldPad;
	plane.Type = &plain;
	CheckIs("delta6: DefaultToPoseDir=no: gamemd's", Library::Delta4::Landing_Facing(&plane, 3), 3 << 13);
	dock.Type = &pad;
	audio.WriteString("AudioVisual", "AircraftDockingDir.DefaultToPoseDir", "no");
	pad.NumberOfDocks = 1;
	ini.WriteString("D4QPAD2", "Strength", "1");
	BuildingTypeClass & bare = *new BuildingTypeClass("D4QPAD2"); // kept
	bare.NumberOfDocks = 1;
	dock.Type = &bare;
	Library::Delta4::Read_Landing_Rules(&audio);
	CheckIs("delta6: [AudioVisual] DefaultToPoseDir=no: gamemd's", Library::Delta4::Landing_Facing(&plane, 3), 3 << 13);
	Series(Library::Id::Delta5);
	CheckIs("delta5: PoseDir, the key not read", Library::Delta4::Landing_Facing(&plane, 3), 2 << 13);
	pad.NumberOfDocks = 2;
	dock.Type = &pad;
	ini.WriteString("D4QJET", "LandingDir", "64");
	Library::Clear();

	plane.GetNthLink(0) = nullptr;
	dock.GetNthLink(0) = nullptr;
	plane.Type = nullptr;
	other.Type = nullptr;
	dock.Type = nullptr;
	RulesClass::Instance = savedRules;
	Library::Clear();
}

// Wave 4r: the techno's own wakes.
void TestWakes()
{
	UnitTypeClass & boat = *new UnitTypeClass("D4RBOAT"); // kept
	UnitTypeClass & raft = *new UnitTypeClass("D4RRAFT"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D4RPLAIN"); // kept
	AnimTypeClass & stock = *new AnimTypeClass("D4RSTOCK"); // kept
	AnimTypeClass & foam = *new AnimTypeClass("D4RFOAM"); // kept
	AnimTypeClass & churn = *new AnimTypeClass("D4RCHURN"); // kept
	CCINIClass ini;
	ini.WriteString("D4RBOAT", "Wake", "D4RFOAM");
	ini.WriteString("D4RBOAT", "Wake.Sinking", "D4RCHURN");
	ini.WriteString("D4RRAFT", "Wake.Grapple", "none");
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&boat, &raft, &plain}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	FakeUnit unit;
	unit.Type = &boat;
	using namespace Library::Delta4;

	read(Library::Id::Delta3);
	Check("delta3: [General] Wake=", Wake_Of(&unit, &stock, WakeMoving) == &stock);

	read(Library::Id::Delta4);
	Check("delta4: Wake=", Wake_Of(&unit, &stock, WakeMoving) == &foam);
	Check("delta4: Wake.Sinking=", Wake_Of(&unit, &stock, WakeSinking) == &churn);
	Check("delta4: Wake.Grapple= defaults to Wake=", Wake_Of(&unit, &stock, WakeGrapple) == &foam);
	unit.Type = &raft;
	Check("delta4: Wake.Grapple=none", Wake_Of(&unit, &stock, WakeGrapple) == nullptr);
	Check("delta4: Wake= unset: [General]'s", Wake_Of(&unit, &stock, WakeSinking) == &stock);
	unit.Type = &plain;
	Check("delta4: a type without them", Wake_Of(&unit, &stock, WakeMoving) == &stock);
	Promote_Anim(&unit, 2, 1);
	Check("delta4: no promotion animation set: nothing", true);

	unit.Type = nullptr;
	Library::Clear();
}

// Wave 4s: the carryall's pickup voice.
void TestPickupVoice()
{
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("D4SLIFT"); // never deleted
	AircraftTypeClass & lifter = *new AircraftTypeClass("D4SLIFTER"); // kept
	AircraftTypeClass & plane = *new AircraftTypeClass("D4SPLANE"); // kept
	lifter.Carryall = true;
	CCINIClass ini;
	ini.WriteString("D4SLIFTER", "VoicePickup", "D4SLIFT");
	ini.WriteString("D4SPLANE", "VoicePickup", "D4SLIFT");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&lifter, &ini);
		Library::Read_Techno_Type(&plane, &ini);
	};
	HouseTypeClass & country = *new HouseTypeClass("D4SLAND"); // kept
	HouseClass & mine = *new HouseClass; // kept
	mine.Type = &country;
	FakeAircraft carryall;
	carryall.Type = &lifter;
	carryall.Owner = &mine;
	FakeUnit cargo;
	CellClass cell;
	int const move = static_cast<int>(Mission::Move);

	read(Library::Id::Delta3);
	Check("delta3: VoiceMove=", !Library::Delta4::Voice_Pickup(&carryall, move, &cargo));

	read(Library::Id::Delta4);
	Check("delta4: VoicePickup= lifting a vehicle", Library::Delta4::Voice_Pickup(&carryall, move, &cargo));
	Check("delta4: a move to a cell: VoiceMove=", !Library::Delta4::Voice_Pickup(&carryall, move, &cell));
	Check("delta4: an attack-move: VoiceMove=",
		!Library::Delta4::Voice_Pickup(&carryall, static_cast<int>(Mission::AttackMove), &cargo));
	carryall.Type = &plane;
	Check("delta4: not a carryall: VoiceMove=", !Library::Delta4::Voice_Pickup(&carryall, move, &cargo));

	carryall.Type = nullptr;
	carryall.Owner = nullptr;
	AudioController::SystemStarted = savedStarted;
	Library::Clear();
}

// Wave 4t: the superweapon timers' order.
struct Circle
{
	int X;
	int Radius;
	int Red;
};
std::vector<Circle> circles;

void Record_Circle(CoordStruct const & where, ColorStruct const & color, int radius)
{
	circles.push_back(Circle{where.X, radius, color.R});
}

// ShowDesignatorRange= (Phobos 0.4): circles while a super weapon is
// aimed, the player's designators and the enemies' inhibitors (Ares'
// lists, Gamma 6 and 7).
void TestDesignatorRanges()
{
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("D4RNUKE"); // kept
	SuperWeaponTypeClass & quiet = *new SuperWeaponTypeClass("D4RQUIET"); // kept
	UnitTypeClass & beaconType = *new UnitTypeClass("D4RBEACON"); // kept
	UnitTypeClass & jammerType = *new UnitTypeClass("D4RJAMMER"); // kept
	beaconType.Sight = 5;
	jammerType.Sight = 6;
	CCINIClass ini;
	for (char const * id : {"D4RNUKE", "D4RQUIET"}) {
		ini.WriteString(id, "SW.Designators", "D4RBEACON");
		ini.WriteString(id, "SW.Inhibitors", "D4RJAMMER");
	}
	ini.WriteString("D4RQUIET", "ShowDesignatorRange", "no");
	ini.WriteString("D4RBEACON", "DesignatorRange", "7");
	HouseTypeClass & country = *new HouseTypeClass("D4RLAND"); // kept
	auto ours = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	ours->Type = theirs->Type = &country;
	ours->ArrayIndex = 0;
	theirs->ArrayIndex = 1;
	ours->Color = ColorStruct{10, 0, 0};
	theirs->Color = ColorStruct{20, 0, 0};
	auto make = [](FakeUnit & unit, UnitTypeClass & type, HouseClass * house, int x) {
		unit.Type = &type;
		unit.Owner = house;
		Place(unit, x, 1000);
	};
	FakeUnit beacon;
	Looking jammer;
	FakeUnit ownJammer;
	FakeUnit theirBeacon;
	make(beacon, beaconType, ours.get(), 1000);
	make(jammer, jammerType, theirs.get(), 3000);
	make(ownJammer, jammerType, ours.get(), 5000);
	make(theirBeacon, beaconType, theirs.get(), 7000);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = ours.get();
	int const savedIndex = DisplayClass::Instance.CurrentSWTypeIndex;
	unsigned const savedFlags = MapClass::InvalidCell.AltFlags;
	MapClass::InvalidCell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	auto const real = Library::Delta4::Range_Circle;
	Library::Delta4::Range_Circle = &Record_Circle;
	auto read = [&](std::initializer_list<Library::Id> ids) {
		Library::Clear();
		for (Library::Id id : ids) {
			Library::Select(id);
		}
		Library::Read_Techno_Type(&beaconType, &ini);
		Library::Read_Techno_Type(&jammerType, &ini);
		Library::Read_Super_Weapon_Type(&nuke, &ini);
		Library::Read_Super_Weapon_Type(&quiet, &ini);
		Library::Read_General(&ini);
		circles.clear();
	};

	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowDesignatorRange", "yes");
	DisplayClass::Instance.CurrentSWTypeIndex = nuke.ArrayIndex;
	read({Library::Id::Gamma7, Library::Id::Delta3});
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta3: no circles", circles.empty());

	read({Library::Id::Gamma7, Library::Id::Delta4});
	Check("delta4: the player's choice read", Library::Delta4::Designator_Range_Shown());
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4: the player's designator (DesignatorRange=7) and the enemy's inhibitor (Sight=6)",
		circles.size() == 2 && circles[0].X == 1000 && circles[0].Radius == 7 && circles[0].Red == 10
		&& circles[1].X == 3000 && circles[1].Radius == 6 && circles[1].Red == 20);
	circles.clear();
	jammer.Look = 5;
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4: an inhibitor the player cannot see: none", circles.size() == 1 && circles[0].X == 1000);
	jammer.Look = 0;
	circles.clear();
	MapClass::InvalidCell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4: an inhibitor under the shroud: none", circles.size() == 1 && circles[0].X == 1000);
	MapClass::InvalidCell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	circles.clear();
	DisplayClass::Instance.CurrentSWTypeIndex = quiet.ArrayIndex;
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4: the weapon's ShowDesignatorRange=no: none", circles.empty());
	DisplayClass::Instance.CurrentSWTypeIndex = -1;
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4: no weapon aimed: none", circles.empty());
	DisplayClass::Instance.CurrentSWTypeIndex = nuke.ArrayIndex;
	read({Library::Id::Delta4});
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4 without Ares' lists: none", circles.empty());

	ini.WriteString("AudioVisual", "ShowDesignatorRange", "no");
	read({Library::Id::Gamma7, Library::Id::Delta4});
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4 [AudioVisual] ShowDesignatorRange=no: none", circles.empty());
	ini.WriteString("AudioVisual", "ShowDesignatorRange", "yes");
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowDesignatorRange", "no");
	read({Library::Id::Gamma7, Library::Id::Delta4});
	Library::Delta4::Draw_Designator_Ranges();
	Check("delta4 RA2MD.INI ShowDesignatorRange=no: none", circles.empty()
		&& !Library::Delta4::Designator_Range_Shown());

	Library::Delta4::Range_Circle = real;
	Library::Clear();
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowDesignatorRange", "");
	MapClass::InvalidCell.AltFlags = savedFlags;
	DisplayClass::Instance.CurrentSWTypeIndex = savedIndex;
	HouseClass::CurrentPlayer = savedPlayer;
	for (FakeUnit * unit : std::initializer_list<FakeUnit *>{&beacon, &jammer, &ownJammer, &theirBeacon}) {
		unit->Owner = nullptr;
		unit->IsAlive = false;
	}
}

int saves = 0;

void Count_Save()
{
	++saves;
}

// Save Variables and SaveVariablesOnScenarioEnd= (Phobos 0.4).
void TestVariables()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	char savedName[sizeof(scenario.FileName)];
	std::memcpy(savedName, scenario.FileName, sizeof(savedName));
	ScenarioVariable const savedLocal0 = scenario.LocalVariables[0];
	ScenarioVariable const savedLocal3 = scenario.LocalVariables[3];
	ScenarioVariable const savedGlobal1 = scenario.GlobalVariables[1];
	std::strcpy(scenario.FileName, "d4Vars.map");
	std::strcpy(scenario.LocalVariables[0].Name, "Alpha");
	scenario.LocalVariables[0].Value = true;
	std::strcpy(scenario.LocalVariables[3].Name, "Beta");
	scenario.LocalVariables[3].Value = false;
	std::strcpy(scenario.GlobalVariables[1].Name, "Gamma");
	scenario.GlobalVariables[1].Value = true;

	char section[0x40];
	Library::Delta4::Variables_Section(section, sizeof(section));
	Check("variables: the section is the file name in capitals", std::strcmp(section, "D4VARS.MAP") == 0);
	CCINIClass locals;
	locals.WriteString("OTHER.MAP", "Kept", "1");
	locals.WriteString("D4VARS.MAP", "Old", "1");
	Library::Delta4::Fill_Variables(&locals, true);
	Check("variables: the named locals, 1 and 0", locals.ReadInteger("D4VARS.MAP", "Alpha", -1) == 1
		&& locals.ReadInteger("D4VARS.MAP", "Beta", -1) == 0 && locals.ReadInteger("D4VARS.MAP", "Gamma", -1) == -1);
	Check("variables: other sections and keys kept", locals.ReadInteger("OTHER.MAP", "Kept", -1) == 1
		&& locals.ReadInteger("D4VARS.MAP", "Old", -1) == 1);
	CCINIClass globals;
	Library::Delta4::Fill_Variables(&globals, false);
	Check("variables: the named globals", globals.ReadInteger("D4VARS.MAP", "Gamma", -1) == 1
		&& globals.ReadInteger("D4VARS.MAP", "Alpha", -1) == -1);
	// Delta 3's numbers, and a local past gamemd's 100 that [VariableNames]
	// names.
	Series(Library::Id::Delta4);
	CCINIClass map;
	map.WriteString("VariableNames", "3", "Beta,7");
	map.WriteString("VariableNames", "150", "Extra,42");
	Library::Delta3::Read_Variable_Names(&map, false);
	CCINIClass numbers;
	Library::Delta4::Fill_Variables(&numbers, true);
	Check("variables: Delta 3's numbers and names past gamemd's", numbers.ReadInteger("D4VARS.MAP", "Beta", -1) == 7
		&& numbers.ReadInteger("D4VARS.MAP", "Extra", -1) == 42 && numbers.ReadInteger("D4VARS.MAP", "Alpha", -1) == 1);
	Library::Clear();

	auto const real = Library::Delta4::Variables_Saver;
	Library::Delta4::Variables_Saver = &Count_Save;
	CCINIClass ini;
	ini.WriteString("General", "SaveVariablesOnScenarioEnd", "yes");
	Series(Library::Id::Delta3);
	Library::Read_General(&ini);
	Library::Delta4::Scenario_Ended();
	Check("delta3: nothing saved at the end", saves == 0);
	Series(Library::Id::Delta4);
	Library::Delta4::Scenario_Ended();
	Check("delta4 without the key: nothing saved at the end", saves == 0);
	Library::Read_General(&ini);
	Library::Delta4::Scenario_Ended();
	Check("delta4 SaveVariablesOnScenarioEnd=yes: saved at the end", saves == 1);

	Library::Delta4::Variables_Saver = real;
	Library::Clear();
	saves = 0;
	std::memcpy(scenario.FileName, savedName, sizeof(savedName));
	scenario.LocalVariables[0] = savedLocal0;
	scenario.LocalVariables[3] = savedLocal3;
	scenario.GlobalVariables[1] = savedGlobal1;
}

// TabIndex= (Phobos 0.4): a super weapon's cameo on another tab.
void TestSuperTab()
{
	SuperWeaponTypeClass & left = *new SuperWeaponTypeClass("D4TABLEFT"); // kept
	SuperWeaponTypeClass & odd = *new SuperWeaponTypeClass("D4TABODD"); // kept
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("D4TABPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D4TABLEFT", "TabIndex", "3");
	ini.WriteString("D4TABODD", "TabIndex", "7");
	auto read = [&](Library::Id id) {
		Series(id);
		for (SuperWeaponTypeClass * type : {&left, &odd, &plain}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	read(Library::Id::Delta3);
	CheckIs("delta3: the arsenal", SidebarClass::GetObjectTabIdx(AbstractType::Special, left.ArrayIndex, 0), 1);
	read(Library::Id::Delta4);
	CheckIs("delta4 TabIndex=3: vehicles", SidebarClass::GetObjectTabIdx(AbstractType::Special, left.ArrayIndex, 0), 3);
	CheckIs("delta4: the super itself too", SidebarClass::GetObjectTabIdx(AbstractType::Super, left.ArrayIndex, 0), 3);
	CheckIs("delta4 TabIndex=7: the arsenal", SidebarClass::GetObjectTabIdx(AbstractType::Special, odd.ArrayIndex, 0), 1);
	CheckIs("delta4 no key: the arsenal", SidebarClass::GetObjectTabIdx(AbstractType::SuperWeaponType, plain.ArrayIndex, 0), 1);
	CheckIs("delta4: an index past the weapons", Library::Delta4::Super_Tab(SuperWeaponTypeClass::Array.Count), 1);
	Library::Clear();
}

void TestTimerOrder()
{
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("D4TPLAIN"); // kept
	SuperWeaponTypeClass & high = *new SuperWeaponTypeClass("D4THIGH"); // kept
	SuperWeaponTypeClass & low = *new SuperWeaponTypeClass("D4TLOW"); // kept
	CCINIClass ini;
	ini.WriteString("D4THIGH", "ShowTimer.Priority", "5");
	ini.WriteString("D4TLOW", "ShowTimer.Priority", "-1");
	auto read = [&](Library::Id id) {
		Series(id);
		for (SuperWeaponTypeClass * type : {&plain, &high, &low}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	SuperClass first{};
	first.Type = &plain;
	SuperClass second{};
	second.Type = &high;
	SuperClass third{};
	third.Type = &low;
	SuperClass fourth{};
	fourth.Type = &plain;
	DynamicVectorClass<SuperClass *> & list = SuperClass::ShowTimers;
	int const saved = list.Count;
	auto fill = [&]() {
		list.Count = saved;
		for (SuperClass * super : {&first, &second, &third, &fourth}) {
			list.AddItem(super);
		}
	};
	auto at = [&](int index) { return list.Items[saved + index]; };

	read(Library::Id::Delta3);
	fill();
	Library::Delta4::Sort_Timers();
	Check("delta3: gamemd's order", at(0) == &first && at(1) == &second && at(2) == &third && at(3) == &fourth);

	read(Library::Id::Delta4);
	fill();
	Library::Delta4::Sort_Timers();
	Check("delta4: ShowTimer.Priority= highest at the bottom line, ascending from the top, ties in order",
		at(0) == &second && at(1) == &first && at(2) == &fourth && at(3) == &third);

	list.Count = saved;
	Library::Clear();
}

// Wave 4u: buildings considered as vehicles.
void TestConsideredVehicle()
{
	BuildingTypeClass & post = *new BuildingTypeClass("D4UPOST"); // kept
	BuildingTypeClass & pack = *new BuildingTypeClass("D4UPACK"); // kept
	BuildingTypeClass & plainPack = *new BuildingTypeClass("D4UPLAINPACK"); // kept
	UnitTypeClass & mcv = *new UnitTypeClass("D4UMCV"); // kept
	for (BuildingTypeClass * type : {&post, &pack, &plainPack}) {
		type->Shape = static_cast<decltype(type->Shape)>(0);
	}
	pack.UndeploysInto = &mcv;
	plainPack.UndeploysInto = &mcv;
	CCINIClass ini;
	ini.WriteString("D4UPOST", "ConsideredVehicle", "yes");
	ini.WriteString("D4UPACK", "ConsideredVehicle", "no");
	auto read = [&](Library::Id id) {
		Series(id);
		for (BuildingTypeClass * type : {&post, &pack, &plainPack}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	Check("gamemd: a 1x1 building that undeploys is a vehicle", plainPack.IsVehicle());

	read(Library::Id::Delta3);
	Check("delta3: gamemd's", !post.IsVehicle() && pack.IsVehicle());
	Check("delta3: the EVA", !Library::Delta4::Quiet_Capture(&pack));

	read(Library::Id::Delta4);
	Check("delta4: ConsideredVehicle=yes", post.IsVehicle());
	Check("delta4: ConsideredVehicle=no", !pack.IsVehicle());
	Check("delta4: unset: gamemd's", plainPack.IsVehicle());
	Check("delta4: a vehicle building captured quietly", Library::Delta4::Quiet_Capture(&post)
		&& !Library::Delta4::Quiet_Capture(&pack));
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 1;
	Check("delta4: the map placing", Library::Delta4::Map_Placing());
	Unsorted::ScenarioInit = 0;
	Check("delta4: not in the game", !Library::Delta4::Map_Placing());
	Unsorted::ScenarioInit = savedInit;

	pack.UndeploysInto = nullptr;
	plainPack.UndeploysInto = nullptr;
	Library::Clear();
}

// Delta 6 (Phobos 0.5): AirstrikeTargets= (buildings) and a non-building's
// AllowAirstrike= (yes), asked whichever slot the weapon is in.
void TestAirstrikeTargets()
{
	BuildingTypeClass & bunker = *new BuildingTypeClass("D6ASBUNKER"); // kept
	BuildingTypeClass & mill = *new BuildingTypeClass("D6ASMILL"); // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("D6ASLAB"); // kept
	bunker.CanC4 = true;
	mill.CanC4 = true;
	mill.ResourceDestination = true;
	mill.ResourceGatherer = true;
	lab.CanC4 = false;
	UnitTypeClass & tankType = *new UnitTypeClass("D6ASTANK"); // kept
	UnitTypeClass & mcvType = *new UnitTypeClass("D6ASMCV"); // kept
	InfantryTypeClass & soldierType = *new InfantryTypeClass("D6ASGI"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D6ASPLAIN"); // kept
	WarheadTypeClass & wide = *new WarheadTypeClass("D6ASWIDE"); // kept
	WarheadTypeClass & shell = *new WarheadTypeClass("D6ASSHELL"); // kept
	plain.Airstrike = true;
	wide.Airstrike = true;
	CCINIClass ini;
	ini.WriteString("D6ASWIDE", "AirstrikeTargets", "infantry,units");
	ini.WriteString("D6ASSHELL", "AirstrikeTargets", "none");
	ini.WriteString("D6ASMCV", "AllowAirstrike", "no");
	FakeBuilding hut;
	hut.Type = &bunker;
	FakeBuilding refinery;
	refinery.Type = &mill;
	FakeBuilding tower;
	tower.Type = &lab;
	FakeUnit tank;
	tank.Type = &tankType;
	FakeUnit mcv;
	mcv.Type = &mcvType;
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	FakeObject cell;
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&bunker, &mill, &lab, &tankType, &mcvType,
				 &soldierType}) {
			Library::Read_Techno_Type(type, &ini);
		}
		for (WarheadTypeClass * warhead : {&plain, &wide, &shell}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	using Library::Delta6::Airstrike_Allowed;
	using Library::Delta6::Airstrike_Cursor;
	using Library::Delta6::Airstrike_Weapon;

	read(Library::Id::Delta5);
	Check("delta5: no choice, no cursor (gamemd's)", Airstrike_Weapon(&plain, &hut) == -1
		&& Airstrike_Cursor(&plain, &hut) == -1);
	Check("delta5: any target allowed", Airstrike_Allowed(&plain, &tower) && Airstrike_Allowed(&wide, &hut)
		&& Airstrike_Allowed(&plain, &tank));

	read(Library::Id::Delta6);
	Check("delta6, buildings: a CanC4 building", Airstrike_Weapon(&plain, &hut) == 1 && Airstrike_Allowed(&plain, &hut)
		&& Airstrike_Cursor(&plain, &hut) == 1);
	Check("delta6, buildings: a refinery eligible, not picked", Airstrike_Allowed(&plain, &refinery)
		&& Airstrike_Weapon(&plain, &refinery) == 0);
	Check("delta6, buildings: not CanC4", !Airstrike_Allowed(&plain, &tower) && Airstrike_Weapon(&plain, &tower) == 0
		&& Airstrike_Cursor(&plain, &tower) == 0);
	Check("delta6, buildings: a tank and a soldier refused", !Airstrike_Allowed(&plain, &tank)
		&& !Airstrike_Allowed(&plain, &soldier) && Airstrike_Weapon(&plain, &tank) == 0);
	Check("delta6, infantry,units: a tank and a soldier", Airstrike_Allowed(&wide, &tank)
		&& Airstrike_Allowed(&wide, &soldier) && Airstrike_Weapon(&wide, &tank) == 1 && Airstrike_Cursor(&wide, &soldier) == 1);
	Check("delta6, infantry,units: not a building", !Airstrike_Allowed(&wide, &hut) && Airstrike_Weapon(&wide, &hut) == 0);
	Check("delta6: AllowAirstrike=no on a unit type", !Airstrike_Allowed(&wide, &mcv) && Airstrike_Weapon(&wide, &mcv) == 0);
	shell.Airstrike = true;
	Check("delta6: none, refused", !Airstrike_Allowed(&shell, &hut) && !Airstrike_Allowed(&shell, &tank));
	shell.Airstrike = false;
	Check("delta6: not an airstrike warhead, not asked", Airstrike_Allowed(&shell, &hut));
	Check("delta6: not a techno, not asked", Airstrike_Allowed(&plain, &cell) && Airstrike_Weapon(&plain, &cell) == 0
		&& Airstrike_Cursor(&plain, &cell) == 0);
	bunker.InvisibleInGame = true;
	Check("delta6: an InvisibleInGame building, no cursor", Airstrike_Cursor(&plain, &hut) == 0
		&& Airstrike_Allowed(&plain, &hut));
	bunker.InvisibleInGame = false;
	Library::Clear();
	Check("cleared: gamemd's", Airstrike_Weapon(&plain, &hut) == -1 && Airstrike_Allowed(&plain, &tower));
	for (FakeBuilding * building : {&hut, &refinery, &tower}) {
		building->Type = nullptr;
	}
}

// Wave 4aa: AllowAirstrike= and the spy's superweapons.
void TestAirstrikeAndSpy()
{
	BuildingTypeClass & bunker = *new BuildingTypeClass("D4AABUNKER"); // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("D4AAHUT"); // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("D4AALAB"); // kept
	bunker.CanC4 = false;
	hut.CanC4 = true;
	lab.CanC4 = true;
	SuperWeaponTypeClass & flare = *new SuperWeaponTypeClass("D4AAFLARE"); // kept
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("D4AASTORM"); // kept
	CCINIClass ini;
	ini.WriteString("D4AABUNKER", "AllowAirstrike", "yes");
	ini.WriteString("D4AAHUT", "AllowAirstrike", "no");
	ini.WriteString("D4AALAB", "SpyEffect.Custom", "yes");
	ini.WriteString("D4AALAB", "SpyEffect.VictimSuperWeapon", "D4AAFLARE");
	ini.WriteString("D4AALAB", "SpyEffect.InfiltratorSuperWeapon", "D4AASTORM");
	HouseTypeClass & first = *new HouseTypeClass("D4AAONE"); // kept
	HouseTypeClass & second = *new HouseTypeClass("D4AATWO"); // kept
	auto victim = std::make_unique<HouseClass>();
	auto spy = std::make_unique<HouseClass>();
	victim->Type = &first;
	spy->Type = &second;
	SuperClass victimFlare{};
	victimFlare.Type = &flare;
	victimFlare.Owner = victim.get();
	SuperClass spyStorm{};
	spyStorm.Type = &storm;
	spyStorm.Owner = spy.get();
	victim->Supers.AddItem(&victimFlare);
	spy->Supers.AddItem(&spyStorm);
	FakeBuilding target;
	target.Type = &lab;
	target.Owner = victim.get();
	target.Location = CoordStruct{12 * 256 + 128, 4 * 256 + 128, 0};
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Record_Launch;
	auto read = [&](Library::Id id) {
		Series(id);
		for (BuildingTypeClass * type : {&bunker, &hut, &lab}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	using Library::Delta4::Allows_Airstrike;

	read(Library::Id::Delta3);
	Check("delta3: CanC4=", !Allows_Airstrike(&bunker) && Allows_Airstrike(&hut));
	launched.clear();
	Library::Delta4::Spy_Supers(&target, spy.get());
	Check("delta3: no spy weapons", launched.empty());

	read(Library::Id::Delta4);
	Check("delta4: AllowAirstrike=yes on CanC4=no", Allows_Airstrike(&bunker));
	Check("delta4: AllowAirstrike=no on CanC4=yes", !Allows_Airstrike(&hut));
	Check("delta4: unset: CanC4=", Allows_Airstrike(&lab) && &Allows_Airstrike(&lab) == &lab.CanC4);
	launched.clear();
	Library::Delta4::Spy_Supers(&target, spy.get());
	Check("delta4: the victim's and the spy's weapons", launched.size() == 2 && launched[0] == &victimFlare
		&& launched[1] == &spyStorm);
	ini.WriteString("D4AALAB", "SpyEffect.Custom", "no");
	read(Library::Id::Delta4);
	launched.clear();
	Library::Delta4::Spy_Supers(&target, spy.get());
	Check("delta4: SpyEffect.Custom=no: none", launched.empty());

	// SpySat=yes on an upgrade.
	BuildingTypeClass & dish = *new BuildingTypeClass("D4ABDISH"); // kept
	dish.SpySat = true;
	FakeBuilding base;
	base.Type = &hut;
	Check("delta4: no upgrade, no satellite", !Library::Delta4::Upgrade_SpySat(&base));
	base.Upgrades[1] = &dish;
	Check("delta4: a SpySat=yes upgrade", Library::Delta4::Upgrade_SpySat(&base));
	read(Library::Id::Delta3);
	Check("delta3: not counted", !Library::Delta4::Upgrade_SpySat(&base));
	base.Upgrades[1] = nullptr;
	base.Type = nullptr;

	Library::Delta3::Super_Launch = realLaunch;
	victim->Supers.Clear();
	spy->Supers.Clear();
	target.Type = nullptr;
	target.Owner = nullptr;
	Library::Clear();
}

// Wave 4v: the simple deployer's ammo.
void TestDeployAmmo()
{
	UnitTypeClass & gun = *new UnitTypeClass("D4VGUN"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D4VPLAIN"); // kept
	gun.IsSimpleDeployer = true;
	gun.Ammo = 5;
	gun.ManualReload = true;
	plain.IsSimpleDeployer = true;
	plain.Ammo = 5;
	CCINIClass ini;
	ini.WriteString("D4VGUN", "Ammo.DeployUnlockMinimumAmount", "2");
	ini.WriteString("D4VGUN", "Ammo.AutoDeployMaximumAmount", "0");
	ini.WriteString("D4VGUN", "Ammo.AddOnDeploy", "-2");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&gun, &ini);
		Library::Read_Techno_Type(&plain, &ini);
	};
	FakeUnit unit;
	unit.Type = &gun;
	FakeBuilding bunker;
	using namespace Library::Delta4;

	read(Library::Id::Delta3);
	unit.Ammo = 1;
	Check("delta3: no lock", !Deploy_Locked(&unit));
	Deploy_Ammo(&unit);
	CheckIs("delta3: no ammo on deploy", unit.Ammo, 1);

	read(Library::Id::Delta4);
	Check("delta4: Ammo.DeployUnlockMinimumAmount=2 locks at 1", Deploy_Locked(&unit));
	unit.Ammo = 2;
	Check("delta4: and unlocks at 2", !Deploy_Locked(&unit));
	unit.Ammo = 1;
	unit.BunkerLinkedItem = &bunker;
	Check("delta4: not in a tank bunker", !Deploy_Locked(&unit));
	unit.BunkerLinkedItem = nullptr;
	unit.Ammo = 3;
	Deploy_Ammo(&unit);
	CheckIs("delta4: Ammo.AddOnDeploy=-2", unit.Ammo, 1);
	Deploy_Ammo(&unit);
	CheckIs("delta4: not below 0", unit.Ammo, 0);
	unit.Deployed = true;
	unit.QueuedMission = Mission::None;
	Auto_Deploy(&unit);
	Check("delta4: a deployed one stays", unit.QueuedMission != Mission::Unload);
	unit.Deployed = false;
	unit.Ammo = 4;
	Auto_Deploy(&unit);
	Check("delta4: Ammo.AutoDeployMaximumAmount=0: not with ammo", unit.QueuedMission != Mission::Unload);
	unit.Type = &plain;
	unit.Ammo = 0;
	Check("delta4: a type without them", !Deploy_Locked(&unit));

	// ReloadInTransport=.
	InfantryTypeClass & rifle = *new InfantryTypeClass("D4VRIFLE"); // kept
	rifle.Ammo = 3;
	rifle.Reload = 10;
	ini.WriteString("D4VRIFLE", "ReloadInTransport", "yes");
	Library::Read_Techno_Type(&rifle, &ini);
	FakeInfantry rider;
	rider.Type = &rifle;
	rider.Ammo = 0;
	rider.ReloadTimer.StartTime = Unsorted::CurrentFrame;
	rider.ReloadTimer.TimeLeft = 0;
	unit.Passengers.FirstPassenger = &rider;
	Reload_Passengers(&unit);
	CheckIs("delta4: ReloadInTransport=yes: a round", rider.Ammo, 1);
	Reload_Passengers(&unit);
	CheckIs("delta4: then the Reload= timer", rider.Ammo, 1);
	unit.Passengers.FirstPassenger = nullptr;
	rider.Type = nullptr;

	unit.Type = nullptr;
	Library::Clear();
}

// Wave 4x: trigger events 601, 602, 604 and 605.
void TestEvents()
{
	HouseTypeClass & first = *new HouseTypeClass("D4XFIRST"); // kept
	HouseTypeClass & second = *new HouseTypeClass("D4XSECOND"); // kept
	first.ArrayIndex = 0;
	second.ArrayIndex = 1;
	HouseClass & one = *new HouseClass; // kept
	HouseClass & two = *new HouseClass; // kept
	one.Type = &first;
	two.Type = &second;
	one.ArrayIndex = 0;
	two.ArrayIndex = 1;
	HouseClass * houses[2] = {&one, &two};
	LentArray<HouseClass *> lentHouses(HouseClass::Array, houses, 2);
	UnitTypeClass & tank = *new UnitTypeClass("D4XTANK"); // kept
	UnitTypeClass & jeep = *new UnitTypeClass("D4XJEEP"); // kept
	UnitTypeClass * unitTypes[2] = {&tank, &jeep};
	LentArray<UnitTypeClass *> lentTypes(UnitTypeClass::Array, unitTypes, 2);
	FakeUnit a;
	a.Type = &tank;
	a.Owner = &one;
	TechnoClass * listed[1] = {&a};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, listed, 1);
	CCINIClass ini;
	ini.WriteString("AITargetTypes", "3", "D4XJEEP,D4XTANK");
	TEventClass & event = *new TEventClass; // kept
	bool persistent = false;
	using namespace Library::Delta4;

	Series(Library::Id::Delta3);
	event.EventKind = 601;
	CheckIs("delta3: not its event", Event_Occured(&event, 8, &one, nullptr, &persistent), -1);
	CheckIs("delta3: no attach", static_cast<int>(Event_Attach(604)), 0);

	Series(Library::Id::Delta4);
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &ini;
	Library::Delta3::Read_Script_Rules(&ini);
	CCINIClass::INI_Rules = savedRules;
	CheckIs("delta4: 604 on a cell or object", static_cast<int>(Event_Attach(604)), 3);
	std::strcpy(event.String, "D4XTANK");
	event.Value = 0;
	CheckIs("delta4: 601: house 0 owns a tank", Event_Occured(&event, 8, &two, nullptr, &persistent), 1);
	event.Value = 1;
	CheckIs("delta4: 601: house 1 owns none", Event_Occured(&event, 8, &one, nullptr, &persistent), 0);
	event.EventKind = 602;
	CheckIs("delta4: 602: house 1 owns none", Event_Occured(&event, 8, &one, nullptr, &persistent), 1);

	event.EventKind = 604;
	event.Value = -1;
	CheckIs("delta4: 604: a tank enters", Event_Occured(&event, 1, &two, &a, &persistent), 1);
	CheckIs("delta4: 604: not another raise", Event_Occured(&event, 8, &two, &a, &persistent), 0);
	event.Value = 1;
	CheckIs("delta4: 604: not house 1's", Event_Occured(&event, 1, &two, &a, &persistent), 0);
	event.Value = -2;
	CheckIs("delta4: 604: the trigger owner's", Event_Occured(&event, 1, &one, &a, &persistent), 1);
	CheckIs("delta4: 604: not another owner's", Event_Occured(&event, 1, &two, &a, &persistent), 0);
	std::strcpy(event.String, "D4XJEEP");
	event.Value = -1;
	CheckIs("delta4: 604: not a jeep", Event_Occured(&event, 1, &one, &a, &persistent), 0);
	event.EventKind = 605;
	std::strcpy(event.String, "3");
	CheckIs("delta4: 605: in [AITargetTypes] 3", Event_Occured(&event, 1, &one, &a, &persistent), 1);
	std::strcpy(event.String, "4");
	CheckIs("delta4: 605: not in a missing list", Event_Occured(&event, 1, &one, &a, &persistent), 0);

	a.Type = nullptr;
	a.Owner = nullptr;
	Library::Clear();
}

// Wave 4z: SW.Next= and Detonate.AtFirer= with no firer.
std::vector<SuperClass *> chained;

void Chain_Launch(SuperClass * super, CellStruct const & cell, bool)
{
	chained.push_back(super);
	Library::Delta4::Super_Launched(super, cell); // as SuperClass::Launch's hook
}

void TestSuperChain()
{
	SuperWeaponTypeClass & first = *new SuperWeaponTypeClass("D4ZSWA"); // kept
	SuperWeaponTypeClass & second = *new SuperWeaponTypeClass("D4ZSWB"); // kept
	SuperWeaponTypeClass & third = *new SuperWeaponTypeClass("D4ZSWC"); // kept
	SuperWeaponTypeClass & blast = *new SuperWeaponTypeClass("D4ZSWD"); // kept
	first.ArrayIndex = 0;
	second.ArrayIndex = 1;
	third.ArrayIndex = 2;
	blast.ArrayIndex = 3;
	HouseTypeClass & country = *new HouseTypeClass("D4ZLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	SuperClass a{};
	SuperClass b{};
	SuperClass c{};
	SuperClass d{};
	SuperClass * const supers[4] = {&a, &b, &c, &d};
	SuperWeaponTypeClass * const types[4] = {&first, &second, &third, &blast};
	for (int i = 0; i < 4; ++i) {
		supers[i]->Type = types[i];
		supers[i]->Owner = house.get();
		supers[i]->IsPresent = i != 2;
		house->Supers.AddItem(supers[i]);
	}
	CCINIClass ini;
	ini.WriteString("D4ZSWA", "SW.Next", "D4ZSWB, D4ZSWC, D4ZNONE");
	ini.WriteString("D4ZSWB", "SW.Next", "D4ZSWA");
	ini.WriteString("D4ZSWD", "Detonate.Warhead", "D4ZWH");
	ini.WriteString("D4ZSWD", "Detonate.AtFirer", "yes");
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Chain_Launch;
	auto choose = [&](Library::Id delta) {
		Library::Clear();
		Library::Select(Library::Id::Gamma1);
		Library::Select(delta);
		for (SuperWeaponTypeClass * const type : types) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	CellStruct const cell{6, 9};

	choose(Library::Id::Delta3);
	chained.clear();
	Library::Delta4::Super_Launched(&a, cell);
	Check("delta3: no SW.Next", chained.empty());

	choose(Library::Id::Delta4);
	chained.clear();
	Library::Delta4::Super_Launched(&a, cell);
	Check("delta4: SW.Next: the one the house has; the chain back to the first stops",
		chained.size() == 1 && chained[0] == &b);
	ini.WriteString("D4ZSWA", "SW.Next.RealLaunch", "no");
	choose(Library::Id::Delta4);
	chained.clear();
	Library::Delta4::Super_Launched(&a, cell);
	Check("delta4: RealLaunch=no: the one it lacks too", chained.size() == 2 && chained[0] == &b && chained[1] == &c);
	ini.WriteString("D4ZSWA", "SW.Next.RandomWeights", "0, 1");
	choose(Library::Id::Delta4);
	chained.clear();
	Library::Delta4::Super_Launched(&a, cell);
	Check("delta4: one roll by the weights", chained.size() == 1 && chained[0] == &c);
	ini.WriteString("D4ZSWA", "SW.Next.RollChances", "0%");
	choose(Library::Id::Delta4);
	chained.clear();
	Library::Delta4::Super_Launched(&a, cell);
	Check("delta4: a roll that fails: none", chained.empty());
	chained.clear();
	Library::Delta4::Super_Launched(&d, cell);
	Check("delta4: Detonate.AtFirer= with no firer: nothing", chained.empty());

	Library::Delta3::Super_Launch = realLaunch;
	house->Supers.Clear();
	Library::Clear();
}

// Wave 4ac: BuildLimitGroup.*=.
void TestBuildLimitGroup()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4ACTANK"); // kept
	UnitTypeClass & light = *new UnitTypeClass("D4ACLIGHT"); // kept
	UnitTypeClass & heavy = *new UnitTypeClass("D4ACHEAVY"); // kept
	BuildingTypeClass & depot = *new BuildingTypeClass("D4ACDEPOT"); // kept
	tank.ArrayIndex = 0;
	light.ArrayIndex = 1;
	heavy.ArrayIndex = 2;
	depot.ArrayIndex = 0;
	TechnoTypeClass * listed[4] = {&tank, &light, &heavy, &depot};
	LentArray<TechnoTypeClass *> lentTypes(TechnoTypeClass::Array, listed, 4);
	CCINIClass ini;
	ini.WriteString("D4ACTANK", "BuildLimitGroup.Types", "D4ACLIGHT, D4ACHEAVY");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.Nums", "4");
	ini.WriteString("D4ACHEAVY", "BuildLimitGroup.Factor", "2");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ExtraLimit.Types", "D4ACDEPOT");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ExtraLimit.Nums", "1");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ExtraLimit.MaxCount", "2");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ExtraLimit.MaxNum", "6");
	HouseTypeClass & country = *new HouseTypeClass("D4ACLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	auto read = [&](Library::Id id) {
		Series(id);
		for (TechnoTypeClass * type : listed) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	using Library::Delta4::Group_Limit_Reached;

	house->OwnedUnitTypes.Increment(1);
	house->OwnedUnitTypes.Increment(2); // 1 + 2 = 3
	read(Library::Id::Delta3);
	Check("delta3: no group", !Group_Limit_Reached(house.get(), &tank, false));
	read(Library::Id::Delta4);
	Check("delta4: 3 of 4: buildable", !Group_Limit_Reached(house.get(), &tank, false));
	house->OwnedUnitTypes.Increment(1); // 4
	Check("delta4: the sum reaches 4", Group_Limit_Reached(house.get(), &tank, false));
	house->OwnedBuildingTypes.Increment(0);
	Check("delta4: a depot: 5 allowed", !Group_Limit_Reached(house.get(), &tank, false));
	house->OwnedBuildingTypes.Increment(0);
	house->OwnedBuildingTypes.Increment(0);
	house->OwnedUnitTypes.Increment(2); // 6
	Check("delta4: depots past MaxCount=2: 6 reached", Group_Limit_Reached(house.get(), &tank, false));
	Check("delta4: the group's types themselves unlimited", !Group_Limit_Reached(house.get(), &light, false));

	// A number per type: all (default) or any.
	ini.WriteString("D4ACTANK", "BuildLimitGroup.Nums", "2, 10");
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ExtraLimit.Types", "");
	read(Library::Id::Delta4);
	Check("delta4: per type: not all reached", !Group_Limit_Reached(house.get(), &tank, false));
	ini.WriteString("D4ACTANK", "BuildLimitGroup.ContentIfAnyMatch", "yes");
	read(Library::Id::Delta4);
	Check("delta4: per type: any reached", Group_Limit_Reached(house.get(), &tank, false));

	house->OwnedUnitTypes.Clear();
	house->OwnedBuildingTypes.Clear();
	Library::Clear();
}

// Wave 4ad: the skirmish AI's last legs and MCV gathering.
struct CountingHouse : HouseClass
{
	int Sales = 0;
	int Hunts = 0;
	long OPENYR_SYSTEM_CALL Fire_Sale() override
	{
		++Sales;
		return 0;
	}
	long OPENYR_SYSTEM_CALL All_To_Hunt() override
	{
		++Hunts;
		return 0;
	}
};

void TestSkirmish()
{
	HouseTypeClass & country = *new HouseTypeClass("D4ADLAND"); // kept
	auto house = std::make_unique<CountingHouse>();
	house->Type = &country;
	house->ArrayIndex = 3;
	CCINIClass ini;
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
	};
	int const savedFrame = Unsorted::CurrentFrame;

	read(Library::Id::Delta3);
	Check("delta3: gamemd's", !Library::Delta4::Last_Legs(house.get()) && !Library::Delta4::No_MCV_Gather());

	read(Library::Id::Delta4);
	Check("delta4: defaults: sale and hunt", Library::Delta4::Last_Legs(house.get()) && house->Sales == 1
		&& house->Hunts == 1);
	Check("delta4: defaults: the gathering", !Library::Delta4::No_MCV_Gather());
	ini.WriteString("General", "AIFireSaleDelay", "100");
	ini.WriteString("General", "AIAllToHunt", "no");
	ini.WriteString("General", "GatherWhenMCVDeploy", "no");
	read(Library::Id::Delta4);
	Unsorted::CurrentFrame = 1000;
	Library::Delta4::Last_Legs(house.get());
	Check("delta4: the delay starts, no sale, no hunt", house->Sales == 1 && house->Hunts == 1);
	Unsorted::CurrentFrame = 1099;
	Library::Delta4::Last_Legs(house.get());
	Check("delta4: not yet", house->Sales == 1);
	Unsorted::CurrentFrame = 1100;
	Library::Delta4::Last_Legs(house.get());
	Check("delta4: the delay ran out: the sale", house->Sales == 2 && house->Hunts == 1);
	Check("delta4: GatherWhenMCVDeploy=no", Library::Delta4::No_MCV_Gather());
	ini.WriteString("General", "AIFireSale", "no");
	read(Library::Id::Delta4);
	Unsorted::CurrentFrame = 5000;
	Library::Delta4::Last_Legs(house.get());
	Check("delta4: AIFireSale=no", house->Sales == 2);

	// [General] AISuperWeaponDelay=, [AI] EnablePowerSurplus=.
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	house->IsHumanPlayer = false;
	house->IsInPlayerControl = false;
	house->PowerSurplus = 0;
	using Library::Delta4::AI_Super_Weapons;
	using Library::Delta4::Power_Surplus;
	CCINIClass ai;
	Series(Library::Id::Delta3);
	Library::Read_General(&ai);
	Check("delta3: AI_Think's superweapons", !Library::Delta4::AI_Super_Delay_Set() && !AI_Super_Weapons(house.get()));
	CheckIs("delta3: the house's surplus", Power_Surplus(house.get()), 0);
	Series(Library::Id::Delta4);
	Library::Read_General(&ai);
	Check("delta4 without AISuperWeaponDelay: AI_Think's", !Library::Delta4::AI_Super_Delay_Set());
	CheckIs("delta4 without EnablePowerSurplus: the house's", Power_Surplus(house.get()), 0);
	ai.WriteString("General", "AISuperWeaponDelay", "30");
	ai.WriteString("AI", "EnablePowerSurplus", "yes");
	Series(Library::Id::Delta4);
	Library::Read_General(&ai);
	CheckIs("delta4 EnablePowerSurplus=yes: [AI] PowerSurplus=", Power_Surplus(house.get()), 50);
	Check("delta4 AISuperWeaponDelay=: not in AI_Think", Library::Delta4::AI_Super_Delay_Set());
	Unsorted::CurrentFrame = 200;
	Check("delta4 AISuperWeaponDelay=30: the first look", AI_Super_Weapons(house.get()));
	Unsorted::CurrentFrame = 229;
	Check("delta4: not yet", !AI_Super_Weapons(house.get()));
	Unsorted::CurrentFrame = 230;
	Check("delta4: 30 frames on", AI_Super_Weapons(house.get()));
	Unsorted::CurrentFrame = 10;
	Check("delta4: an earlier game's look left: at once", AI_Super_Weapons(house.get()));
	house->IsHumanPlayer = true;
	Unsorted::CurrentFrame = 100;
	Check("delta4: a human's: none", !AI_Super_Weapons(house.get()));
	house->IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 0;
	house->IQLevel2 = 0;
	Check("delta4: a campaign below [IQ] SuperWeapons=: none", !AI_Super_Weapons(house.get()));
	SessionClass::Instance.GameMode = 5;
	ai.WriteString("General", "AISuperWeaponDelay", "0");
	Series(Library::Id::Delta4);
	Library::Read_General(&ai);
	Check("delta4 AISuperWeaponDelay=0: every frame", AI_Super_Weapons(house.get()) && AI_Super_Weapons(house.get()));
	// Delta 6 (Phobos 0.5) PowerSurplus.ScaleToDrainAmount=: 50 x drain / 400.
	ai.WriteString("AI", "PowerSurplus.ScaleToDrainAmount", "400");
	house->PowerDrain = 1000;
	Series(Library::Id::Delta5);
	Library::Read_General(&ai);
	CheckIs("delta5: ScaleToDrainAmount unread", Power_Surplus(house.get()), 50);
	Series(Library::Id::Delta6);
	Library::Read_General(&ai);
	CheckIs("delta6 ScaleToDrainAmount=400, drain 1000: 125", Power_Surplus(house.get()), 125);
	house->PowerDrain = 0;
	CheckIs("delta6: no drain, no surplus", Power_Surplus(house.get()), 0);
	ai.WriteString("AI", "EnablePowerSurplus", "no");
	Series(Library::Id::Delta6);
	Library::Read_General(&ai);
	CheckIs("delta6 EnablePowerSurplus=no: the house's", Power_Surplus(house.get()), 0);
	SessionClass::Instance.GameMode = savedMode;
	RulesClass::Instance = savedRules;

	Unsorted::CurrentFrame = savedFrame;
	Library::Clear();
}

// Wave 4ae: the AI's chronosphere and warp.
void TestAIChrono()
{
	SuperWeaponTypeClass & sphere1 = *new SuperWeaponTypeClass("D4AESPHERE1"); // kept
	SuperWeaponTypeClass & sphere2 = *new SuperWeaponTypeClass("D4AESPHERE2"); // kept
	SuperWeaponTypeClass & warp1 = *new SuperWeaponTypeClass("D4AEWARP1"); // kept
	SuperWeaponTypeClass & warp2 = *new SuperWeaponTypeClass("D4AEWARP2"); // kept
	SuperWeaponTypeClass * const types[4] = {&sphere1, &warp1, &sphere2, &warp2};
	HouseTypeClass & country = *new HouseTypeClass("D4AELAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	SuperClass supers[4] = {};
	for (int i = 0; i < 4; ++i) {
		types[i]->ArrayIndex = 10 + i;
		types[i]->Type = i % 2 == 0 ? 3 : 4;
		supers[i].Type = types[i];
		supers[i].Owner = house.get();
		house->Supers.AddItem(&supers[i]);
	}
	CCINIClass ini;
	auto read = [&](Library::Id id) {
		Series(id);
		for (SuperWeaponTypeClass * const type : types) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
		Library::Read_General(&ini);
	};
	using Library::Delta4::AI_Chrono_Super;
	using Library::Delta4::AI_Fire_Index;

	read(Library::Id::Delta3);
	Check("delta3: the last of each kind", AI_Chrono_Super(house.get(), 3) == &supers[2]
		&& AI_Chrono_Super(house.get(), 4) == &supers[3]);
	CheckIs("delta3: fired by the kind", AI_Fire_Index(&supers[0]), 3);
	read(Library::Id::Delta4);
	Check("delta4: unset: the last of each kind", AI_Chrono_Super(house.get(), 3) == &supers[2]
		&& AI_Chrono_Super(house.get(), 4) == &supers[3]);
	CheckIs("delta4: fired by its index", AI_Fire_Index(&supers[0]), 10);
	ini.WriteString("General", "AIChronoSphereSW", "D4AESPHERE1");
	read(Library::Id::Delta4);
	Check("delta4: AIChronoSphereSW=; the warp the last", AI_Chrono_Super(house.get(), 3) == &supers[0]
		&& AI_Chrono_Super(house.get(), 4) == &supers[3]);
	ini.WriteString("D4AESPHERE1", "SW.PostDependent", "D4AEWARP1");
	read(Library::Id::Delta4);
	Check("delta4: the sphere's SW.PostDependent=", AI_Chrono_Super(house.get(), 4) == &supers[1]);
	ini.WriteString("General", "AIChronoWarpSW", "D4AEWARP2");
	read(Library::Id::Delta4);
	Check("delta4: AIChronoWarpSW=", AI_Chrono_Super(house.get(), 4) == &supers[3]);

	house->Supers.Clear();
	Library::Clear();
}

// Wave 4af: [General] WarpIn= shown when given.
void TestWarpIn()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	AnimTypeClass & out = *new AnimTypeClass("D4AFWARPOUT"); // kept
	AnimTypeClass & in = *new AnimTypeClass("D4AFWARPIN"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D4AFTANK"); // kept
	rules.WarpOut = &out;
	rules.WarpIn = &in;
	Series(Library::Id::Delta3);
	Check("delta3: WarpOut= at the end too", Library::Delta2::Warp_In(&tank, &out) == &out);
	Series(Library::Id::Delta4);
	Check("delta4: [General] WarpIn=", Library::Delta2::Warp_In(&tank, &out) == &in);
	rules.WarpIn = nullptr;
	Check("delta4: none given: WarpOut=", Library::Delta2::Warp_In(&tank, &out) == &out);
	rules.WarpOut = nullptr;
	RulesClass::Instance = savedRules;
	Library::Clear();
}

// Wave 4ai: the alternate FLHs past the fifth; vehicles riding.
void TestAlternateFLH()
{
	UnitTypeClass & truck = *new UnitTypeClass("D4AITRUCK"); // kept
	UnitTypeClass & buggy = *new UnitTypeClass("D4AIBUGGY"); // kept
	INIClass & art = CCINIClass::INI_Art;
	art.WriteString("D4AITRUCK", "AlternateFLH5", "10,20,30");
	art.WriteString("D4AITRUCK", "AlternateFLH6", "40,50,60");
	art.WriteString("D4AITRUCK", "AlternateFLH8", "1,1,1");
	art.WriteString("D4AITRUCK", "AlternateFLH.ApplyVehicle", "yes");
	CCINIClass ini;
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&truck, &ini);
		Library::Read_Techno_Type(&buggy, &ini);
	};
	FakeUnit transport;
	transport.Type = &truck;
	FakeUnit first;
	first.Type = &buggy;
	FakeUnit second;
	second.Type = &buggy;
	transport.Passengers.FirstPassenger = &first;
	first.NextObject = &second;
	for (FakeUnit * rider : {&first, &second}) {
		rider->InOpenToppedTransport = true;
		rider->Transporter = &transport;
	}
	CoordStruct flh{};
	using Library::Delta4::Alternate_FLH;
	using Library::Delta4::Vehicle_Place;

	read(Library::Id::Delta3);
	Check("delta3: nothing past the fifth", !Alternate_FLH(&truck, -6, &flh));
	CheckIs("delta3: a vehicle's own FLH", Vehicle_Place(&second), 0);
	read(Library::Id::Delta4);
	Check("delta4: AlternateFLH5=", Alternate_FLH(&truck, -6, &flh) && flh.X == 10 && flh.Y == 20 && flh.Z == 30);
	Check("delta4: AlternateFLH6=", Alternate_FLH(&truck, -7, &flh) && flh.X == 40 && flh.Z == 60);
	Check("delta4: up to the first not given", !Alternate_FLH(&truck, -8, &flh) && !Alternate_FLH(&truck, -9, &flh));
	Check("delta4: the five gamemd's", !Alternate_FLH(&truck, -5, &flh) && !Alternate_FLH(&truck, 0, &flh));
	Check("delta4: other types none", !Alternate_FLH(&buggy, -6, &flh));
	CheckIs("delta4: ApplyVehicle=yes: the second's place", Vehicle_Place(&second), 2);
	CheckIs("delta4: the first's place", Vehicle_Place(&first), 1);
	second.InOpenToppedTransport = false;
	CheckIs("delta4: not open topped: its own", Vehicle_Place(&second), 0);
	art.WriteString("D4AITRUCK", "AlternateFLH.ApplyVehicle", "no");
	second.InOpenToppedTransport = true;
	read(Library::Id::Delta4);
	CheckIs("delta4: ApplyVehicle=no: its own", Vehicle_Place(&second), 0);

	transport.Passengers.FirstPassenger = nullptr;
	first.NextObject = nullptr;
	for (FakeUnit * rider : {&first, &second}) {
		rider->Transporter = nullptr;
		rider->Type = nullptr;
	}
	transport.Type = nullptr;
	Library::Clear();
}

// Wave 4aj: a foot changing hands drops the old owner's orders.
void TestDropOrders()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4AJTANK"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	FakeUnit waypoint;
	auto give = [&](Mission mission) {
		unit.CurrentMission = mission;
		unit.SuspendedMission = Mission::Move;
		unit.NavQueue.Clear();
		unit.NavQueue.AddItem(&waypoint);
	};
	Series(Library::Id::Delta3);
	give(Mission::Attack);
	Library::Delta4::Drop_Orders(&unit);
	Check("delta3: gamemd's (the orders kept)", unit.CurrentMission == Mission::Attack && unit.NavQueue.Count == 1
		&& unit.SuspendedMission == Mission::Move);
	Series(Library::Id::Delta4);
	Library::Delta4::Drop_Orders(&unit);
	Check("delta4: Attack gives way to Guard", unit.CurrentMission == Mission::Guard);
	Check("delta4: the waypoints and overriding mission go", unit.NavQueue.Count == 0
		&& unit.SuspendedMission == Mission::None);
	give(Mission::Enter);
	Library::Delta4::Drop_Orders(&unit);
	Check("delta4: Enter (grinding, garrisoning) too", unit.CurrentMission == Mission::Guard);
	give(Mission::Harvest);
	Library::Delta4::Drop_Orders(&unit);
	Check("delta4: Harvest kept", unit.CurrentMission == Mission::Harvest && unit.NavQueue.Count == 0);
	unit.NavQueue.Clear();
	unit.CurrentMission = Mission::None;
	unit.Type = nullptr;
	Library::Clear();
}

// Wave 4ak: objects off the map count for neither view nor base centre.
void TestOffMap()
{
	RectangleStruct const savedRect = MapClass::Instance.MapRect;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 50, 50};
	FakeUnit inside;
	inside.Location = CoordStruct{60 * 256 + 128, 20 * 256 + 128, 0};
	FakeUnit outside;
	outside.Location = CoordStruct{2 * 256, 2 * 256, 0};
	Series(Library::Id::Delta3);
	Check("delta3: everything counts", !Library::Delta4::Off_Map(&outside));
	Series(Library::Id::Delta4);
	Check("delta4: off the diamond", Library::Delta4::Off_Map(&outside));
	Check("delta4: on the map", !Library::Delta4::Off_Map(&inside));
	MapClass::Instance.MapRect = savedRect;
	Library::Clear();
}

// Wave 4al: a slave erased by a temporal weapon leaves its master.
void TestErasedSlave()
{
	SlaveManagerClass * const manager = new SlaveManagerClass; // kept
	SlaveControl node{};
	FakeUnit master;
	FakeInfantry slave;
	auto bind = [&]() {
		node.Slave = &slave;
		node.State = SlaveControl::Harvesting;
		slave.SlaveOwner = &master;
	};
	manager->SlaveNodes.AddItem(&node);
	master.SlaveManager = manager;
	bind();
	Series(Library::Id::Delta3);
	Library::Delta4::Erased_Slave(&slave);
	Check("delta3: gamemd's node kept", node.Slave == &slave && slave.SlaveOwner == &master);
	Series(Library::Id::Delta4);
	Library::Delta4::Erased_Slave(&slave);
	Check("delta4: the node let go", node.Slave == nullptr && node.State == SlaveControl::Dead
		&& slave.SlaveOwner == nullptr);
	bind();
	Library::Delta4::Erased_Slave(&master);
	Check("delta4: not infantry: nothing", node.Slave == &slave);
	node.Slave = nullptr;
	slave.SlaveOwner = nullptr;
	manager->SlaveNodes.Clear();
	master.SlaveManager = nullptr;
	Library::Clear();
}

// Wave 4am: DecloakToFire=no weapons let their firer cloak.
void TestCloakedFire()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4AMTANK"); // kept
	WeaponTypeClass & quiet = *new WeaponTypeClass("D4AMQUIET"); // kept
	WeaponTypeClass & loud = *new WeaponTypeClass("D4AMLOUD"); // kept
	quiet.DecloakToFire = false;
	tank.Weapon[0].WeaponType = &quiet;
	FakeUnit unit;
	unit.Type = &tank;
	Series(Library::Id::Delta3);
	Check("delta3: gamemd's", !Library::Delta4::Cloaked_Fire(&unit));
	Series(Library::Id::Delta4);
	Check("delta4: DecloakToFire=no", Library::Delta4::Cloaked_Fire(&unit));
	tank.Weapon[0].WeaponType = &loud;
	Check("delta4: DecloakToFire=yes", !Library::Delta4::Cloaked_Fire(&unit));
	tank.Weapon[0].WeaponType = nullptr;
	Check("delta4: no weapon", !Library::Delta4::Cloaked_Fire(&unit));
	// Wave 4an: the parasite's nearby cell (the map search itself is
	// MapClass's, checked by its own tests and the code review).
	Check("delta4: no parasite", !Library::Delta4::Parasite_Lands_Nearby(nullptr));
	Series(Library::Id::Delta3);
	Check("delta3: a parasite missing is gone", !Library::Delta4::Parasite_Lands_Nearby(&unit));
	unit.Type = nullptr;
	Library::Clear();
}

// Wave 4ao: RepairBaseNodes= in a campaign.
void TestBaseNodes()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	HouseTypeClass & country = *new HouseTypeClass("D4AOLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	BuildingTypeClass & yard = *new BuildingTypeClass("D4AOYARD"); // kept
	FakeBuilding node;
	node.Type = &yard;
	node.Owner = house.get();
	CCINIClass rules;
	CCINIClass map;
	auto start = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&rules);
		Library::Delta4::Read_Map_Basic(&map);
		node.ShouldRebuild = false;
	};
	using Library::Delta4::Base_Node_Repair;

	rules.WriteString("Basic", "RepairBaseNodes", "yes");
	start(Library::Id::Delta3);
	Base_Node_Repair(&node);
	Check("delta3: not repaired", !node.ShouldRebuild);
	start(Library::Id::Delta4);
	Base_Node_Repair(&node);
	Check("delta4: the rules' RepairBaseNodes=yes", node.ShouldRebuild);
	map.WriteString("D4AOLAND", "RepairBaseNodes", "yes,no,yes");
	start(Library::Id::Delta4);
	scenario.Difficulty1 = 1;
	Base_Node_Repair(&node);
	Check("delta4: the house's no on normal", !node.ShouldRebuild);
	scenario.Difficulty1 = 2;
	Base_Node_Repair(&node);
	Check("delta4: the house's yes on hard", node.ShouldRebuild);
	node.ShouldRebuild = false;
	Unsorted::ScenarioInit = 1;
	Base_Node_Repair(&node);
	Check("delta4: the map's own buildings keep their flag", !node.ShouldRebuild);
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 1;
	Base_Node_Repair(&node);
	Check("delta4: not outside a campaign", !node.ShouldRebuild);

	// Wave 4ap: the buildings' own reactor and grinder sounds.
	int const rulesSound = 7;
	int const own = 12;
	int const none = -1;
	CheckIs("delta4: the type's own sound", Library::Delta4::Own_Sound(own, rulesSound), 12);
	CheckIs("delta4: none given: the rules'", Library::Delta4::Own_Sound(none, rulesSound), 7);
	Series(Library::Id::Delta3);
	CheckIs("delta3: the rules'", Library::Delta4::Own_Sound(own, rulesSound), 7);

	node.Type = nullptr;
	node.Owner = nullptr;
	SessionClass::Instance.GameMode = oldMode;
	Unsorted::ScenarioInit = savedInit;
	ScenarioClass::Instance = savedScenario;
	Library::Clear();
}

// Wave 4aq: the deploy hotkey's voice.
struct Voiced : FakeUnit
{
	int Heard = -2;
	void QueueVoice(int voice) override { Heard = voice; }
};

void TestDeployVoice()
{
	UnitTypeClass & tank = *new UnitTypeClass("D4AQTANK"); // kept
	tank.VoiceDeploy = 9;
	Voiced unit;
	unit.Type = &tank;
	Series(Library::Id::Delta3);
	Library::Delta4::Deploy_Voice(&unit, false);
	CheckIs("delta3: no voice", unit.Heard, -2);
	Series(Library::Id::Delta4);
	Library::Delta4::Deploy_Voice(&unit, true);
	CheckIs("delta4: one spoke already", unit.Heard, -2);
	Library::Delta4::Deploy_Voice(&unit, false);
	CheckIs("delta4: VoiceDeploy", unit.Heard, 9);

	// Wave 4ar: DamageSelf= in the air.
	WarheadTypeClass & blast = *new WarheadTypeClass("D4ARBLAST"); // kept
	Voiced other;
	other.Type = &tank;
	using Library::Delta4::Spares_Flying_Self;
	Check("delta4: its own blast spares it", Spares_Flying_Self(&unit, &unit, &blast, false));
	Check("delta4: not another's", !Spares_Flying_Self(&other, &unit, &blast, false));
	Check("delta4: the crush warhead hits", !Spares_Flying_Self(&unit, &unit, &blast, true));
	tank.DamageSelf = true;
	Check("delta4: DamageSelf=yes hits", !Spares_Flying_Self(&unit, &unit, &blast, false));
	tank.DamageSelf = false;
	Series(Library::Id::Delta3);
	Check("delta3: gamemd hits it", !Spares_Flying_Self(&unit, &unit, &blast, false));
	other.Type = nullptr;
	unit.Type = nullptr;
	Library::Clear();
}

// Wave 4as: the attack cursor while rearming.
struct Reloading : FakeUnit
{
	int Legal = 5;
	int GetFireError(AbstractClass *, int, bool) override { return RearmTimer.GetTimeLeft() != 0 ? 3 : Legal; }
};

// A harvester lifted by a locomotor warhead stops unloading.
void TestLiftedUnload()
{
	FakeUnit harvester;
	harvester.Unloading = true;
	Series(Library::Id::Delta3);
	Library::Delta4::Lifted_Unload(&harvester);
	Check("delta3 lifted: still unloading", harvester.Unloading);
	Series(Library::Id::Delta4);
	Library::Delta4::Lifted_Unload(&harvester);
	Check("delta4 lifted: unloading stops", !harvester.Unloading);
	Library::Delta4::Lifted_Unload(nullptr);
	Library::Clear();
}

void TestRearmCursor()
{
	Reloading unit;
	FakeUnit target;
	unit.RearmTimer.StartTime = Unsorted::CurrentFrame;
	unit.RearmTimer.TimeLeft = 40;
	using Library::Delta4::Mouse_Fire_Error;
	Series(Library::Id::Delta3);
	CheckIs("delta3: REARM hides the rest", Mouse_Fire_Error(&unit, &target, 0), 3);
	Series(Library::Id::Delta4);
	CheckIs("delta4: an illegal target shows", Mouse_Fire_Error(&unit, &target, 0), 5);
	CheckIs("delta4: the timer kept", unit.RearmTimer.TimeLeft, 40);
	unit.Legal = 0;
	CheckIs("delta4: a legal one still REARM", Mouse_Fire_Error(&unit, &target, 0), 3);
	Library::Clear();
}

// Wave 4ax: the pulse cannon's shot.
struct Cannon : FakeBuilding
{
	CoordStruct * GetFLH(CoordStruct * result, int, CoordStruct) const override
	{
		*result = CoordStruct{1000, 2000, 300};
		return result;
	}
};

void TestPulseCannon()
{
	static RulesClass gravityRules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &gravityRules;
	gravityRules.Gravity = 6;
	BuildingTypeClass & cannonType = *new BuildingTypeClass("D4PULSECAN"); // kept
	WeaponTypeClass & pulse = *new WeaponTypeClass("D4PULSEGUN"); // kept
	BulletTypeClass & ball = *new BulletTypeClass("D4PULSEBALL"); // kept
	pulse.Projectile = &ball;
	cannonType.Weapon[0].WeaponType = &pulse;
	Cannon cannon;
	cannon.Type = &cannonType;
	CoordStruct const stock{5, 6, 7};
	using Library::Delta4::Pulse_Gravity;
	using Library::Delta4::Pulse_Launch;
	Series(Library::Id::Delta3);
	CoordStruct const old = Pulse_Launch(&cannon, stock);
	Check("delta3: gamemd's fire point", old.X == 5 && old.Y == 6 && old.Z == 7);
	ball.Floater = true;
	Check("delta3: the rules' gravity", Pulse_Gravity(&cannon, 6.0) == 6.0);
	Series(Library::Id::Delta4);
	CoordStruct const flh = Pulse_Launch(&cannon, stock);
	Check("delta4: the FLH", flh.X == 1000 && flh.Y == 2000 && flh.Z == 300);
	Check("delta4: a Floater's gravity (half the rules')", Pulse_Gravity(&cannon, 6.0) == 3.0);
	ball.Floater = false;
	Check("delta4: else the rules'", Pulse_Gravity(&cannon, 6.0) == 6.0);
	CCINIClass rules;
	rules.WriteString("D4PULSEBALL", "Gravity", "9");
	Library::Delta3::Read_Projectile(&ball, &rules);
	Check("delta4: Gravity=", Pulse_Gravity(&cannon, 6.0) == 9.0);
	cannonType.Weapon[0].WeaponType = nullptr;
	Check("delta4: no weapon: the rules'", Pulse_Gravity(&cannon, 6.0) == 6.0);
	RulesClass::Instance = savedRules;
	Library::Clear();
}

// Wave 4ay: what a conversion leaves behind.
struct Sequenced : FakeInfantry
{
	Sequence Asked = Sequence::Nothing;
	bool PlayAnim(Sequence index, bool, bool) override
	{
		Asked = index;
		SequenceAnim = index;
		return true;
	}
};

void TestConverted()
{
	UnitTypeClass & closedType = *new UnitTypeClass("D4CVCLOSED"); // kept
	UnitTypeClass & openType = *new UnitTypeClass("D4CVOPEN");     // kept
	openType.OpenTopped = true;
	InfantryTypeClass & deployer = *new InfantryTypeClass("D4CVDEPLOYER"); // kept
	deployer.Deployer = true;
	InfantryTypeClass & stander = *new InfantryTypeClass("D4CVSTANDER"); // kept
	FakeUnit transport;
	transport.Type = &openType;
	FakeInfantry rider;
	rider.Type = &stander;
	transport.Passengers.AddPassenger(&rider);
	rider.InOpenToppedTransport = true;
	LogicClass::Instance.AddObject(&rider, false);
	transport.IsMoveSoundPlaying = true;
	using Library::Delta4::Type_Converted;
	Series(Library::Id::Delta3);
	Type_Converted(&transport, &openType, &closedType);
	Check("delta3: nothing", rider.InOpenToppedTransport && transport.IsMoveSoundPlaying);
	Series(Library::Id::Delta4);
	Type_Converted(&transport, &openType, &closedType);
	Check("delta4: closed: out of the open-topped state", !rider.InOpenToppedTransport && !rider.IsInLogic);
	Check("delta4: the move sound stopped", !transport.IsMoveSoundPlaying);
	Type_Converted(&transport, &closedType, &openType);
	Check("delta4: open: in it again", rider.InOpenToppedTransport && rider.IsInLogic);
	LogicClass::Instance.RemoveObject(&rider);
	transport.Passengers.RemoveFirstPassenger();

	Sequenced soldier;
	soldier.Type = &deployer;
	soldier.SequenceAnim = Sequence::DeployedIdle;
	Type_Converted(&soldier, &deployer, &deployer);
	Check("delta4: the same type: nothing", soldier.Asked == Sequence::Nothing);
	Type_Converted(&soldier, &deployer, &stander);
	Check("delta4: no longer a deployer: stood up", soldier.Asked == Sequence::Ready);
	soldier.Asked = Sequence::Nothing;
	soldier.SequenceAnim = Sequence::Walk;
	Type_Converted(&soldier, &deployer, &stander);
	Check("delta4: walking: left be", soldier.Asked == Sequence::Nothing);
	Library::Clear();
}

// [AudioVisual] IronCurtain.ExtraTintIntensity=,
// ForceShield.ExtraTintIntensity=, ColorAddUse8BitRGB=.
void TestCurtainExtras()
{
	FakeUnit unit;
	unit.IronCurtainTimer.StartTime = -1;
	unit.IronCurtainTimer.TimeLeft = 50;
	CCINIClass rules;
	rules.WriteString("AudioVisual", "IronCurtain.ExtraTintIntensity", "0.25");
	rules.WriteString("AudioVisual", "ForceShield.ExtraTintIntensity", "-0.5");
	Series(Library::Id::Delta3);
	Library::Delta4::Read_Looks_Rules(&rules);
	CheckIs("delta3: gamemd's light", unit.GetEffectTintIntensity(1000), 1000);
	Series(Library::Id::Delta4);
	CheckIs("delta4 without the keys: gamemd's light", unit.GetEffectTintIntensity(1000), 1000);
	Library::Delta4::Read_Looks_Rules(&rules);
	CheckIs("delta4 IronCurtain.ExtraTintIntensity=0.25", unit.GetEffectTintIntensity(1000), 1250);
	unit.ForceShielded = 1;
	CheckIs("delta4 ForceShield.ExtraTintIntensity=-0.5", unit.GetEffectTintIntensity(1000), 500);
	unit.ForceShielded = 0;
	CheckIs("delta4: kept within 2000", unit.GetEffectTintIntensity(1900), 2000);
	unit.IronCurtainTimer.TimeLeft = 0;
	CheckIs("delta4: not under the curtain: its own", Library::Delta4::Extra_Tint_Intensity(&unit, 1000), 1000);

	auto colours = std::make_unique<RulesClass>();
	rules.WriteString("ColorAdd", "0", "255,252,248");
	unsigned char bytes[3] = {255, 128, 64};
	Library::Delta4::ColorAdd_Bytes(&rules, bytes);
	Check("delta4 without ColorAddUse8BitRGB: as read", bytes[0] == 255 && bytes[1] == 128 && bytes[2] == 64);
	rules.WriteBool("AudioVisual", "ColorAddUse8BitRGB", true);
	Library::Delta4::ColorAdd_Bytes(&rules, bytes);
	Check("delta4 ColorAddUse8BitRGB=yes: 5, 6 and 5 bits", bytes[0] == 31 && bytes[1] == 32 && bytes[2] == 8);
	colours->Read_ColorAdd(&rules);
	Check("delta4: [ColorAdd] read as 8-bit", colours->ColorAdd[0].R == 31 && colours->ColorAdd[0].G == 63
		&& colours->ColorAdd[0].B == 31);
	Series(Library::Id::Delta3);
	colours->Read_ColorAdd(&rules);
	Check("delta3: [ColorAdd] as gamemd reads it", colours->ColorAdd[0].R == 255 && colours->ColorAdd[0].G == 252
		&& colours->ColorAdd[0].B == 248);
	Library::Clear();
}

// FireOnce.ResetSequence=no: an infantry's firing sequence plays on when
// a FireOnce shot forgets the target.
void TestFireOnceSequence()
{
	WeaponTypeClass & once = *new WeaponTypeClass("D4FOWEAPON"); // kept
	once.FireOnce = true;
	InfantryTypeClass & type = *new InfantryTypeClass("D4FOSOLDIER"); // kept
	CCINIClass ini;
	ini.WriteString("D4FOWEAPON", "FireOnce.ResetSequence", "no");
	Sequenced soldier;
	soldier.Type = &type;
	soldier.Health = 100;
	FakeInfantry enemy;
	auto shot = [&]() {
		soldier.Target = &enemy;
		soldier.IsFiring = true;
		soldier.SequenceAnim = Sequence::FireUp;
		soldier.Asked = Sequence::Nothing;
		Library::Delta4::Fire_Once_Sequence(&soldier, &once, true);
		soldier.InfantryClass::SetTarget(nullptr); // the converted body (the fake records)
		Library::Delta4::Fire_Once_Sequence(&soldier, &once, false);
	};
	Series(Library::Id::Delta3);
	Library::Delta4::Read_Weapon_Firing(&once, &ini);
	shot();
	Check("delta3: the sequence reset", soldier.Asked == Sequence::Ready && !soldier.IsFiring && soldier.Target == nullptr);
	Series(Library::Id::Delta4);
	Library::Delta4::Read_Weapon_Firing(&once, &ini);
	shot();
	Check("delta4 FireOnce.ResetSequence=no: the sequence plays on", soldier.Asked == Sequence::Nothing
		&& soldier.IsFiring && soldier.SequenceAnim == Sequence::FireUp && soldier.Target == nullptr);
	soldier.Target = &enemy;
	soldier.InfantryClass::SetTarget(nullptr); // the converted body (the fake records)
	Check("delta4: another target change resets it", soldier.Asked == Sequence::Ready && !soldier.IsFiring);
	ini.WriteString("D4FOWEAPON", "FireOnce.ResetSequence", "yes");
	Library::Delta4::Read_Weapon_Firing(&once, &ini);
	shot();
	Check("delta4 FireOnce.ResetSequence=yes: reset", soldier.Asked == Sequence::Ready);
	Library::Clear();
}

// Wave 4az: a captured powered building's animations.
// Shields spared what gamemd spares the techno (0.4).
void TestShieldSpared()
{
	UnitTypeClass & wall = *new UnitTypeClass("D4SPWALL"); // kept
	UnitTypeClass & twin = *new UnitTypeClass("D4SPTWIN"); // kept
	UnitTypeClass & other = *new UnitTypeClass("D4SPOTHR"); // kept
	wall.Immune = true;
	twin.TypeImmune = true;
	auto mine = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	FakeUnit hard;
	hard.Type = &wall;
	FakeUnit self;
	self.Type = &twin;
	self.Owner = mine.get();
	FakeUnit brother;
	brother.Type = &twin;
	brother.Owner = mine.get();
	FakeUnit foe;
	foe.Type = &twin;
	foe.Owner = theirs.get();
	FakeUnit stranger;
	stranger.Type = &other;
	stranger.Owner = mine.get();
	Series(Library::Id::Delta3);
	Check("delta3: the shield takes it", !Library::Delta4::Shield_Spared(&hard, nullptr, 50, false));
	Series(Library::Id::Delta4);
	Check("delta4: Immune=: spared", Library::Delta4::Shield_Spared(&hard, nullptr, 50, false));
	Check("delta4: healing still reaches it", !Library::Delta4::Shield_Spared(&hard, nullptr, -50, false));
	Check("delta4: defenses ignored: not spared", !Library::Delta4::Shield_Spared(&hard, nullptr, 50, true));
	Check("delta4: TypeImmune=, its own type and house: spared", Library::Delta4::Shield_Spared(&self, &brother, 50, false));
	Check("delta4: another house's: not", !Library::Delta4::Shield_Spared(&self, &foe, 50, false));
	Check("delta4: another type: not", !Library::Delta4::Shield_Spared(&self, &stranger, 50, false));
	Check("delta4: no attacker: not", !Library::Delta4::Shield_Spared(&self, nullptr, 50, false));
	Library::Clear();
}

void TestCapturedPower()
{
	BuildingTypeClass & plantType = *new BuildingTypeClass("D4CPPOWERED"); // kept
	plantType.Powered = true;
	plantType.Drain = 10;
	auto house = std::make_unique<HouseClass>();
	house->Type = new HouseTypeClass; // kept
	FakeBuilding plant;
	plant.Type = &plantType;
	plant.Owner = house.get();
	plant.IsAlive = true;
	plant.InLimbo = false;
	plant.Health = 100;
	plant.HasPower = false;
	plant.WasOnline = true;
	using Library::Delta4::Captured_Power;
	Series(Library::Id::Delta3);
	Captured_Power(&plant);
	Check("delta3: left to the next update", plant.WasOnline);
	Series(Library::Id::Delta4);
	Captured_Power(&plant);
	Check("delta4: offline noted at once", !plant.WasOnline);
	plant.HasPower = true;
	Captured_Power(&plant);
	CheckIs("delta4: online as the update has it", plant.WasOnline, plant.IsPowerOnline());
	plantType.Powered = false;
	plant.WasOnline = false;
	Captured_Power(&plant);
	Check("delta4: an unpowered type: left be", !plant.WasOnline);
	plant.InLimbo = true;
	Library::Clear();
}

// A building's free unit looks for its cell by its own SpeedType (the
// call in BuildingClass::Place is checked by the code review).
void TestFreeUnitSpeed()
{
	UnitTypeClass & hover = *new UnitTypeClass("D4FREEHOVER"); // kept
	hover.SpeedType = 3;
	FakeUnit unit;
	unit.Type = &hover;
	using Library::Delta4::Free_Unit_Speed;
	Series(Library::Id::Delta3);
	CheckIs("delta3: Wheel", Free_Unit_Speed(&unit), 2);
	Series(Library::Id::Delta4);
	CheckIs("delta4: its own", Free_Unit_Speed(&unit), 3);
	CheckIs("delta4: no unit: Wheel", Free_Unit_Speed(nullptr), 2);
	Library::Clear();
}

// Every bolt a vehicle fires follows it (FireEBolt's own path, which
// makes the first its ElectricBolt, run here by hand); a second bolt that
// goes leaves the vehicle's ElectricBolt alone, and the vehicle going lets
// go of all (the calls in FireEBolt, EBolt's and UnitClass's destructors
// and UnitClass::Save are checked by the code review).
void TestBoltOwners()
{
	using Library::Delta4::Bolt_Gone;
	using Library::Delta4::Drop_Bolts;
	using Library::Delta4::Own_Bolt;
	FakeUnit tesla;
	tesla.IsAlive = true;
	tesla.InLimbo = false;
	auto first = [&](EBolt * bolt) {
		tesla.ElectricBolt = bolt;
		bolt->SetOwner(&tesla, 0);
	};

	Series(Library::Id::Delta3);
	EBolt * a = new EBolt;
	EBolt * b = new EBolt;
	first(a);
	Own_Bolt(&tesla, b, 1);
	Check("delta3: the second has no owner", a->Owner == &tesla && b->Owner == nullptr);
	delete b;
	delete a;
	Check("delta3: the first gone, the vehicle's pointer cleared", tesla.ElectricBolt == nullptr);

	Series(Library::Id::Delta4);
	a = new EBolt;
	b = new EBolt;
	first(a);
	Own_Bolt(&tesla, a, 0);
	Own_Bolt(&tesla, b, 1);
	Check("delta4: both owned", a->Owner == &tesla && b->Owner == &tesla && b->WeaponSlot == 1);
	delete b;
	Check("delta4: the second gone, the first still the vehicle's", tesla.ElectricBolt == a && a->Owner == &tesla);
	EBolt * c = new EBolt;
	Own_Bolt(&tesla, c, 0);
	Drop_Bolts(&tesla);
	Check("delta4: the vehicle going lets go of the second", c->Owner == nullptr);
	Check("delta4: its own left to gamemd's way", a->Owner == &tesla && tesla.ElectricBolt == a);
	delete c;
	Check("delta4: a dropped bolt gone, nothing touched", tesla.ElectricBolt == a);
	tesla.IsAlive = false;
	EBolt * d = new EBolt;
	Own_Bolt(&tesla, d, 0);
	Check("delta4: a dead vehicle owns no more", d->Owner == nullptr);
	tesla.IsAlive = true;
	delete d;
	// The library cleared: the second's owner taken off with the list.
	b = new EBolt;
	Own_Bolt(&tesla, b, 1);
	Library::Clear();
	Check("delta4: cleared, the second let go", b->Owner == nullptr);
	Bolt_Gone(b);
	delete b;
	delete a;
	Check("delta4: the first gone as gamemd's", tesla.ElectricBolt == nullptr);
}

// [Units] followers by line: line 0 follows line 2, line 1's vehicle was
// not made (its index, 0, goes nowhere), line 3 names a line past the
// section and line 4 a line that made nothing.
void TestFollowers()
{
	using namespace Library::Delta4;
	FakeUnit first;
	FakeUnit third;
	FakeUnit fourth;
	FakeUnit fifth;
	auto read = [&]() {
		Follow_Start();
		Follow_Index(0, 2);
		Follow_Made(0, &first);
		Follow_Index(1, 0);
		Follow_Index(2, -1);
		Follow_Made(2, &third);
		Follow_Index(3, 9);
		Follow_Made(3, &fourth);
		Follow_Index(4, 1);
		Follow_Made(4, &fifth);
		return Link_Followers();
	};
	Series(Library::Id::Delta3);
	first.FollowerCar = &fourth;
	Check("delta3: gamemd's pairing left to it", !read() && first.FollowerCar == &fourth);
	Series(Library::Id::Delta4);
	Check("delta4: paired here", read());
	Check("delta4: line 0 follows line 2", first.FollowerCar == &third && third.IsFollowerCar);
	Check("delta4: no index, past the lines, a line with nothing: none",
		third.FollowerCar == nullptr && fourth.FollowerCar == nullptr && fifth.FollowerCar == nullptr);
	Check("delta4: none other marked", !first.IsFollowerCar && !fourth.IsFollowerCar && !fifth.IsFollowerCar);
	Check("delta4: forgotten after", Link_Followers() && first.FollowerCar == &third);
	first.FollowerCar = nullptr;
	Library::Clear();
}

// The computer's naval choice: stuck when no factory can make it (none
// stands here); not without a choice, nor before Delta 4. Pick_Skips by
// the mode, vehicles only.
void TestNavalChoice()
{
	using namespace Library::Delta4;
	UnitTypeClass & boat = *new UnitTypeClass("D4NAVALBOAT"); // kept
	boat.Naval = true;
	UnitTypeClass & tank = *new UnitTypeClass("D4NAVALTANK"); // kept
	HouseClass & house = *new HouseClass; // kept
	Series(Library::Id::Delta3);
	Set_Naval_Pick(&house, boat.ArrayIndex);
	Check("delta3: not apart, not stuck", !Naval_Apart(&house) && !Naval_Stuck(&house));
	Series(Library::Id::Delta4);
	Check("delta4: apart", Naval_Apart(&house) && !Naval_Apart(nullptr));
	CheckIs("delta4: no choice", Naval_Pick(&house), -1);
	Check("delta4: no choice, not stuck", !Naval_Stuck(&house));
	Set_Naval_Pick(&house, boat.ArrayIndex);
	Check("delta4: no shipyard, stuck", Naval_Pick(&house) == boat.ArrayIndex && Naval_Stuck(&house));
	Set_Naval_Pick(&house, -1);
	CheckIs("delta4: cleared", Naval_Pick(&house), -1);
	Check("pick: every type", !Pick_Skips(&boat) && !Pick_Skips(&tank));
	Pick_Mode(0);
	Check("pick 0: the boat skipped", Pick_Skips(&boat) && !Pick_Skips(&tank));
	Pick_Mode(1);
	Check("pick 1: the tank skipped", !Pick_Skips(&boat) && Pick_Skips(&tank) && !Pick_Skips(nullptr));
	Set_Naval_Pick(&house, boat.ArrayIndex);
	Library::Clear();
	Check("forgotten by Clear", Naval_Pick(&house) == -1 && !Pick_Skips(&tank));
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(4u);
	TestSeries();
	TestVerses();
	TestSpread();
	TestAreaEffects();
	TestHiddenText();
	TestRetint();
	TestRealTimeTimers();
	TestGameSpeeds();
	TestFireOnceSequence();
	TestCurtainExtras();
	TestLayers();
	TestAirCursor();
	TestPassengerSide();
	TestLightKept();
	TestWarpHover();
	TestEmpStill();
	TestLaunch();
	TestJumpjet();
	TestBuildup();
	TestShadow();
	TestDamageKeys();
	TestDetonation();
	TestWeapons();
	TestSelection();
	TestTechnos();
	TestToggles();
	TestProduction();
	TestRepair();
	TestParticles();
	TestFixes();
	TestCurtain();
	TestSurface();
	TestRevenge();
	TestDeath();
	TestLooks();
	TestVoxelLight();
	TestLanding();
	TestWakes();
	TestPickupVoice();
	TestTimerOrder();
	TestDesignatorRanges();
	TestVariables();
	TestSuperTab();
	TestConsideredVehicle();
	TestDeployAmmo();
	TestEvents();
	TestSuperChain();
	TestAirstrikeAndSpy();
	TestAirstrikeTargets();
	TestBuildLimitGroup();
	TestSkirmish();
	TestAIChrono();
	TestWarpIn();
	TestAlternateFLH();
	TestDropOrders();
	TestOffMap();
	TestErasedSlave();
	TestCloakedFire();
	TestBaseNodes();
	TestDeployVoice();
	TestRearmCursor();
	TestLiftedUnload();
	TestPulseCannon();
	TestConverted();
	TestCapturedPower();
	TestShieldSpared();
	TestFreeUnitSpeed();
	TestBoltOwners();
	TestFollowers();
	TestNavalChoice();
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
