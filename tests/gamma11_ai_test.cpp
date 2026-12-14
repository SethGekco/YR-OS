// Library Gamma 11 (Ares 2.0): SW.AITargeting=IronCurtain and the Iron
// Curtain's new default, SW.Group= and team script 55's pick, scripts 53
// and 54's distances with AIFriendlyDistance=, SW.TimerVisibility=,
// StealthSpeakDelay= and SubterraneanSpeakDelay=, FakeOf=. The hooks
// (TeamClass's three steps, TacticalClass's timers, Gamma 5's warning,
// the selection message) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<SuperWeaponTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (SuperWeaponTypeClass * type : types) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
}

void TestTargeting()
{
	SuperWeaponTypeClass & curtain = *new SuperWeaponTypeClass("G11TCURTAIN"); // kept
	curtain.Type = 1;
	SuperWeaponTypeClass & quiet = *new SuperWeaponTypeClass("G11TQUIET"); // kept
	quiet.Type = 1;
	SuperWeaponTypeClass & bomb = *new SuperWeaponTypeClass("G11TBOMB"); // kept
	bomb.Type = 0;
	SuperWeaponTypeClass & shield = *new SuperWeaponTypeClass("G11TSHIELD"); // kept
	shield.Type = 10;
	CCINIClass ini;
	ini.WriteString("G11TQUIET", "SW.AITargeting", "None");
	ini.WriteString("G11TBOMB", "SW.AITargeting", "ironcurtain");
	ini.WriteString("G11TBOMB", "SW.Group", "2");
	auto const types = {&curtain, &quiet, &bomb, &shield};
	using Library::Gamma2::AI_Targeting;

	Read(Library::Id::Gamma10, ini, types);
	Check("gamma10: the curtain has none", AI_Targeting(&curtain) == Library::Gamma2::Targeting_None);
	CheckIs("gamma10: no group", Library::Gamma11::Super_Group(&bomb), 0);

	Read(Library::Id::Gamma11, ini, types);
	CheckIs("the curtain's new default", AI_Targeting(&curtain), static_cast<int>(Library::Gamma11::Targeting_IronCurtain));
	Check("none given: none (the migration's way back)", AI_Targeting(&quiet) == Library::Gamma2::Targeting_None);
	CheckIs("any type may take the mode", AI_Targeting(&bomb), static_cast<int>(Library::Gamma11::Targeting_IronCurtain));
	Check("the shield keeps its own", AI_Targeting(&shield) == Library::Gamma2::Targeting_ForceShield);
	CheckIs("SW.Group=2", Library::Gamma11::Super_Group(&bomb), 2);
	CheckIs("SW.Group default 0", Library::Gamma11::Super_Group(&curtain), 0);
	Library::Clear();
}

