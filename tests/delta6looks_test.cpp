// Library Delta 6 (Phobos 0.5): delta6overload.cpp and delta6looks.cpp.
// The Mastermind's overload per type, RadarInvisibleToHouse=,
// LaserTargetColor=, AirstrikeLineColor= and the superweapon timers in
// percent (the hooks in HandleOverload, the radar's objects, the airstrike
// tints, DrawFlickerLine and TacticalClass::Render's countdowns are
// checked by the code review; DrawTimer's text by w12u_drawtimer_test).

#include "w10a_world.h"
#include "w27c2_systems.h"

#include "airstrike/airstrikeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void Fill(DynamicVectorClass<int> & table, std::initializer_list<int> values)
{
	table.Clear();
	for (int value : values) {
		table.AddItem(value);
	}
}

void TestOverload(World & world)
{
	RulesClass & rules = world.Rules;
	static WarheadTypeClass c4;
	rules.C4Warhead = &c4;
	Fill(rules.OverloadCount, {2, 4, 6});
	Fill(rules.OverloadDamage, {0, 25, 50});
	Fill(rules.OverloadFrames, {60, 30, 15});
	rules.MasterMindOverloadDeathSound = -1;
	ParticleSystemTypeClass * const sparks = W27c2::SystemType();
	rules.DefaultSparkSystem = sparks;
	UnitTypeClass & mind = *new UnitTypeClass("D6LMIND"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D6LPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D6LMIND", "Overload.Count", "1,3");
	ini.WriteString("D6LMIND", "Overload.Damage", "5,40");
	ini.WriteString("D6LMIND", "Overload.Frames", "20");
	ini.WriteString("D6LMIND", "Overload.ParticleSysCount", "2");
	auto const types = {static_cast<TechnoTypeClass *>(&mind), static_cast<TechnoTypeClass *>(&plain)};

	Library::Delta6::OverloadStep step;
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: gamemd's own", !Library::Delta6::Overload_Step(&mind, 3, step));
	Read(Library::Id::Delta6, ini, types);
	Check("nothing given: gamemd's own", !Library::Delta6::Overload_Step(&plain, 3, step));
	Check("the type's lists", Library::Delta6::Overload_Step(&mind, 3, step));
	CheckIs("3 held over counts 1,3: step 1", step.Index, 1);
	CheckIs("... its damage", step.Damage, 40);
	CheckIs("... frames shorter: its last", step.Frames, 20);
	CheckIs("... two systems", step.Systems, 2);
	Check("... the spark system and sound from the rules", step.System == sparks && step.Sound == -1);
	Library::Delta6::Overload_Step(&mind, 9, step);
	CheckIs("past the last count: the last step", step.Index, 1);
	Library::Delta6::Overload_Step(&mind, 1, step);
	CheckIs("1 held: step 0", step.Index, 0);
	CheckIs("... 5 damage", step.Damage, 5);

	ini.WriteString("CombatDamage", "Overload.ParticleSysCount", "3");
	Read(Library::Id::Delta6, ini, types);
	Check("[CombatDamage] given: the plain type too", Library::Delta6::Overload_Step(&plain, 3, step));
	Check("... gamemd's lists: step 1, 25, 30", step.Index == 1 && step.Damage == 25 && step.Frames == 30);
	CheckIs("... three systems", step.Systems, 3);
	Library::Delta6::Overload_Step(&mind, 3, step);
	CheckIs("the type's own count over [CombatDamage]'s", step.Systems, 2);

	FakeUnit master;
	master.Type = &mind;
	master.Location = CoordStruct{1000, 2000, 300};
	master.IsAlive = true;
	CaptureManagerClass manager;
	manager.Owner = &master;
	manager.InfiniteMindControl = true;
	ControlNode nodes[4];
	ControlNode * items[4];
	for (int i = 0; i < 4; ++i) {
		items[i] = &nodes[i];
	}
	manager.ControlNodes.SetCapacity(4, items);
	manager.ControlNodes.Count = 3;
	manager.OverloadDamageDelay = 0; // the constructor's 30 frames
	int const systems = ParticleSystemClass::Array.Count;
	manager.HandleOverload();
	Check("HandleOverload: the type's 40 damage and 20 frames", master.DamagesReceived == 1 && master.LastDamage == 40
		&& manager.OverloadDamageDelay == 20 && manager.OverloadPipState == 10);
	Check("... two spark systems", W27c2::MadeSystems(systems, 2, sparks, nullptr, nullptr, nullptr));
	W27c2::DropSystems(systems);
	Check("... the sound played once", manager.OverloadDeathSoundPlayed);
	Check("... rocking at step 1", master.RockingSidewaysPerFrame == 0.015f || master.RockingSidewaysPerFrame == -0.015f);
	manager.OverloadDamageDelay = 0;
	manager.ControlNodes.Count = 0;
	manager.HandleOverload();
	CheckIs("none held: step 0's 5", master.LastDamage, 5);
	W27c2::DropSystems(systems);
	manager.ControlNodes.Count = 0;
	manager.Owner = nullptr;
	Library::Clear();
}

void TestRadar()
{
	HouseTypeClass & land = *new HouseTypeClass("D6LLAND"); // kept
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & friendly = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass;  // kept
	mine.Type = friendly.Type = enemy.Type = &land;
	mine.ArrayIndex = 0;
	friendly.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	mine.Allies = 1u << 1;
	friendly.Allies = 1u << 0;
	UnitTypeClass & sneak = *new UnitTypeClass("D6LSNEAK"); // kept
	sneak.RadarInvisible = true;
	UnitTypeClass & ghost = *new UnitTypeClass("D6LGHOST"); // kept
	UnitTypeClass & open = *new UnitTypeClass("D6LOPEN");   // kept
	FakeUnit sneaky;
	sneaky.Type = &sneak;
	sneaky.Owner = &enemy;
	FakeUnit ghostly;
	ghostly.Type = &ghost;
	ghostly.Owner = &friendly;
	FakeUnit plain;
	plain.Type = &open;
	plain.Owner = &enemy;
	CCINIClass ini;
	ini.WriteString("D6LGHOST", "RadarInvisibleToHouse", "allies,owner");
	auto const types = {static_cast<TechnoTypeClass *>(&sneak), static_cast<TechnoTypeClass *>(&ghost),
		static_cast<TechnoTypeClass *>(&open)};
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: RadarInvisible= from an enemy", Library::Delta6::Radar_Hidden(&sneaky, &mine));
	Check("Delta5: not RadarInvisible=: shown", !Library::Delta6::Radar_Hidden(&ghostly, &mine));
	Read(Library::Id::Delta6, ini, types);
	Check("RadarInvisible=yes alone: hidden from enemies", Library::Delta6::Radar_Hidden(&sneaky, &mine));
	Check("... not from its own house", !Library::Delta6::Radar_Hidden(&sneaky, &enemy));
	Check("allies,owner: hidden from an ally", Library::Delta6::Radar_Hidden(&ghostly, &mine));
	Check("allies,owner: from its own house", Library::Delta6::Radar_Hidden(&ghostly, &friendly));
	Check("allies,owner: shown to an enemy", !Library::Delta6::Radar_Hidden(&ghostly, &enemy));
	Check("neither: shown", !Library::Delta6::Radar_Hidden(&plain, &mine));
	Library::Clear();
}

void TestStrike()
{
	UnitTypeClass & spotter = *new UnitTypeClass("D6LSPOT"); // kept
	UnitTypeClass & other = *new UnitTypeClass("D6LOTHER"); // kept
	FakeUnit spot;
	spot.Type = &spotter;
	FakeUnit plain;
	plain.Type = &other;
	AirstrikeClass * const strike = static_cast<AirstrikeClass *>(::operator new(sizeof(AirstrikeClass)));
	strike->Owner = &spot;
	AirstrikeClass * const plainStrike = static_cast<AirstrikeClass *>(::operator new(sizeof(AirstrikeClass)));
	plainStrike->Owner = &plain;
	CCINIClass ini;
	ini.WriteString("D6LSPOT", "LaserTargetColor", "5");
	ini.WriteString("D6LSPOT", "AirstrikeLineColor", "0,255,0");
	ini.WriteString("D6LOTHER", "LaserTargetColor", "40");
	auto const types = {static_cast<TechnoTypeClass *>(&spotter), static_cast<TechnoTypeClass *>(&other)};
	ColorStruct line{};
	Read(Library::Id::Delta5, ini, types);
	CheckIs("Delta5: [AudioVisual]'s", Library::Delta6::Laser_Color(strike, 2), 2);
	Library::Delta6::Set_Flare(&spot);
	Check("Delta5: gamemd's red", !Library::Delta6::Flare_Line(&line));
	Read(Library::Id::Delta6, ini, types);
	CheckIs("the designator's LaserTargetColor=", Library::Delta6::Laser_Color(strike, 2), 5);
	CheckIs("out of the sixteen: [AudioVisual]'s", Library::Delta6::Laser_Color(plainStrike, 2), 2);
	Library::Delta6::Set_Flare(&spot);
	Check("the designator's AirstrikeLineColor=", Library::Delta6::Flare_Line(&line) && line.R == 0 && line.G == 255 && line.B == 0);
	Check("... the dot", Library::Delta6::Flare_Dot().G == 255);
	Library::Delta6::Set_Flare(&plain);
	Check("none of its own, [AudioVisual]'s red: gamemd's flicker", !Library::Delta6::Flare_Line(&line));
	Check("... the dot red", Library::Delta6::Flare_Dot().R == 255 && Library::Delta6::Flare_Dot().G == 0);
	ini.WriteString("AudioVisual", "AirstrikeLineColor", "0,0,200");
	Read(Library::Id::Delta6, ini, types);
	Library::Delta6::Set_Flare(&plain);
	Check("[AudioVisual]'s own colour", Library::Delta6::Flare_Line(&line) && line.B == 200);
	ColorStruct const dim = Library::Delta6::Flare_Shade(ColorStruct{0, 100, 200}, 0xBE);
	Check("a shade under 255: darker", dim.R == 0 && dim.G == 100 * 0xBE / 255 && dim.B == 200 * 0xBE / 255);
	ColorStruct const bright = Library::Delta6::Flare_Shade(ColorStruct{0, 250, 200}, 0x10E);
	Check("over 255: brighter, 255 at most", bright.G == 255 && bright.B == 200 * 0x10E / 255);
	Library::Delta6::Set_Flare(nullptr);
	::operator delete(strike);
	::operator delete(plainStrike);
	Library::Clear();
}

void TestTimer()
{
	SuperWeaponTypeClass & own = *new SuperWeaponTypeClass("D6LSWOWN"); // kept
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("D6LSWPLAIN"); // kept
	SuperWeaponTypeClass & off = *new SuperWeaponTypeClass("D6LSWOFF"); // kept
	own.RechargeTime = 900;
	plain.RechargeTime = 300;
	off.RechargeTime = 600;
	CCINIClass ini;
	ini.WriteString("D6LSWOWN", "ShowTimer.Percentage", "yes");
	ini.WriteString("D6LSWOFF", "ShowTimer.Percentage", "no");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (SuperWeaponTypeClass * type : {&own, &plain, &off}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	auto super = [](SuperClass & made, SuperWeaponTypeClass * type) {
		made.Type = type;
		made.CustomChargeTime = -1;
	};
	SuperClass ownSuper{};
	super(ownSuper, &own);
	SuperClass plainSuper{};
	super(plainSuper, &plain);
	SuperClass offSuper{};
	super(offSuper, &off);
	using Library::Delta6::Timer_Percent;

	read(Library::Id::Delta5);
	CheckIs("delta5: the time", Timer_Percent(&ownSuper, 450), -1);
	read(Library::Id::Delta6);
	CheckIs("delta6: ShowTimer.Percentage=yes: half", Timer_Percent(&ownSuper, 450), 50);
	CheckIs("delta6: ... charged", Timer_Percent(&ownSuper, 0), 100);
	CheckIs("delta6: ... just started", Timer_Percent(&ownSuper, 900), 0);
	CheckIs("delta6: ... one frame in: cut to 0", Timer_Percent(&ownSuper, 899), 0);
	CheckIs("delta6: ... a frame to go: cut to 99", Timer_Percent(&ownSuper, 1), 99);
	CheckIs("delta6: ... more left than the whole: 0", Timer_Percent(&ownSuper, 2000), 0);
	ownSuper.CustomChargeTime = 90;
	CheckIs("delta6: ... a custom charge time", Timer_Percent(&ownSuper, 45), 50);
	ownSuper.CustomChargeTime = 10;
	CheckIs("delta6: ... under a second (10 frames), half", Timer_Percent(&ownSuper, 5), 50);
	CheckIs("delta6: ... under a second, 9 left", Timer_Percent(&ownSuper, 9), 10);
	ownSuper.CustomChargeTime = 0;
	CheckIs("delta6: ... no recharge time: 100", Timer_Percent(&ownSuper, 0), 100);
	ownSuper.CustomChargeTime = -1;
	CheckIs("delta6: not given, [AudioVisual] no: the time", Timer_Percent(&plainSuper, 100), -1);
	ini.WriteString("AudioVisual", "SuperWeaponTimer.Percentage", "yes");
	read(Library::Id::Delta6);
	CheckIs("delta6: [AudioVisual] yes: two thirds cut", Timer_Percent(&plainSuper, 100), 66);
	CheckIs("delta6: its own no over [AudioVisual]'s yes", Timer_Percent(&offSuper, 100), -1);
	CheckIs("delta6: its own yes", Timer_Percent(&ownSuper, 300), 66);
	CheckIs("delta6: no weapon", Timer_Percent(nullptr, 0), -1);
	Library::Delta6::Set_Timer_Percent(42);
	CheckIs("the handed percentage", Library::Delta6::Timer_Percent_Now(), 42);
	Library::Clear();
	CheckIs("cleared: none", Library::Delta6::Timer_Percent_Now(), -1);
	read(Library::Id::Delta5);
	CheckIs("delta5: [AudioVisual] yes unread", Timer_Percent(&plainSuper, 100), -1);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestOverload(world);
	TestRadar();
	TestStrike();
	TestTimer();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