void TestCurtainPick()
{
	SuperWeaponTypeClass & curtain = *new SuperWeaponTypeClass("G11PCURTAIN"); // kept
	curtain.Type = 1;
	curtain.RechargeTime = 100;
	SuperWeaponTypeClass & second = *new SuperWeaponTypeClass("G11PSECOND"); // kept
	second.Type = 1;
	second.RechargeTime = 100;
	SuperWeaponTypeClass & bomb = *new SuperWeaponTypeClass("G11PBOMB"); // kept
	bomb.Type = 0;
	bomb.RechargeTime = 100;
	CCINIClass ini;
	ini.WriteString("G11PSECOND", "SW.Group", "3");
	HouseClass & house = *new HouseClass; // kept
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	RulesClass::Instance->AIMinorSuperReadyPercent = 0.8f;
	SuperClass first{};
	first.Type = &curtain;
	first.Owner = &house;
	first.CustomChargeTime = -1;
	first.IsPresent = true;
	first.RechargeTimer.StartTime = -1;
	first.RechargeTimer.TimeLeft = 90;
	SuperClass other{};
	other.Type = &second;
	other.Owner = &house;
	other.CustomChargeTime = -1;
	other.IsPresent = true;
	other.RechargeTimer.StartTime = -1;
	other.RechargeTimer.TimeLeft = 0;
	other.IsReady = true;
	SuperClass nuke{};
	nuke.Type = &bomb;
	nuke.Owner = &house;
	nuke.CustomChargeTime = -1;
	nuke.IsPresent = true;
	nuke.IsReady = true;
	house.Supers.AddItem(&nuke);
	house.Supers.AddItem(&first);
	house.Supers.AddItem(&other);
	SuperClass * pick = nullptr;
	using Library::Gamma11::Curtain_Pick;

	Read(Library::Id::Gamma10, ini, {&curtain, &second, &bomb});
	Check("gamma10: none", Curtain_Pick(&house, 0, &pick) == Library::Gamma11::Curtain_Fails && pick == nullptr);

	Read(Library::Id::Gamma11, ini, {&curtain, &second, &bomb});
	CheckIs("group 0: far from charged, fails", Curtain_Pick(&house, 0, &pick), static_cast<int>(Library::Gamma11::Curtain_Fails));
	first.RechargeTimer.TimeLeft = 10;
	CheckIs("almost charged: waits", Curtain_Pick(&house, 0, &pick), static_cast<int>(Library::Gamma11::Curtain_Waits));
	first.IsReady = true;
	Check("ready: fired", Curtain_Pick(&house, 0, &pick) == Library::Gamma11::Curtain_Fire && pick == &first);
	Check("group 3: the second", Curtain_Pick(&house, 3, &pick) == Library::Gamma11::Curtain_Fire && pick == &other);
	CheckIs("group 5: none", Curtain_Pick(&house, 5, &pick), static_cast<int>(Library::Gamma11::Curtain_Fails));
	house.PowerOutput = 50;
	house.PowerDrain = 100;
	first.RechargeTimer.TimeLeft = 0;
	CheckIs("low power: waits (gamemd's test)", Curtain_Pick(&house, 0, &pick), static_cast<int>(Library::Gamma11::Curtain_Waits));
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	first.IsPresent = false;
	CheckIs("not present: fails", Curtain_Pick(&house, 0, &pick), static_cast<int>(Library::Gamma11::Curtain_Fails));
	house.Supers.Clear();
	Library::Clear();
}

void TestGather()
{
	CCINIClass ini;
	ini.WriteString("General", "AIFriendlyDistance", "12");
	using Library::Gamma11::Gather_Cells;
	using Library::Gamma11::Gather_For;

	Read(Library::Id::Gamma10, ini, {});
	Gather_For(false, 3);
	CheckIs("gamma10: AISafeDistance", Gather_Cells(8), 8);

	Read(Library::Id::Gamma11, ini, {});
	Gather_For(false, 3);
	CheckIs("53: AISafeDistance plus 3", Gather_Cells(8), 11);
	CheckIs("asked once", Gather_Cells(8), 8);
	Gather_For(true, -2);
	CheckIs("54: AIFriendlyDistance less 2", Gather_Cells(8), 10);
	Gather_For(false, -20);
	CheckIs("not below 0", Gather_Cells(8), 0);
	CCINIClass plain;
	Read(Library::Id::Gamma11, plain, {});
	Gather_For(true, 1);
	CheckIs("54 without AIFriendlyDistance: AISafeDistance", Gather_Cells(8), 9);
	Library::Clear();
}

void TestTimers()
{
	SuperWeaponTypeClass * types[6];
	char const * const names[6] = {"G11VNONE", "G11VOWNER", "G11VALLIES", "G11VTEAM", "G11VENEMIES", "G11VALL"};
	char const * const words[6] = {"none", "owner", "allies", "team", "enemies", "all"};
	CCINIClass ini;
	for (int i = 0; i < 6; ++i) {
		types[i] = new SuperWeaponTypeClass(names[i]); // kept
		ini.WriteString(names[i], "SW.TimerVisibility", words[i]);
	}
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G11VPLAIN"); // kept
	HouseClass & me = *new HouseClass; // kept
	HouseClass & pal = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass; // kept
	me.ArrayIndex = 20;
	pal.ArrayIndex = 21;
	foe.ArrayIndex = 22;
	me.Allies = 1u << 21;
	pal.Allies = 1u << 20;
	HouseClass * const current = HouseClass::CurrentPlayer;
	int const observer = SessionClass::Instance.MultiplayerObserver;
	SessionClass::Instance.MultiplayerObserver = 0;
	HouseClass::CurrentPlayer = &me;
	SuperClass super{};
	auto sees = [&](int index, HouseClass * owner) {
		super.Type = index < 0 ? &plain : types[index];
		super.Owner = owner;
		return Library::Gamma11::Timer_Visible(&super);
	};

	Read(Library::Id::Gamma10, ini, {types[0], types[1], types[2], types[3], types[4], types[5], &plain});
	Check("gamma10: everyone sees", sees(0, &foe) && sees(1, &foe));

	Read(Library::Id::Gamma11, ini, {types[0], types[1], types[2], types[3], types[4], types[5], &plain});
	Check("none: not even the owner", !sees(0, &me));
	Check("owner: the owner only", sees(1, &me) && !sees(1, &pal) && !sees(1, &foe));
	Check("allies: an ally's, not one's own", !sees(2, &me) && sees(2, &pal) && !sees(2, &foe));
	Check("team: one's own and an ally's", sees(3, &me) && sees(3, &pal) && !sees(3, &foe));
	Check("enemies: an enemy's only", !sees(4, &me) && !sees(4, &pal) && sees(4, &foe));
	Check("all and unset: everyone", sees(5, &foe) && sees(-1, &foe));
	SessionClass::Instance.MultiplayerObserver = 1;
	Check("an observer: allied to all", sees(2, &foe) && !sees(4, &foe));
	SessionClass::Instance.MultiplayerObserver = observer;
	HouseClass::CurrentPlayer = current;
	Library::Clear();
}

void TestSpeakDelays()
{
	CCINIClass ini;
	ini.WriteString("AudioVisual", "StealthSpeakDelay", "1.0");
	int const frame = Unsorted::CurrentFrame;
	using Library::Gamma11::Detection_Speaks;

	Read(Library::Id::Gamma10, ini, {});
	Unsorted::CurrentFrame = 1000;
	Check("gamma10: every time", Detection_Speaks(1) && Detection_Speaks(1));

	Read(Library::Id::Gamma11, ini, {});
	Check("the first speaks", Detection_Speaks(1));
	Unsorted::CurrentFrame = 1500;
	Check("within a minute (900 frames): quiet", !Detection_Speaks(1));
	Check("subterranean, no delay: speaks", Detection_Speaks(2) && Detection_Speaks(2));
	Unsorted::CurrentFrame = 1900;
	Check("a minute on: speaks", Detection_Speaks(1));
	Library::Gamma11::Scenario_Cleared();
	Unsorted::CurrentFrame = 1901;
	Check("a new scenario: speaks", Detection_Speaks(1));
	Unsorted::CurrentFrame = frame;
	Library::Clear();
}

void TestFakeOf()
{
	UnitTypeClass & fake = *new UnitTypeClass("G11FFAKE"); // kept
	fake.Cost = 100;
	UnitTypeClass & real = *new UnitTypeClass("G11FREAL"); // kept
	real.Cost = 1000;
	UnitTypeClass & lost = *new UnitTypeClass("G11FLOST"); // kept
	lost.Cost = 200;
	CCINIClass ini;
	ini.WriteString("G11FFAKE", "FakeOf", "G11FREAL");
	ini.WriteString("G11FLOST", "FakeOf", "G11FNOWHERE");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G11FHOME"); // kept
	FakeUnit decoy;
	decoy.Type = &fake;
	decoy.Owner = &house;
	FakeUnit stray;
	stray.Type = &lost;
	stray.Owner = &house;
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (UnitTypeClass * type : {&fake, &real, &lost}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	read(Library::Id::Gamma10);
	CheckIs("gamma10: its own price", Library::Gamma11::Shown_Cost(&decoy, &house), fake.GetActualCost(&house));

	read(Library::Id::Gamma11);
	Check("FakeOf=", Library::Gamma11::Fake_Of(&fake) == &real);
	CheckIs("the real one's price", Library::Gamma11::Shown_Cost(&decoy, &house), real.GetActualCost(&house));
	CheckIs("an unknown name: its own", Library::Gamma11::Shown_Cost(&stray, &house), lost.GetActualCost(&house));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestTargeting();
	TestCurtainPick();
	TestGather();
	TestTimers();
	TestSpeakDelays();
	TestFakeOf();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
