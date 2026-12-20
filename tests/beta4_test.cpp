// Library Beta 4 to Beta 6 (NPatch Extended on SE and AE, NPSE 2.0): their
// choosing and series, and NPExt's first keys: the cloak sounds (14), the
// cyclic gattling (6), the prism delays by rank (7), TurretROT= (25) and
// the experience rules (2, 5, 22: passengers, mind control, spawned
// aircraft and their carrier). The hooks (TechnoClass::Cloak and Uncloak,
// GattlingRateUp, BuildingClass::FireLaser, UnitClass's constructor,
// RegisterDestruction) are checked by the code review. Then batch 2
// (TestBatch2) batch 3 (TestBatch3),
// batch 4 (TestBatch4), batch 5 (TestBatch5*),
// batch 6 (TestBatch6), batch 7 (TestBatch7),
// batch 8 (TestBatch8), batch 9 (TestBatch9),
// batch 10 (TestBatch10), batch 11 (TestBatch11), batch 12 (TestBatch12),
// batch 13 (TestBatch13), batch 14 (TestBatch14), batch 15 (TestBatch15),
// batch 16 (TestBatch16), batch 17 (TestBatch17), batch 18 (TestBatch18),
// batch 19 (TestBatch19), batch 20 (TestBatch20), batch 21 (TestBatch21),
// batch 22 (TestBatch22), batch 23 (TestBatch23), batch 24 (TestBatch24),
// batch 25 (TestBatch25), batch 26 (TestBatch26), batch 27 (TestBatch27),
// batch 28 (TestBatch28), batch 29 (TestBatch29), batch 30 (TestBatch30),
// batch 31 (TestBatch31), batch 32 (TestBatch32), batch 33 (TestBatch33),
// batch 34 (TestBatch34), batch 35 (TestBatch35) and batch 36 (TestBatch36).

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "bullet/bulletclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/alpha4.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "spawn/spawnmanagerclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

void TestChoosing()
{
	Library::Clear();
	Library::Select(Library::Id::Beta4);
	Check("beta4: series 4, SE's, not AE's", Library::Beta_Series() == 4 && Library::Alpha_Series() == 8
		&& Library::Beta2::In_Series() && !Library::Beta3::In_Series() && Library::Beta4::In_Series()
		&& Library::Beta4::Line() && !Library::Beta4::NPSE2());
	Library::Select(Library::Id::Beta5);
	Check("beta5: AE's and NPExt's", Library::Beta_Series() == 5 && Library::Beta2::In_Series()
		&& Library::Beta3::In_Series() && Library::Beta4::In_Series() && Library::Beta4::Line());
	Library::Select(Library::Id::Beta6);
	Check("beta6: SE's, NPExt's restated only", Library::Beta_Series() == 6 && Library::Beta2::In_Series()
		&& !Library::Beta3::In_Series() && !Library::Beta4::In_Series() && Library::Beta4::Line()
		&& Library::Beta4::NPSE2());
	Library::Select(Library::Id::Beta3);
	Check("beta3: not NPExt", Library::Beta3::In_Series() && !Library::Beta4::Line());
	Check("named", Library::Find("Beta4") == Library::Id::Beta4 && Library::Find("Beta5") == Library::Id::Beta5
		&& Library::Find("Beta6") == Library::Id::Beta6 && std::strcmp(Library::Name(Library::Id::Beta6), "Beta6") == 0);
	Library::Clear();
	Check("cleared: none", Library::Beta_Series() == 0 && !Library::Beta4::Line());
}

// Batch 2: animation Warhead= (9), AIBasePlanningCount= (12; NPSE 2.0's
// AIPlanningCount=), the death-weapon suppressions (15), Explodes= on
// aircraft (19), DoesntAffectEnemies= (24), fixes 5, 40, 41 and 92, and
// NPSE 2.0's old main menu.
void TestBatch2()
{
	static HouseTypeClass sideType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &sideType;
	theirs.Type = &sideType;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	WarheadTypeClass & quiet = *new WarheadTypeClass("B4QUIET");   // kept
	WarheadTypeClass & gentle = *new WarheadTypeClass("B4GENTLE"); // kept
	WarheadTypeClass & toxic = *new WarheadTypeClass("B4TOXIC");   // kept
	WarheadTypeClass & flame = *new WarheadTypeClass("B4FLAME");   // kept
	toxic.Poison = true;
	WeaponTypeClass & toxicGun = *new WeaponTypeClass("B4TOXICGUN"); // kept
	WeaponTypeClass & plainGun = *new WeaponTypeClass("B4PLAINGUN"); // kept
	toxicGun.Warhead = &toxic;
	plainGun.Warhead = &flame;
	AnimTypeClass & fire = *new AnimTypeClass("B4FIRE");   // kept
	AnimTypeClass & smoke = *new AnimTypeClass("B4SMOKE"); // kept
	fire.Warhead = &toxic;
	AircraftTypeClass & bomber = *new AircraftTypeClass("B4BOMBER"); // kept
	AircraftTypeClass & glider = *new AircraftTypeClass("B4GLIDER"); // kept
	bomber.Explodes = true;
	UnitTypeClass & boomType = *new UnitTypeClass("B4BOOM");     // kept
	UnitTypeClass & hunterType = *new UnitTypeClass("B4HUNTER"); // kept
	UnitTypeClass & safeType = *new UnitTypeClass("B4SAFE");     // kept
	boomType.Explodes = true;
	safeType.ImmuneToPoison = true;
	hunterType.GetWeapon(0)->WeaponType = &toxicGun;
	hunterType.GetWeapon(1)->WeaponType = &plainGun;
	hunterType.VoicePrimaryWeaponAttack = 5;
	hunterType.VoiceSecondaryWeaponAttack = 6;
	hunterType.VoiceSecondaryEliteWeaponAttack = -1;
	InfantryTypeClass & manType = *new InfantryTypeClass("B4MAN"); // kept
	BuildingTypeClass & yardType = *new BuildingTypeClass("B4YARD");   // kept
	BuildingTypeClass & limitType = *new BuildingTypeClass("B4LIMIT"); // kept
	BuildingTypeClass & wallType = *new BuildingTypeClass("B4WALL");   // kept
	limitType.BuildLimit = 2;

	CCINIClass rules;
	rules.WriteString("B4QUIET", "SuppressesInfantryDeathWeapon", "yes");
	rules.WriteString("B4QUIET", "SuppressesVehiclesDeathWeapon", "yes");
	rules.WriteString("B4GENTLE", "DoesntAffectEnemies", "yes");
	rules.WriteString("B4YARD", "AIBasePlanningCount", "3");
	rules.WriteString("B4YARD", "AIPlanningCount", "2");
	rules.WriteString("B4LIMIT", "AIBasePlanningCount", "5");
	rules.WriteString("B4LIMIT", "AIPlanningCount", "5");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		for (WarheadTypeClass * warhead : {&quiet, &gentle, &toxic, &flame}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
		for (BuildingTypeClass * type : {&yardType, &limitType, &wallType}) {
			Library::Read_Techno_Type(type, &rules);
		}
		Library::Beta2::Read_Main_Menu_Key(&rules);
	};
	auto count = [](DynamicVectorClass<BuildingTypeClass *> const & order, BuildingTypeClass const * type) {
		int found = 0;
		for (int i = 0; i < order.Count; ++i) {
			found += order.Items[i] == type ? 1 : 0;
		}
		return found;
	};
	auto plan = [&]() {
		DynamicVectorClass<BuildingTypeClass *> order;
		order.AddItem(&wallType);
		order.AddItem(&yardType);
		order.AddItem(&limitType);
		order.AddItem(&wallType);
		Library::Beta4::Add_Planning_Counts(&mine, order);
		int const counts[] = {count(order, &yardType), count(order, &limitType), count(order, &wallType), order.Count};
		bool const first = order.Items[0] == &wallType && order.Items[1] == &yardType;
		order.Clear();
		return std::vector<int>{counts[0], counts[1], counts[2], counts[3], first ? 1 : 0};
	};

	FakeUnit hunter;
	hunter.Type = &hunterType;
	hunter.Owner = &mine;
	FakeUnit safe;
	safe.Type = &safeType;
	safe.Owner = &theirs;
	FakeUnit enemy;
	enemy.Type = &hunterType;
	enemy.Owner = &theirs;
	FakeInfantry man;
	man.Type = &manType;
	man.Owner = &theirs;

	Library::Clear();
	read();
	Check("unchosen: the fallback warhead", Library::Beta4::Anim_Warhead(&fire, &flame) == &flame);
	Check("unchosen: aircraft crash", !Library::Beta4::Explodes_In_Air(&bomber));
	Library::Beta4::Set_Killing_Warhead(&quiet);
	Check("unchosen: the death weapon fires", !Library::Beta4::Death_Weapon_Suppressed(&man));
	Library::Beta4::Set_Killing_Warhead(nullptr);
	Check("unchosen: enemies hurt", !Library::Beta4::Spares_Enemy(&gentle, &mine, &theirs));
	Check("unchosen: any target", !Library::Beta4::Cannot_Affect(&hunter, &safe, 0));
	Check("unchosen: gamemd's curtain rule", !Library::Beta4::Curtain_Untargetable());
	Check("unchosen: gamemd's voice", Library::Beta4::Attack_Voice(&hunterType, 0, false, 5) == 5);
	Check("unchosen: gamemd's prism modifier", Library::Beta4::Prism_Support_Modifier(10000, false) == 10000);
	Check("unchosen: gamemd's plan", plan() == std::vector<int>{1, 1, 2, 4, 1});

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id != Library::Id::Beta6;
		Check("anim: its own warhead", Library::Beta4::Anim_Warhead(&fire, &flame) == &toxic);
		Check("anim: none, the fallback", Library::Beta4::Anim_Warhead(&smoke, &flame) == &flame);
		Check("explodes: aircraft only", Library::Beta4::Explodes_In_Air(&bomber)
			&& !Library::Beta4::Explodes_In_Air(&glider) && !Library::Beta4::Explodes_In_Air(&boomType));
		Library::Beta4::Set_Killing_Warhead(&quiet);
		Check("suppressed: infantry", Library::Beta4::Death_Weapon_Suppressed(&man));
		Check("suppressed: vehicles in NPSE 2.0 only", Library::Beta4::Death_Weapon_Suppressed(&enemy) == !npext);
		Library::Beta4::Set_Killing_Warhead(&gentle);
		Check("another warhead: fires", !Library::Beta4::Death_Weapon_Suppressed(&man));
		Library::Beta4::Set_Killing_Warhead(nullptr);
		Check("no killing blow: fires", !Library::Beta4::Death_Weapon_Suppressed(&man));
		Check("spares: an enemy", Library::Beta4::Spares_Enemy(&gentle, &mine, &theirs));
		Check("spares: not its own house", !Library::Beta4::Spares_Enemy(&gentle, &mine, &mine));
		Check("spares: not without the key", !Library::Beta4::Spares_Enemy(&quiet, &mine, &theirs));
		Check("cannot affect: poison on the immune", Library::Beta4::Cannot_Affect(&hunter, &safe, 0));
		Check("cannot affect: poison on others", !Library::Beta4::Cannot_Affect(&hunter, &enemy, 0));
		Check("secondary: refused after the primary, NPExt's", Library::Beta4::Cannot_Affect(&hunter, &safe, 1) == npext);
		Check("curtain: NPExt's", Library::Beta4::Curtain_Untargetable() == npext);
		Check("voice: no primary voice, NPExt's", Library::Beta4::Attack_Voice(&hunterType, 0, false, 5) == (npext ? -1 : 5));
		Check("voice: elite secondary falls back, NPExt's",
			Library::Beta4::Attack_Voice(&hunterType, 1, true, -1) == (npext ? 6 : -1));
		Check("prism modifier: kept without the key", Library::Beta4::Prism_Support_Modifier(10000, false) == 100
			&& Library::Beta4::Prism_Support_Modifier(10000, true) == 10000);
		std::vector<int> const planned = plan();
		Check("plan: the yard's count", planned[0] == (npext ? 3 : 2));
		Check("plan: NPExt keeps to BuildLimit", planned[1] == (npext ? 2 : 5));
		Check("plan: others alone, the first ones first", planned[2] == 2 && planned[4] == 1
			&& planned[3] == 4 + planned[0] - 1 + planned[1] - 1);
		Check("menu: NPSE 2.0's old one by default", Library::Beta2::Use_New_Main_Menu() == npext);
	}
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Select(Library::Id::Beta4);
	Check("prism modifier: with Ares's, once", Library::Beta4::Prism_Support_Modifier(
		Library::Gamma1::Prism_Support_Modifier(10000, false), false) == 100);
	Library::Clear();
	CCINIClass::INI_Rules = saved;
}

// Batch 3: NPatch Extended's fixes that Ares made too (Gamma 1's code
// asks Beta4::Fix), fix 18's prism support and fix 67's thresholds.
void TestBatch3()
{
	static HouseTypeClass sideType;
	HouseClass & mine = *new HouseClass; // kept
	mine.Type = &sideType;
	BuildingTypeClass & factoryA = *new BuildingTypeClass("B4FACTA"); // kept
	BuildingTypeClass & factoryB = *new BuildingTypeClass("B4FACTB"); // kept
	factoryA.Factory = AbstractType::UnitType;
	factoryB.Factory = AbstractType::UnitType;
	BuildingTypeClass & towerType = *new BuildingTypeClass("B4TOWER"); // kept
	FakeBuilding a;
	a.Type = &factoryA;
	a.Owner = &mine;
	FakeBuilding b;
	b.Type = &factoryB;
	b.Owner = &mine;
	FakeBuilding tower;
	tower.Type = &towerType;
	tower.Owner = &mine;
	InfantryTypeClass & sealType = *new InfantryTypeClass("B4SEAL"); // kept
	FakeInfantry seal;
	seal.Type = &sealType;
	seal.Owner = &mine;
	seal.InOpenToppedTransport = true;
	UnitTypeClass & lifted = *new UnitTypeClass("B4LIFTED"); // kept
	FakeUnit tank;
	tank.Type = &lifted;
	tank.Owner = &mine;
	tank.IsBeingManipulated = true;
	FakeUnit chrono;
	chrono.Type = &lifted;
	chrono.Owner = &mine;

	Library::Clear();
	Check("unchosen: no NPExt fix", !Library::Beta4::Fix(9) && !Library::Beta4::Fix(18));
	Check("unchosen: gamemd's", !Library::Gamma1::Skip_Cloaked_Targets() && Library::Gamma1::May_Guard(nullptr)
		&& !Library::Gamma1::Shares_Load(&a, &b) && !Library::Gamma1::Riding(&seal)
		&& !Library::Gamma1::Centred_Drop(&tank) && !Library::Gamma1::Hush_Move_Sound(&tank)
		&& Library::Gamma1::Temporal_Gains(&chrono, &tank));
	tower.CurrentMission = Mission::Selling;
	Check("unchosen: a tower on sale supports", !Library::Beta4::Prism_Cannot_Support(&tower));
	Check("unchosen: the float threshold", Library::Beta4::Verses_Threshold(0.02, 0.5) == 0.5);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5}) {
		Library::Clear();
		Library::Select(id);
		Check("NPExt: every fix", Library::Beta4::Fix(1) && Library::Beta4::Fix(67) && Library::Beta4::Fix(99)
			&& !Library::Beta4::Fix(0) && !Library::Beta4::Fix(100));
		Check("NPExt: Ares's same fixes", Library::Gamma1::Skip_Cloaked_Targets() && !Library::Gamma1::May_Guard(nullptr)
			&& Library::Gamma1::Shares_Load(&a, &b) && Library::Gamma1::Riding(&seal)
			&& Library::Gamma1::Centred_Drop(&tank) && Library::Gamma1::Hush_Move_Sound(&tank)
			&& !Library::Gamma1::Temporal_Gains(&chrono, &tank));
		Check("NPExt: the exact threshold", Library::Beta4::Verses_Threshold(0.02, 0.5) == 0.02);
		tower.CurrentMission = Mission::Selling;
		Check("prism: on sale, no support", Library::Beta4::Prism_Cannot_Support(&tower));
		tower.CurrentMission = Mission::Construction;
		Check("prism: being built, no support", Library::Beta4::Prism_Cannot_Support(&tower));
		tower.CurrentMission = Mission::Guard;
		Check("prism: on guard, supports", !Library::Beta4::Prism_Cannot_Support(&tower));
	}
	Library::Clear();
	Library::Select(Library::Id::Beta6);
	Check("NPSE 2.0: its list", Library::Beta4::Fix(18) && Library::Beta4::Fix(51) && Library::Beta4::Fix(93)
		&& !Library::Beta4::Fix(9) && !Library::Beta4::Fix(67) && !Library::Beta4::Fix(86));
	Check("NPSE 2.0: the listed ones only", !Library::Gamma1::Skip_Cloaked_Targets() && Library::Gamma1::Riding(&seal)
		&& Library::Gamma1::Centred_Drop(&tank) && !Library::Gamma1::Shares_Load(&a, &b));
	Check("NPSE 2.0: the float threshold", Library::Beta4::Verses_Threshold(0.02, 0.5) == 0.5);
	tower.CurrentMission = Mission::Selling;
	Check("NPSE 2.0: prism fix 18", Library::Beta4::Prism_Cannot_Support(&tower));
	Library::Clear();
}

// Batch 4: the screen shake (10) and fix 79.
void TestBatch4()
{
	static TacticalClass tactical;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	RectangleStruct const savedView = DSurface::ViewBounds;
	WarheadTypeClass & rumble = *new WarheadTypeClass("B4RUMBLE"); // kept
	rumble.ShakeXlo = 4;
	rumble.ShakeXhi = 4;
	rumble.ShakeYlo = 6;
	rumble.ShakeYhi = 6;
	WarheadTypeClass & localHead = *new WarheadTypeClass("B4NEAR"); // kept
	localHead.ShakeYlo = 3;
	localHead.ShakeYhi = 3;
	WeaponTypeClass & cannon = *new WeaponTypeClass("B4CANNON"); // kept
	cannon.Warhead = &rumble;
	BuildingTypeClass & keep = *new BuildingTypeClass("B4KEEP"); // kept
	keep.Strength = 4096;
	UnitTypeClass & truck = *new UnitTypeClass("B4TRUCK"); // kept
	truck.Strength = 4096;
	CCINIClass rules;
	rules.WriteString("B4NEAR", "IsLocalShake", "yes");
	rules.WriteString("B4RUMBLE", "WeaponShakeXlo", "2");
	rules.WriteString("B4RUMBLE", "WeaponShakeXhi", "2");
	rules.WriteString("B4RUMBLE", "FireShakeYlo", "7");
	rules.WriteString("B4RUMBLE", "FireShakeYhi", "7");
	rules.WriteString("General", "ShakeXlo", "1");
	rules.WriteString("General", "ShakeXhi", "1");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Read_General(&rules);
		Library::Read_Warhead_Type(&rumble, &rules);
		Library::Read_Warhead_Type(&localHead, &rules);
	};
	int const savedThreshold = RulesClass::Instance->ShakeScreen;
	RulesClass::Instance->ShakeScreen = 64;
	CoordStruct const at{2560, 2560, 0};
	FakeBuilding fort;
	fort.Type = &keep;
	fort.Location = at;
	FakeUnit van;
	van.Type = &truck;
	van.Location = at;
	auto reset = []() {
		MapClass::Instance.ScreenShakeX = 0;
		MapClass::Instance.ScreenShakeY = 0;
	};
	auto shaken = [](int x, int y) {
		return MapClass::Instance.ScreenShakeX == x && MapClass::Instance.ScreenShakeY == y;
	};
	auto view = [&](bool shown) {
		TacticalClass::Instance = shown ? &tactical : nullptr;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		tactical.TacticalPos = Point2D{-10000, 0};
	};

	view(true);
	Library::Clear();
	read();
	reset();
	Library::Beta4::Warhead_Shake(&rumble, at);
	Library::Beta4::Fire_Shake(&van, &cannon);
	Library::Beta4::Destroyed_Shake(&fort);
	Check("unchosen: no shake", shaken(0, 0) && Library::Beta4::Shake_Here(&localHead, at) && !Library::Beta4::Clear_Shake());

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id != Library::Id::Beta6;
		view(false);
		reset();
		Library::Beta4::Warhead_Shake(&rumble, at);
		Check("super weapon warhead: its shake", shaken(4, 6));
		reset();
		Library::Beta4::Warhead_Shake(&localHead, at);
		Check("local, not in view: none", shaken(0, 0) && !Library::Beta4::Shake_Here(&localHead, at));
		reset();
		Library::Beta4::Destroyed_Shake(&fort);
		Check("destroyed out of view: none", shaken(0, 0));
		view(true);
		Check("local, in view: shakes", Library::Beta4::Shake_Here(&localHead, at));
		reset();
		Library::Beta4::Fire_Shake(&van, &cannon);
		Check("fired: NPExt's local weapon shake, NPSE 2.0's fire shake", npext ? shaken(2, 0) : shaken(0, 7));
		reset();
		Library::Beta4::Destroyed_Shake(&fort);
		Check("destroyed building: NPExt's 3 log2 12 - 2 log2 6, NPSE 2.0's [General]", npext ? shaken(0, 24) : shaken(1, 0));
		reset();
		Library::Beta4::Destroyed_Shake(&van);
		Check("destroyed vehicle: NPSE 2.0's only", npext ? shaken(0, 0) : shaken(1, 0));
		RulesClass::Instance->ShakeScreen = 0;
		reset();
		Library::Beta4::Destroyed_Shake(&fort);
		Check("ShakeScreen 0: none", shaken(0, 0));
		RulesClass::Instance->ShakeScreen = 64;
		keep.Strength = 64;
		reset();
		Library::Beta4::Destroyed_Shake(&fort);
		Check("Strength at ShakeScreen: NPSE 2.0's only", npext ? shaken(0, 0) : shaken(1, 0));
		keep.Strength = 4096;
		Check("fix 79: NPExt's", Library::Beta4::Clear_Shake() == npext);
	}
	reset();
	Library::Clear();
	RulesClass::Instance->ShakeScreen = savedThreshold;
	CCINIClass::INI_Rules = saved;
	TacticalClass::Instance = savedTactical;
	DSurface::ViewBounds = savedView;
}

// Batch 5: the EMP (3, 3a; NPSE 2.0's ImmuneToEMP=, EMP_PROOF,
// EMPulsePower=).
void TestBatch5()
{
	static HouseTypeClass sideType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &sideType;
	theirs.Type = &sideType;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	WarheadTypeClass & pulse = *new WarheadTypeClass("B4PULSE"); // kept
	pulse.EMEffect = true;
	pulse.CellSpread = 2.0f;
	pulse.PercentAtMax = 0.5f;
	pulse.AffectsAllies = true;
	for (double & verse : pulse.Verses) {
		verse = 1.0;
	}
	pulse.Verses[2] = 0.5;
	WarheadTypeClass & bang = *new WarheadTypeClass("B4BANG"); // kept
	UnitTypeClass & tankType = *new UnitTypeClass("B4ETANK");     // kept
	UnitTypeClass & heavyType = *new UnitTypeClass("B4EHEAVY");   // kept
	UnitTypeClass & beastType = *new UnitTypeClass("B4EBEAST");   // kept
	UnitTypeClass & npextType = *new UnitTypeClass("B4EHARD");    // kept
	UnitTypeClass & npse2Type = *new UnitTypeClass("B4EIMMUNE");  // kept
	for (UnitTypeClass * type : {&tankType, &heavyType, &beastType, &npextType, &npse2Type}) {
		type->Organic = false;
		type->Armor = 0;
	}
	heavyType.Armor = 2;
	beastType.Organic = true;
	InfantryTypeClass & manType = *new InfantryTypeClass("B4EMAN");   // kept
	InfantryTypeClass & borgType = *new InfantryTypeClass("B4EBORG"); // kept
	InfantryTypeClass & vetType = *new InfantryTypeClass("B4EVET");   // kept
	borgType.Cyborg = true;
	vetType.Cyborg = true;
	BuildingTypeClass & plantType = *new BuildingTypeClass("B4EPLANT"); // kept
	BuildingTypeClass & wallType = *new BuildingTypeClass("B4EWALL");   // kept
	plantType.Powered = true;
	plantType.Power = 100;
	wallType.Powered = false;

	CCINIClass rules;
	rules.WriteString("B4EHARD", "EMPHardened", "yes");
	rules.WriteString("B4EIMMUNE", "ImmuneToEMP", "yes");
	rules.WriteString("B4EVET", "VeteranAbilities", "STRONGER, EMP_PROOF");
	rules.WriteString("General", "EMPulsePower", "yes");
	rules.WriteString("General", "EMPulsePowerTime", "600");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Read_General(&rules);
		Library::Read_Warhead_Type(&pulse, &rules);
		Library::Read_Warhead_Type(&bang, &rules);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tankType, &heavyType, &beastType,
				&npextType, &npse2Type, &manType, &borgType, &vetType, &plantType, &wallType}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	int const x = 10 * 256 + 128;
	CoordStruct const hit{x, x, 0};
	FakeUnit tank;
	FakeUnit heavy;
	FakeUnit beast;
	FakeUnit hard;
	FakeUnit immune;
	FakeUnit mid;
	FakeUnit edge;
	FakeUnit gone;
	FakeInfantry man;
	FakeInfantry borg;
	FakeInfantry vet;
	tank.Type = &tankType;
	heavy.Type = &heavyType;
	beast.Type = &beastType;
	hard.Type = &npextType;
	immune.Type = &npse2Type;
	mid.Type = &tankType;
	edge.Type = &tankType;
	gone.Type = &tankType;
	man.Type = &manType;
	borg.Type = &borgType;
	vet.Type = &vetType;
	vet.Veterancy = VeterancyStruct(1.0f);
	std::vector<TechnoClass *> const all{&tank, &heavy, &beast, &hard, &immune, &mid, &edge, &gone, &man, &borg, &vet};
	for (TechnoClass * techno : all) {
		techno->IsAlive = true;
		techno->InLimbo = false;
		techno->Health = 100;
		techno->Owner = &theirs;
		techno->Location = hit;
	}
	mid.Location = CoordStruct{x + 256, x, 0};
	edge.Location = CoordStruct{x + 512, x, 0};
	gone.Location = CoordStruct{x + 768, x, 0};
	auto reset = [&]() {
		for (TechnoClass * techno : all) {
			techno->EMPLockRemaining = 0;
		}
		theirs.PowerBlackoutTimer.Start(0);
	};

	Library::Clear();
	read();
	reset();
	Check("unchosen: no EMP here", !Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, &mine) && tank.EMPLockRemaining == 0
		&& !Library::Beta4::Emp_Dark(&tank));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		reset();
		bool const npext = id != Library::Id::Beta6;
		Check("emp: in place of the damage", Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, &mine));
		Check("emp: a vehicle, the damage's length", tank.EMPLockRemaining == 100);
		Check("emp: Verses= halves it", heavy.EMPLockRemaining == 50);
		Check("emp: Organic=yes vehicles not", beast.EMPLockRemaining == 0);
		Check("emp: hardened by the series' key", hard.EMPLockRemaining == (npext ? 0u : 100u)
			&& immune.EMPLockRemaining == (npext ? 100u : 0u));
		Check("emp: PercentAtMax= by distance", mid.EMPLockRemaining == 75 && edge.EMPLockRemaining == 50
			&& gone.EMPLockRemaining == 0);
		Check("emp: organic infantry not, cyborgs yes", man.EMPLockRemaining == 0 && borg.EMPLockRemaining == 100);
		Check("emp: EMP_PROOF by rank, NPSE 2.0's", vet.EMPLockRemaining == (npext ? 100u : 0u));
		Check("emp: drawn dark", Library::Beta4::Emp_Dark(&tank) && !Library::Beta4::Emp_Dark(&beast));
		tank.EMPLockRemaining = 300;
		Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, &mine);
		Check("emp: the longer lock kept", tank.EMPLockRemaining == 300);
		Check("emp: not without EMEffect=", !Library::Beta4::Emp_Blast(hit, 100, nullptr, &bang, &mine));
		Check("emp: RockPatch's pulse gives way", !Library::Alpha4::Pulse(&pulse, hit, 100, nullptr));
		reset();
		pulse.AffectsAllies = false;
		Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, &theirs);
		Check("emp: AffectsAllies=no spares its own", tank.EMPLockRemaining == 0);
		pulse.AffectsAllies = true;
	}
	reset();
	Library::Clear();
	Check("unchosen: RockPatch's pulse unchosen too", !Library::Alpha4::Pulse(&pulse, hit, 100, nullptr));
	CCINIClass::INI_Rules = saved;
}

// Batch 5's buildings: Powered=yes ones are switched off, NPSE 2.0's
// EMPulsePower= blacks out a power plant's owner.
void TestBatch5Buildings()
{
	static HouseTypeClass sideType;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.Type = &sideType;
	theirs.ArrayIndex = 1;
	WarheadTypeClass & pulse = *new WarheadTypeClass("B4PULSE2"); // kept
	pulse.EMEffect = true;
	pulse.CellSpread = 3.0f;
	pulse.PercentAtMax = 1.0f;
	pulse.AffectsAllies = true;
	for (double & verse : pulse.Verses) {
		verse = 1.0;
	}
	BuildingTypeClass & plantType = *new BuildingTypeClass("B4EPLANT2"); // kept
	BuildingTypeClass & wallType = *new BuildingTypeClass("B4EWALL2");   // kept
	plantType.Powered = true;
	plantType.Power = 100;
	plantType.InvisibleInGame = true; // switched off without its anims
	wallType.Powered = false;
	CCINIClass rules;
	rules.WriteString("General", "EMPulsePower", "yes");
	rules.WriteString("General", "EMPulsePowerTime", "600");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	int const x = 20 * 256 + 128;
	CoordStruct const hit{x, x, 0};
	FakeBuilding plant;
	FakeBuilding wall;
	plant.Type = &plantType;
	wall.Type = &wallType;
	for (FakeBuilding * building : {&plant, &wall}) {
		building->IsAlive = true;
		building->InLimbo = false;
		building->Health = 100;
		building->Owner = &theirs;
		building->Location = hit;
	}
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		plant.EMPLockRemaining = 0;
		wall.EMPLockRemaining = 0;
		theirs.PowerBlackoutTimer.Start(0);
		Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, nullptr);
		Check("emp: a Powered=yes building", plant.EMPLockRemaining > 0);
		Check("emp: not an unpowered one", wall.EMPLockRemaining == 0);
		Check("emp: NPSE 2.0's blackout", theirs.PowerBlackoutTimer.GetTimeLeft() == (id == Library::Id::Beta6 ? 600 : 0));
	}
	plant.EMPLockRemaining = 0;
	Library::Clear();
	CCINIClass::INI_Rules = saved;
}

// Batch 6: ScatterRadius= (11), IsFlatExplosion= and the 3D blast (16),
// UseRippleEffect= (17), BombParachute= (21), bunker penetration (23);
// NPSE 2.0's AirDamageSettings=.
void TestBatch6()
{
	BulletTypeClass & flak = *new BulletTypeClass("B4FLAK");   // kept
	BulletTypeClass & plain = *new BulletTypeClass("B4PLAIN"); // kept
	flak.Inaccurate = true;
	flak.FlakScatter = true;
	plain.Inaccurate = true;
	WarheadTypeClass & flat = *new WarheadTypeClass("B4FLAT");     // kept
	WarheadTypeClass & round = *new WarheadTypeClass("B4ROUND");   // kept
	WarheadTypeClass & high = *new WarheadTypeClass("B4HIGH");     // kept
	WarheadTypeClass & open = *new WarheadTypeClass("B4OPEN");     // kept
	WarheadTypeClass & piercer = *new WarheadTypeClass("B4PIERCE"); // kept
	WarheadTypeClass & clearer = *new WarheadTypeClass("B4CLEAR");  // kept
	BuildingTypeClass & bunkerType = *new BuildingTypeClass("B4BUNKER"); // kept
	BuildingTypeClass & reactorType = *new BuildingTypeClass("B4REACT"); // kept
	reactorType.InfantryAbsorb = true;
	InfantryTypeClass & giType = *new InfantryTypeClass("B4GI"); // kept
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept: unchecked reads need a house
	side.Type = &sideType;
	CCINIClass rules;
	rules.WriteString("B4FLAK", "ScatterRadius", "2.5");
	rules.WriteString("B4PLAIN", "ScatterRadius", "2.5");
	rules.WriteString("B4FLAT", "IsFlatExplosion", "yes");
	rules.WriteString("B4ROUND", "UseRippleEffect", "yes");
	rules.WriteString("B4HIGH", "AirDamageSettings", "yes");
	rules.WriteString("B4HIGH", "AirDamageThreshold", "100");
	rules.WriteString("B4OPEN", "AirDamageSettings", "yes");
	rules.WriteString("B4OPEN", "AirExplosion", "yes");
	rules.WriteString("B4PIERCE", "BunkerPenetrationLevel", "2");
	rules.WriteString("B4CLEAR", "BunkerPenetrationLevel", "-2");
	rules.WriteString("B4BUNKER", "BunkerProtectionLevel", "1");
	auto read = [&]() {
		Library::Read_Bullet_Type(&flak, &rules);
		Library::Read_Bullet_Type(&plain, &rules);
		for (WarheadTypeClass * warhead : {&flat, &round, &high, &open, &piercer, &clearer}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
		Library::Read_Techno_Type(&bunkerType, &rules);
		Library::Read_Techno_Type(&reactorType, &rules);
	};

	Library::Clear();
	read();
	Check("unchosen: no scatter radius", Library::Beta4::Scatter_Radius(&flak) == 0);
	Check("unchosen: gamemd's air rule", !Library::Beta4::Damages_Air(&round, 0, false)
		&& Library::Beta4::Damages_Air(&flat, 50, true) && Library::Beta4::Blast_Height(10) == 10);

	AnimTypeClass & bomb = *new AnimTypeClass("B4BOMBCHUTE"); // kept
	AnimTypeClass & chute = *new AnimTypeClass("B4CHUTE");    // kept
	AnimTypeClass * const savedBomb = RulesClass::Instance->BombParachute;
	RulesClass::Instance->BombParachute = &bomb;
	FakeUnit tank;
	FakeInfantry man;
	Check("unchosen: a vehicle's chute as gamemd's", Library::Beta4::Vehicle_Parachute(&tank, &chute) == &chute);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id != Library::Id::Beta6;
		Check("scatter: ScatterRadius= in leptons", Library::Beta4::Scatter_Radius(&flak) == 640);
		Check("scatter: not without FlakScatter=", Library::Beta4::Scatter_Radius(&plain) == 0);
		if (npext) {
			Check("npext: every blast reaches aircraft", Library::Beta4::Damages_Air(&round, -50, false));
			Check("npext: not a flat one", !Library::Beta4::Damages_Air(&flat, 500, true));
			Check("npext: the height three times", Library::Beta4::Blast_Height(100) == 300);
			Check("npext: a vehicle under BombParachute=", Library::Beta4::Vehicle_Parachute(&tank, &chute) == &bomb
				&& Library::Beta4::Vehicle_Parachute(&man, &chute) == &chute);
		} else {
			Check("npse2: no flat rule, gamemd's", !Library::Beta4::Damages_Air(&flat, 500, false)
				&& Library::Beta4::Damages_Air(&round, 0, true) && Library::Beta4::Blast_Height(100) == 100);
			Check("npse2: from AirDamageThreshold= up", !Library::Beta4::Damages_Air(&high, 99, true)
				&& Library::Beta4::Damages_Air(&high, 100, false));
			Check("npse2: AirExplosion=", Library::Beta4::Damages_Air(&open, -10, false));
			Check("npse2: the vehicle's chute as gamemd's", Library::Beta4::Vehicle_Parachute(&tank, &chute) == &chute);
		}
		int const blasts = IonBlastClass::Array.Count;
		CoordStruct const where{5 * 256, 5 * 256, 0};
		Library::Beta4::Make_Ripple(&round, where);
		Library::Beta4::Make_Ripple(&flat, where);
		Check("ripple: UseRippleEffect= only", IonBlastClass::Array.Count == blasts + 1);
		while (IonBlastClass::Array.Count > blasts) {
			delete IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
		}

		FakeBuilding bunker;
		bunker.Type = &bunkerType;
		bunker.Owner = &side;
		FakeInfantry first;
		FakeInfantry second;
		FakeInfantry third;
		for (FakeInfantry * soldier : {&first, &second, &third}) {
			soldier->Type = &giType;
			soldier->Owner = &side;
			soldier->Health = 100;
			bunker.Occupants.AddItem(soldier);
		}
		bunker.FiringOccupantIndex = 2;
		Library::Beta4::Penetrate(&bunker, &round, nullptr);
		Check("bunker: level 0 does not pierce 1", bunker.Occupants.Count == 3);
		Library::Beta4::Penetrate(&bunker, &piercer, nullptr);
		Check("bunker: 2 over 1 kills the last in", npext ? bunker.Occupants.Count == 2 && third.UnInits == 1
				&& bunker.FiringOccupantIndex == 0 : bunker.Occupants.Count == 3);
		Library::Beta4::Penetrate(&bunker, &clearer, nullptr);
		Check("bunker: -2 kills them all", npext ? bunker.Occupants.Count == 0 && first.UnInits == 1
				&& second.UnInits == 1 : bunker.Occupants.Count == 3);
		FakeBuilding reactor;
		reactor.Type = &reactorType;
		reactor.Owner = &side;
		FakeInfantry fuel;
		fuel.Type = &giType;
		fuel.Owner = &side;
		reactor.Occupants.AddItem(&fuel);
		Library::Beta4::Penetrate(&reactor, &clearer, nullptr);
		Check("bunker: not a Bio Reactor", reactor.Occupants.Count == 1 && fuel.UnInits == 0);
		reactor.Occupants.Clear();
		bunker.Occupants.Clear();
	}
	RulesClass::Instance->BombParachute = savedBomb;
	Library::Clear();
}

// Batch 7: Cluster= (20; NPSE 2.0's row). The bomblets are counted as the
// class factory is asked for them (as gamma6_splits_test).
ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
int bombletsAsked = 0;

long Count_Bomblet(ClassID const &, void ** out)
{
	++bombletsAsked;
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL: none made
}

void TestBatch7()
{
	BulletTypeClass & bomblet = *new BulletTypeClass("B4BOMBLET"); // kept
	WeaponTypeClass & payload = *new WeaponTypeClass("B4PAYLOAD"); // kept
	payload.Projectile = &bomblet;
	payload.Damage = 10;
	payload.Speed = 40;
	BulletTypeClass & burst = *new BulletTypeClass("B4BURST");   // kept: Airburst=yes, Cluster= 1
	BulletTypeClass & nine = *new BulletTypeClass("B4NINE");     // kept: Airburst=yes, Cluster=9
	BulletTypeClass & chain = *new BulletTypeClass("B4CHAIN");   // kept: Airburst=no, an AirburstWeapon=
	BulletTypeClass & shell = *new BulletTypeClass("B4SHELL");   // kept: no AirburstWeapon=, Cluster=3
	for (BulletTypeClass * type : {&burst, &nine, &chain}) {
		type->AirburstWeapon = &payload;
	}
	burst.Airburst = true;
	nine.Airburst = true;
	nine.Cluster = 9;
	chain.Cluster = 2;
	shell.Cluster = 3;
	Platform_RegisterComClass(BulletClassId, Count_Bomblet);
	FakeBullet bullet;
	bullet.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0x400};
	auto const spawn = [&](BulletTypeClass & type) {
		bullet.Type = &type;
		bombletsAsked = 0;
		return Library::Beta4::Cluster_Burst(&bullet);
	};

	Library::Clear();
	Check("unchosen: gamemd's airburst", !spawn(burst) && bombletsAsked == 0
		&& Library::Beta4::Detonations(&chain) == 2 && !Library::Beta4::Bursts(&chain));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("cluster: Cluster=1, one bomblet", spawn(burst) && bombletsAsked == 1);
		Check("cluster: Cluster=9, gamemd's nine", spawn(nine) && bombletsAsked == 9);
		if (npext) {
			Check("npext: an AirburstWeapon= fires without Airburst=", Library::Beta4::Bursts(&chain)
				&& spawn(chain) && bombletsAsked == 2);
			Check("npext: it goes off once", Library::Beta4::Detonations(&chain) == 1);
		} else {
			Check("npse2: Airburst=yes still needed", !Library::Beta4::Bursts(&chain) && !spawn(chain)
				&& bombletsAsked == 0 && Library::Beta4::Detonations(&chain) == 2);
		}
		Check("cluster: no AirburstWeapon=, gamemd's Cluster=", !spawn(shell) && bombletsAsked == 0
			&& Library::Beta4::Detonations(&shell) == 3);
	}
	Library::Clear();
	Platform_ClearComClasses();
}

// Batch 8: vehicle-to-vehicle deploy (1) and AlternateOnWaterArt= (18).
void TestBatch8()
{
	UnitTypeClass & tankType = *new UnitTypeClass("B4DTANK");   // kept: deploys into B4DTANK2
	UnitTypeClass & otherType = *new UnitTypeClass("B4DTANK2"); // kept: deploys back
	UnitTypeClass & plainType = *new UnitTypeClass("B4DPLAIN"); // kept: gamemd's simple deploy
	UnitTypeClass & apcType = *new UnitTypeClass("B4DAPC");     // kept: AlternateOnWaterArt=yes
	UnitTypeClass & boatType = *new UnitTypeClass("B4DBOAT");   // kept: the APC's water art
	for (UnitTypeClass * type : {&tankType, &otherType, &plainType, &apcType, &boatType}) {
		type->Strength = 100;
	}
	tankType.IsSimpleDeployer = true;
	otherType.IsSimpleDeployer = true;
	plainType.IsSimpleDeployer = true;
	tankType.UnloadingClass = &otherType;
	otherType.UnloadingClass = &tankType;
	apcType.UnloadingClass = &boatType;
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	CCINIClass rules;
	rules.WriteString("B4DTANK", "TrueConversion", "yes");
	rules.WriteString("B4DTANK", "DeployFacing", "2");
	rules.WriteString("B4DTANK2", "TrueConversion", "yes");
	rules.WriteString("B4DTANK2", "DeployingFacing", "-2");
	rules.WriteString("B4DAPC", "AlternateOnWaterArt", "yes");
	auto read = [&]() {
		for (UnitTypeClass * type : {&tankType, &otherType, &plainType, &apcType, &boatType}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeUnit unit;
	unit.Type = &tankType;
	unit.Owner = &side;
	unit.Health = 50;
	FakeUnit plain;
	plain.Type = &plainType;
	plain.Owner = &side;
	FakeUnit apc;
	apc.Type = &apcType;
	apc.Owner = &side;
	apc.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{4, 4});
	LandType const land = cell->Land;

	Library::Clear();
	read();
	unit.Deployed = true;
	Check("unchosen: no conversion", !Library::Beta4::Deploy_Converted(&unit) && unit.Type == &tankType
		&& unit.Deployed && Library::Beta4::Deploy_Sound(&unit) && Library::Beta4::Deploy_Facing(&unit) == -1);
	cell->Land = LandType::Water;
	Check("unchosen: no water art", Library::Beta4::Water_Art(&apc) == nullptr);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		unit.Type = &tankType;
		unit.Deployed = true;
		unit.Health = 50;
		if (id == Library::Id::Beta6) {
			Check("npse2: no TrueConversion=", !Library::Beta4::Deploy_Converted(&unit) && unit.Type == &tankType
				&& Library::Beta4::Water_Art(&apc) == nullptr && Library::Beta4::Deploy_Facing(&unit) == -1);
			continue;
		}
		Check("deploy: the sound not on each frame", !Library::Beta4::Deploy_Sound(&unit)
			&& Library::Beta4::Deploy_Sound(&plain));
		Check("deploy: DeployFacing= read", Library::Beta4::Deploy_Facing(&unit) == 2
			&& Library::Beta4::Jumpjet_Turns(&unit) && Library::Beta4::Jumpjet_Deploy_Dir(&unit, 160) == 64);
		DirStruct facing = unit.PrimaryFacing.Current();
		facing.Raw = 0;
		unit.PrimaryFacing.SetCurrent(facing);
		unit.Deploying = false;
		Check("deploy: turning to it first", Library::Beta4::Deploy_Turn(&unit) == 1 && unit.Deploying);
		facing.Raw = static_cast<unsigned short>(64 << 8);
		unit.PrimaryFacing.SetCurrent(facing);
		Check("deploy: facing it, ready", Library::Beta4::Deploy_Turn(&unit) == 0 && !unit.Deploying);
		Check("deploy: no facing given, no say", Library::Beta4::Deploy_Turn(&plain) == -1);
		Check("deploy: becomes its UnloadingClass=", Library::Beta4::Deploy_Converted(&unit) && unit.Type == &otherType
			&& !unit.Deployed && unit.Health == 50);
		Check("deploy: no sound of the new type that frame", !Library::Beta4::Deploy_Sound(&unit));
		Check("deploy: DeployingFacing=-2, a jumpjet lands as it is", !Library::Beta4::Jumpjet_Turns(&unit)
			&& Library::Beta4::Jumpjet_Deploy_Dir(&unit, 160) == 160);
		unit.Deployed = true;
		Check("deploy: and back by its own keys", Library::Beta4::Deploy_Converted(&unit) && unit.Type == &tankType);
		plain.Deployed = true;
		Check("deploy: gamemd's simple deploy kept", !Library::Beta4::Deploy_Converted(&plain) && plain.Deployed);
		tankType.UnloadingClass = nullptr;
		unit.Deployed = true;
		Check("deploy: no UnloadingClass=, stays deployed", !Library::Beta4::Deploy_Converted(&unit)
			&& unit.Type == &tankType && unit.Deployed);
		tankType.UnloadingClass = &otherType;
		cell->Land = LandType::Clear;
		Check("water art: not on land", Library::Beta4::Water_Art(&apc) == nullptr);
		cell->Land = LandType::Water;
		Check("water art: its UnloadingClass= on water", Library::Beta4::Water_Art(&apc) == &boatType
			&& Library::Beta4::Water_Art(&plain) == nullptr);
	}
	cell->Land = land;
	Library::Clear();
}

// Batch 9: AI production (4), AI superweapon target values (13), burst
// delays and FLHs (8).
void TestBatch9()
{
	static HouseTypeClass sideType;
	HouseClass & house = *new HouseClass; // kept
	house.Type = &sideType;
	BuildingTypeClass & factoryType = *new BuildingTypeClass("B4AIWF"); // kept
	factoryType.Factory = AbstractType::UnitType;
	BuildingTypeClass & templeType = *new BuildingTypeClass("B4AITEMPLE"); // kept
	templeType.IsTemple = true;
	BuildingTypeClass & oddType = *new BuildingTypeClass("B4AIODD"); // kept: special value 4
	FakeBuilding first;
	FakeBuilding second;
	for (FakeBuilding * factory : {&first, &second}) {
		factory->Type = &factoryType;
		factory->Owner = &house;
		house.Buildings.AddItem(factory);
	}
	FactoryClass * const busy = reinterpret_cast<FactoryClass *>(&sideType); // only compared with null
	first.Factory = busy;
	UnitTypeClass & limited = *new UnitTypeClass("B4AILIMIT"); // kept
	limited.BuildLimit = 0;

	WeaponTypeClass & gun = *new WeaponTypeClass("B4BGUN"); // kept
	gun.Burst = 3;
	gun.ROF = 50;
	WeaponTypeClass & single = *new WeaponTypeClass("B4BSINGLE"); // kept
	single.Burst = 1;
	single.ROF = 40;
	UnitTypeClass & gunnerType = *new UnitTypeClass("B4BGUNNER"); // kept
	gunnerType.Weapon[0].WeaponType = &gun;
	gunnerType.Weapon[1].WeaponType = &single;
	gunnerType.AlternativeFLH[2] = CoordStruct{10, 20, 30};
	FakeUnit gunner;
	gunner.Type = &gunnerType;
	gunner.Owner = &house;

	CCINIClass rules;
	rules.WriteString("General", "DisableAIParallelProduction", "yes");
	rules.WriteString("General", "EnableAIBuildLimitation", "yes");
	rules.WriteString("General", "AIIonCannonSpecialOneValue", "10,20,30");
	rules.WriteString("General", "AIIonCannonSpecialTwoValue", "5");
	rules.WriteString("B4AITEMPLE", "AISWTargetingSpecialValue", "2");
	rules.WriteString("B4AIODD", "AISWTargetingSpecialValue", "4");
	rules.WriteString("B4BGUNNER", "UseROFAsBurstDelays", "yes");
	rules.WriteString("B4BGUNNER", "UseAlternateFLH", "yes");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&factoryType, &templeType, &oddType,
				&limited, &gunnerType}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	int value = -1;
	CoordStruct offset{0, 0, 0};

	Library::Clear();
	read();
	gunner.CurrentBurstIndex = 1;
	Check("unchosen: gamemd's AI and bursts", !Library::Beta4::Parallel_Blocked(&second)
		&& !Library::Beta4::Special_Target_Value(&templeType, 1, &value) && Library::Beta4::Old_Special_Targets()
		&& Library::Beta4::Burst_Delay(&gunner, &gun) == -1 && !Library::Beta4::Alternate_FLH(&gunner, 0, &offset));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id == Library::Id::Beta4;
		Check("ai: one factory of a kind at a time", Library::Beta4::Parallel_Blocked(&second) == npext);
		first.Factory = nullptr;
		Check("ai: none busy, it may", !Library::Beta4::Parallel_Blocked(&second));
		first.Factory = busy;
		Check("ai: no positive BuildLimit=, no say", !Library::Beta4::At_Build_Limit(&house, &limited));
		value = -1;
		Check("ai: AISWTargetingSpecialValue=2 by difficulty", Library::Beta4::Special_Target_Value(&templeType, 1, &value)
			== npext && value == (npext ? 5 : -1));
		Check("ai: 4 is none", !Library::Beta4::Special_Target_Value(&oddType, 0, &value));
		Check("ai: IsTemple= no longer rated", Library::Beta4::Old_Special_Targets() != npext);
		gunner.CurrentBurstIndex = 1;
		Check("burst: the ROF between shots", Library::Beta4::Burst_Delay(&gunner, &gun) == (npext ? 50 : -1));
		gunner.CurrentBurstIndex = 0;
		Check("burst: not before the first", Library::Beta4::Burst_Delay(&gunner, &gun) == -1);
		gunner.CurrentBurstIndex = 5;
		Check("burst: only BurstDelay0= to 3='s", Library::Beta4::Burst_Delay(&gunner, &gun) == -1);
		gunner.CurrentBurstIndex = 1;
		Check("burst: Burst= above 1 only", Library::Beta4::Burst_Delay(&gunner, &single) == -1);
		gunner.CurrentBurstIndex = 7;
		offset = CoordStruct{0, 0, 0};
		Check("flh: shot 7, AlternateFLH2", Library::Beta4::Alternate_FLH(&gunner, 0, &offset) == npext
			&& (npext ? offset.X == 10 && offset.Y == 20 && offset.Z == 30 : offset.X == 0));
		Check("flh: not for a one-shot weapon", !Library::Beta4::Alternate_FLH(&gunner, 1, &offset));
	}
	CCINIClass map;
	map.WriteString("General", "AIIonCannonSpecialOneValue", "7");
	Library::Clear();
	Library::Select(Library::Id::Beta4);
	read();
	Library::Read_General(&map);
	value = -1;
	rules.WriteString("B4AITEMPLE", "AISWTargetingSpecialValue", "1");
	Library::Read_Techno_Type(&templeType, &rules);
	Check("ai: a map's list over the rules'", Library::Beta4::Special_Target_Value(&templeType, 2, &value) && value == 7
		&& Library::Beta4::Parallel_Blocked(&second));
	gunner.CurrentBurstIndex = 0;
	first.Factory = nullptr;
	house.Buildings.Clear();
	Library::Clear();
	CCINIClass::INI_Rules = saved;
}

// Batch 10: the selection fixes (15, 24, 46).
void TestBatch10()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	AircraftTypeClass & droneType = *new AircraftTypeClass("B4SDRONE"); // kept
	UnitTypeClass & tankType = *new UnitTypeClass("B4STANK");           // kept
	InfantryTypeClass & manType = *new InfantryTypeClass("B4SMAN");     // kept
	BuildingTypeClass & factoryType = *new BuildingTypeClass("B4SWF");  // kept
	factoryType.Factory = AbstractType::UnitType;
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&droneType, &tankType, &manType, &factoryType}) {
		type->Selectable = true;
	}
	FakeUnit carrier;
	carrier.Type = &tankType;
	carrier.Owner = &side;
	FakeAircraft drone;
	drone.Type = &droneType;
	drone.Owner = &side;
	drone.SpawnOwner = &carrier;
	FakeInfantry man;
	man.Type = &manType;
	man.Owner = &side;
	man.SequenceAnim = Sequence::Die1;
	FakeUnit crasher;
	crasher.Type = &tankType;
	crasher.Owner = &side;
	crasher.IsCrashing = true;
	FakeUnit fresh;
	fresh.Type = &tankType;
	fresh.Owner = &side;
	fresh.InLimbo = false;
	fresh.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	FakeBuilding factory;
	factory.Type = &factoryType;
	factory.Owner = &side;
	factory.SetLinkCount(1);
	factory.RadioLinks.Items[0] = &fresh;
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{6, 6});
	ObjectClass * const first = cell->FirstObject;
	cell->FirstObject = &factory;
	bool const active = Game::IsActive;
	Game::IsActive = true;

	Library::Clear();
	Check("unchosen: all selectable", !Library::Beta4::Unselectable(&drone) && !Library::Beta4::Unselectable(&man)
		&& !Library::Beta4::Unselectable(&crasher) && !Library::Beta4::Unselectable(&fresh));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 15: a spawned aircraft", Library::Beta4::Unselectable(&drone) && !drone.CanBeSelectedNow());
		Check("fix 15: its carrier is", !Library::Beta4::Unselectable(&carrier));
		Check("fix 46: dying infantry (NPExt's)", Library::Beta4::Unselectable(&man) == npext);
		Check("fix 46: crashing (NPExt's)", Library::Beta4::Unselectable(&crasher) == npext);
		Check("fix 24: still in its factory", Library::Beta4::Unselectable(&fresh));
		factory.RadioLinks.Items[0] = nullptr;
		Check("fix 24: out of contact, selectable", !Library::Beta4::Unselectable(&fresh));
		factory.RadioLinks.Items[0] = &fresh;
	}
	Library::Clear();
	factory.RadioLinks.Items[0] = nullptr;
	cell->FirstObject = first;
	Game::IsActive = active;
}

// Batch 11: mind control and slave fixes (61, 62/63, 64, 68, 70, 94).
void TestBatch11()
{
	static HouseTypeClass sideType;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass;  // kept
	HouseClass & third = *new HouseClass;  // kept
	for (HouseClass * house : {&player, &enemy, &third}) {
		house->Type = &sideType;
	}
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	UnitTypeClass & vehicleType = *new UnitTypeClass("B4MVEH"); // kept
	FakeUnit clone;
	FakeUnit fortress;
	FakeUnit craft;
	FakeUnit victim;
	for (FakeUnit * unit : {&clone, &fortress, &craft, &victim}) {
		unit->Type = &vehicleType;
		unit->Owner = &enemy;
	}
	clone.Transporter = &fortress;
	fortress.Transporter = &craft;
	craft.Location = CoordStruct{3000, 4000, 0};
	FakeAnim ring;
	victim.MindControlRingAnim = &ring;

	Library::Clear();
	craft.IsSelected = true;
	CoordStruct from{1, 2, 3};
	Library::Beta4::Link_From(&clone, &from);
	victim.CloakState = 2;
	Library::Beta4::Ring_Cloak(&victim);
	Check("unchosen: gamemd's", !Library::Beta4::Controller_Enters() && !Library::Beta4::Carrier_Selected(&clone)
		&& from.X == 1 && !ring.Invisible && Library::Beta4::Hears_Mind_Cleared(&clone, &victim, &third)
		&& Library::Beta4::Liberating_House(nullptr, &player) == nullptr);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 61: a controller enters a transport", Library::Beta4::Controller_Enters() == npext);
		craft.IsSelected = true;
		Check("fix 63: the outer carrier selected", Library::Beta4::Carrier_Selected(&clone) == npext);
		craft.IsSelected = false;
		Check("fix 63: none selected", !Library::Beta4::Carrier_Selected(&clone));
		from = CoordStruct{1, 2, 3};
		Library::Beta4::Link_From(&clone, &from);
		Check("fix 62: drawn from the outer carrier", npext ? from.X == 3000 && from.Y == 4000 : from.X == 1);
		from = CoordStruct{1, 2, 3};
		Library::Beta4::Link_From(&fortress, &from);
		Check("fix 62: one transport, gamemd's place", from.X == 1);
		ring.Invisible = false;
		victim.CloakState = 2;
		Library::Beta4::Ring_Cloak(&victim);
		Check("fix 64: cloaked, no ring", ring.Invisible == npext);
		victim.CloakState = 0;
		Library::Beta4::Ring_Cloak(&victim);
		Check("fix 64: uncloaked, the ring again", !ring.Invisible);
		Check("fix 70: not for a third house", Library::Beta4::Hears_Mind_Cleared(&clone, &victim, &third) == !npext);
		Check("fix 70: the first owner hears it", Library::Beta4::Hears_Mind_Cleared(&clone, &victim, &player));
		Check("fix 94: the attacking house", Library::Beta4::Liberating_House(nullptr, &player) == &player);
		FakeUnit building;
		building.Type = &vehicleType;
		Library::Beta4::Free_Captured(&building);
		Check("fix 68: nothing to free, nothing done", building.MindControlledBy == nullptr);
	}
	Library::Clear();
	victim.MindControlRingAnim = nullptr;
	clone.Transporter = nullptr;
	fortress.Transporter = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
}

// Batch 12: firing fixes (13, 44, 59, 91).
void TestBatch12()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	UnitTypeClass & copterType = *new UnitTypeClass("B4COPTER"); // kept
	UnitTypeClass & balloonType = *new UnitTypeClass("B4BALLOON"); // kept
	balloonType.BalloonHover = true;
	UnitTypeClass & sonicType = *new UnitTypeClass("B4SONICV"); // kept
	sonicType.VeteranAbilities.Flags[4] = true;
	WeaponTypeClass & wave = *new WeaponTypeClass("B4WAVE"); // kept
	wave.ROF = 100;
	AircraftTypeClass & missileType = *new AircraftTypeClass("B4CMISL"); // kept
	missileType.MissileSpawn = true;
	AircraftTypeClass & fighterType = *new AircraftTypeClass("B4FIGHTR"); // kept
	FakeUnit carrier;
	carrier.Type = &sonicType;
	carrier.Owner = &side;
	carrier.Veterancy.Veterancy = 2.0f;
	FakeAircraft missile;
	missile.Type = &missileType;
	missile.Owner = &side;
	FakeAircraft fighter;
	fighter.Type = &fighterType;
	fighter.Owner = &side;
	double const savedRof = RulesClass::Instance->VeteranROF;
	RulesClass::Instance->VeteranROF = 0.5;

	Library::Clear();
	Library::Beta4::Suicide_Begins(&carrier);
	Library::Beta4::Missile_Rank(&carrier, &missile);
	Check("unchosen: gamemd's", !Library::Beta4::Crash_Death_Weapon(&copterType) && !Library::Beta4::Suicided(&carrier)
		&& Library::Beta4::Particle_Rof(&carrier, &wave) == 100 && missile.Veterancy.Veterancy == 0.0f);
	Library::Beta4::Suicide_Ends();

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 13: a helicopter's DeathWeapon (NPSE 2.0's too)", Library::Beta4::Crash_Death_Weapon(&copterType));
		Check("fix 13: a balloon's as before", !Library::Beta4::Crash_Death_Weapon(&balloonType));
		Library::Beta4::Suicide_Begins(&carrier);
		Check("fix 44: the suicide marked", Library::Beta4::Suicided(&carrier) == npext);
		Check("fix 44: another not", !Library::Beta4::Suicided(&missile));
		Library::Beta4::Suicide_Ends();
		Check("fix 44: over after the damage", !Library::Beta4::Suicided(&carrier));
		carrier.Veterancy.Veterancy = 1.0f;
		Check("fix 59: the veteran bonus", Library::Beta4::Particle_Rof(&carrier, &wave) == (npext ? 50 : 100));
		carrier.Veterancy.Veterancy = 0.0f;
		Check("fix 59: none for a rookie", Library::Beta4::Particle_Rof(&carrier, &wave) == 100);
		carrier.Veterancy.Veterancy = 2.0f;
		missile.Veterancy.Veterancy = 0.0f;
		Library::Beta4::Missile_Rank(&carrier, &missile);
		Check("fix 91: the missile elite", missile.Veterancy.Veterancy == (npext ? 2.0f : 0.0f));
		Library::Beta4::Missile_Rank(&carrier, &fighter);
		Check("fix 91: a fighter not", fighter.Veterancy.Veterancy == 0.0f);
	}
	Library::Clear();
	RulesClass::Instance->VeteranROF = savedRof;
}

// Batch 13: small base fixes (17, 65, 71, 76, 81).
void TestBatch13()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & yardType = *new BuildingTypeClass("B4YARD"); // kept
	yardType.Naval = true;
	yardType.Strength = 1000;
	BuildingTypeClass & plantType = *new BuildingTypeClass("B4PLANT"); // kept
	plantType.Strength = 1000;
	BuildingTypeClass & postType = *new BuildingTypeClass("B4POST"); // kept
	postType.Insignificant = true;
	UnitTypeClass & squidType = *new UnitTypeClass("B4SQUID"); // kept
	squidType.Organic = true;
	UnitTypeClass & tankType = *new UnitTypeClass("B4TANKP"); // kept
	FakeBuilding yard;
	yard.Type = &yardType;
	yard.Owner = &side;
	FakeBuilding plant;
	plant.Type = &plantType;
	plant.Owner = &side;
	FakeBuilding post;
	post.Type = &postType;
	post.Owner = &side;
	FakeUnit tanya;
	tanya.Type = &tankType;
	tanya.Owner = &side;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	plant.Health = 500;

	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Water_Rally(&yard) && !Library::Beta4::Reaches_Half(&plant, 10)
		&& !Library::Beta4::Plant_Skips(&squidType) && !Library::Beta4::Campaign_Super_Weapons()
		&& !Library::Beta4::C4_Alarm(&plant, &tanya));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 17: a shipyard's rally on water", Library::Beta4::Water_Rally(&yard) == npext);
		Check("fix 17: another factory's as before", !Library::Beta4::Water_Rally(&plant));
		plant.Health = 500;
		Check("fix 65: down to exactly half", Library::Beta4::Reaches_Half(&plant, 10) == npext);
		Check("fix 65: already half before", !Library::Beta4::Reaches_Half(&plant, 0));
		plant.Health = 501;
		Check("fix 65: above half", !Library::Beta4::Reaches_Half(&plant, 10));
		Check("fix 71: no discount for a squid", Library::Beta4::Plant_Skips(&squidType) == npext);
		Check("fix 71: a tank's discount", !Library::Beta4::Plant_Skips(&tankType));
		SessionClass::Instance.GameMode = 0;
		Check("fix 76: a campaign has them", Library::Beta4::Campaign_Super_Weapons() == npext);
		SessionClass::Instance.GameMode = 1;
		Check("fix 76: a skirmish's choice stands", !Library::Beta4::Campaign_Super_Weapons());
		Check("fix 81: the C4 announced", Library::Beta4::C4_Alarm(&plant, &tanya) == npext);
		Check("fix 81: not without a planter", !Library::Beta4::C4_Alarm(&plant, nullptr));
		Check("fix 81: not for an insignificant one", !Library::Beta4::C4_Alarm(&post, &tanya));
	}
	Library::Clear();
	SessionClass::Instance.GameMode = savedMode;
}

// Batch 14: defeat fixes (56, 57, 58, 60).
void TestBatch14()
{
	static HouseTypeClass playerType;
	static HouseTypeClass passiveType;
	static HouseTypeClass civilianType;
	SideClass & civilianSide = *new SideClass("Civilian"); // kept
	(void)civilianSide;
	civilianType.SideIndex = SideClass::FindIndex("Civilian");
	passiveType.MultiplayPassive = true;
	HouseClass & loser = *new HouseClass;    // kept
	HouseClass & civilians = *new HouseClass; // kept
	HouseClass & neutral = *new HouseClass;  // kept
	loser.Type = &playerType;
	civilians.Type = &civilianType;
	neutral.Type = &passiveType;
	BuildingTypeClass & churchType = *new BuildingTypeClass("B4CHURCH"); // kept
	churchType.CanBeOccupied = true;
	BuildingTypeClass & derrickType = *new BuildingTypeClass("B4DERRICK"); // kept
	derrickType.Capturable = true;
	BuildingTypeClass & barracksType = *new BuildingTypeClass("B4BARRACK"); // kept
	FakeBuilding church;
	church.Type = &churchType;
	church.Owner = &loser;
	FakeBuilding derrick;
	derrick.Type = &derrickType;
	derrick.Owner = &loser;
	FakeBuilding barracks;
	barracks.Type = &barracksType;
	barracks.Owner = &loser;
	InfantryTypeClass & giType = *new InfantryTypeClass("B4GIDEF"); // kept
	FakeInfantry gi;
	gi.Type = &giType;
	gi.Owner = &loser;
	UnitTypeClass & squidType = *new UnitTypeClass("B4SQUIDD"); // kept
	FakeUnit squid;
	squid.Type = &squidType;
	squid.Owner = &loser;
	HouseClass * houses[3] = {&loser, &civilians, &neutral};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	church.Occupants.AddItem(&gi);
	BuildingClass::Array.AddItem(&church);
	loser.Defeated = true;

	Library::Clear();
	Check("unchosen: gamemd's", Library::Beta4::Neutral_Owner(&church, &loser) == nullptr
		&& !Library::Beta4::Garrison_Alive(&loser) && !Library::Beta4::Squid_Lets_Go(&squid)
		&& !Library::Beta4::No_Base_Plan(&neutral));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		SessionClass::Instance.GameMode = 5;
		Check("fix 56: a garrisoned one to the civilians", Library::Beta4::Neutral_Owner(&church, &loser) == (npext ? &civilians : nullptr));
		Check("fix 56: a tech building too", Library::Beta4::Neutral_Owner(&derrick, &loser) == (npext ? &civilians : nullptr));
		Check("fix 56: a barracks destroyed", Library::Beta4::Neutral_Owner(&barracks, &loser) == nullptr);
		SessionClass::Instance.GameMode = 0;
		Check("fix 56: not in a campaign", Library::Beta4::Neutral_Owner(&church, &loser) == nullptr);
		Check("fix 57: a garrison keeps the player in", Library::Beta4::Garrison_Alive(&loser) == npext);
		Check("fix 57: not another house's", !Library::Beta4::Garrison_Alive(&neutral));
		Check("fix 58: a defeated player's squid lets go", Library::Beta4::Squid_Lets_Go(&squid) == npext);
		loser.Defeated = false;
		Check("fix 58: a living player's holds on", !Library::Beta4::Squid_Lets_Go(&squid));
		loser.Defeated = true;
		Check("fix 60: no base plan for a passive house", Library::Beta4::No_Base_Plan(&neutral) == npext);
		Check("fix 60: a player's as before", !Library::Beta4::No_Base_Plan(&loser));
	}
	Library::Clear();
	BuildingClass::Array.RemoveItem(BuildingClass::Array.Count - 1);
	church.Occupants.Clear();
	loser.Defeated = false;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
}

// Batch 15: the fixes NPSE 2.0 restates (34, 49, 52, 73, 89).
void TestBatch15()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & bunkerType = *new BuildingTypeClass("B4BBUNKER"); // kept
	bunkerType.TechLevel = 5;
	BuildingTypeClass & hutType = *new BuildingTypeClass("B4CIVHUT"); // kept
	hutType.TechLevel = -1;
	FakeBuilding bunker;
	bunker.Type = &bunkerType;
	bunker.Owner = &side;
	bunker.Health = 10;
	FakeBuilding hut;
	hut.Type = &hutType;
	hut.Owner = &side;
	int const savedSuper = DisplayClass::Instance.CurrentSWTypeIndex;

	Library::Clear();
	bunker.CurrentMission = Mission::Construction;
	bunker.IsGattlingSoundPlaying = true;
	Library::Beta4::Sold_Quiet(&bunker);
	DisplayClass::Instance.CurrentSWTypeIndex = 3;
	Library::Beta4::Drop_Super();
	Check("unchosen: gamemd's", !Library::Beta4::Red_Takes(&bunker) && !Library::Beta4::Still_Deploying(&bunker)
		&& !Library::Beta4::Keeps_Occupants(&bunker) && bunker.IsGattlingSoundPlaying
		&& DisplayClass::Instance.CurrentSWTypeIndex == 3);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		Check("fix 34: a red Battle Bunker takes infantry", Library::Beta4::Red_Takes(&bunker));
		Check("fix 34: not a civilian one", !Library::Beta4::Red_Takes(&hut));
		bunker.CurrentMission = Mission::Construction;
		Check("fix 49: still deploying", Library::Beta4::Still_Deploying(&bunker));
		bunker.CurrentMission = Mission::Guard;
		Check("fix 49: deployed", !Library::Beta4::Still_Deploying(&bunker));
		Check("fix 52: a standing one keeps them", Library::Beta4::Keeps_Occupants(&bunker));
		bunker.Health = 0;
		Check("fix 52: a dead one not", !Library::Beta4::Keeps_Occupants(&bunker));
		bunker.Health = 10;
		bunker.IsGattlingSoundPlaying = true;
		Library::Beta4::Sold_Quiet(&bunker);
		Check("fix 73: the Gatling sound stops", !bunker.IsGattlingSoundPlaying);
		DisplayClass::Instance.CurrentSWTypeIndex = 3;
		Library::Beta4::Drop_Super();
		Check("fix 89: the superweapon dropped", DisplayClass::Instance.CurrentSWTypeIndex == -1);
	}
	Library::Clear();
	bunker.IsGattlingSoundPlaying = false;
	DisplayClass::Instance.CurrentSWTypeIndex = savedSuper;
}

// Batch 16: more fixes NPSE 2.0 restates (3, 4, 11, 48).
void TestBatch16()
{
	static HouseTypeClass sideType;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & other = *new HouseClass;  // kept
	player.Type = &sideType;
	other.Type = &sideType;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	SuperWeaponTypeClass & chronoType = *new SuperWeaponTypeClass("B4CHRONO"); // kept
	chronoType.Type = 3;
	SuperWeaponTypeClass & warpType = *new SuperWeaponTypeClass("B4WARP"); // kept
	warpType.Type = 4;
	SuperWeaponTypeClass & nukeType = *new SuperWeaponTypeClass("B4NUKE"); // kept
	nukeType.Type = 0;
	SuperClass & ours = *new SuperClass(&chronoType, &player);    // kept
	SuperClass & theirs = *new SuperClass(&chronoType, &other);   // kept
	int const savedAim = Unsorted::CurrentSWType;
	InfantryTypeClass & paraType = *new InfantryTypeClass("B4PARA"); // kept
	FakeInfantry para;
	para.Type = &paraType;
	para.Owner = &player;
	para.IsFallingDown = true;
	UnitTypeClass & dropType = *new UnitTypeClass("B4DROPV"); // kept
	FakeUnit dropped;
	dropped.Type = &dropType;
	dropped.Owner = &player;
	dropped.IsFallingDown = true;
	BuildingTypeClass & vatType = *new BuildingTypeClass("B4VATS"); // kept
	FakeBuilding vat;
	vat.Type = &vatType;
	vat.Owner = &player;

	Library::Clear();
	Unsorted::CurrentSWType = warpType.GetArrayIndex();
	Check("unchosen: gamemd's", !Library::Beta4::Delete_Stuck_Mutation() && !Library::Beta4::Hold_Drops_Warp(&ours)
		&& Unsorted::CurrentSWType == warpType.GetArrayIndex() && !Library::Beta4::Shrapnel_Skips(&para));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		Check("fix 4: the stuck brute goes", Library::Beta4::Delete_Stuck_Mutation());
		Unsorted::CurrentSWType = warpType.GetArrayIndex();
		Check("fix 11: another house's hold changes nothing", !Library::Beta4::Hold_Drops_Warp(&theirs)
			&& Unsorted::CurrentSWType == warpType.GetArrayIndex());
		Check("fix 11: the player's warp dropped", Library::Beta4::Hold_Drops_Warp(&ours) && Unsorted::CurrentSWType == -1);
		Unsorted::CurrentSWType = nukeType.GetArrayIndex();
		Check("fix 11: another superweapon aimed stays", !Library::Beta4::Hold_Drops_Warp(&ours)
			&& Unsorted::CurrentSWType == nukeType.GetArrayIndex());
		para.IsFallingDown = true;
		Check("fix 48: no shrapnel at a paratrooper", Library::Beta4::Shrapnel_Skips(&para));
		Check("fix 48: a dropped vehicle can be hit", !Library::Beta4::Shrapnel_Skips(&dropped));
		para.IsFallingDown = false;
		Check("fix 48: one on the ground can be hit", !Library::Beta4::Shrapnel_Skips(&para));
		vatType.CreateUnitSound = -1;
		Library::Beta4::Clone_Sound(&vat); // no sound: nothing
	}
	Library::Clear();
	Unsorted::CurrentSWType = savedAim;
	HouseClass::CurrentPlayer = savedPlayer;
}

// Batch 17: fire-and-score fixes (42, 55, 66, 80).
void TestBatch17()
{
	static HouseTypeClass sideType;
	HouseClass & ai = *new HouseClass;    // kept
	HouseClass & human = *new HouseClass; // kept
	HouseClass & victims = *new HouseClass; // kept
	for (HouseClass * house : {&ai, &human, &victims}) {
		house->Type = &sideType;
	}
	human.IsHumanPlayer = true;
	UnitTypeClass & towerType = *new UnitTypeClass("B4PRISMV"); // kept
	FakeUnit tower;
	tower.Type = &towerType;
	tower.Owner = &ai;
	FakeUnit attacker;
	attacker.Type = &towerType;
	attacker.Owner = &victims;
	FakeUnit dead;
	dead.Type = &towerType;
	dead.Owner = &victims;
	dead.IsAlive = false;
	BuildingTypeClass & churchType = *new BuildingTypeClass("B4GARRIS"); // kept
	FakeBuilding garrison;
	garrison.Type = &churchType;
	garrison.Owner = &ai;
	InfantryTypeClass & giType = *new InfantryTypeClass("B4GISCORE"); // kept
	FakeInfantry first;
	FakeInfantry second;
	FakeInfantry third;
	for (FakeInfantry * gi : {&first, &second, &third}) {
		gi->Type = &giType;
		gi->Owner = &ai;
		garrison.Occupants.AddItem(gi);
	}
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;

	Library::Clear();
	tower.Target = &dead;
	Check("unchosen: gamemd's", !Library::Beta4::Keeps_Target(&tower, &attacker)
		&& Library::Beta4::Earner_House(&first, &victims) == &victims && Library::Beta4::Firing_Occupant(&garrison, 0) == 0
		&& Library::Beta4::Dominator_House(&ai, &human) == &human);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		tower.Target = nullptr;
		Check("fix 42: no target, it answers", !Library::Beta4::Keeps_Target(&tower, &attacker));
		tower.Target = &attacker;
		Check("fix 42: its target is the attacker", !Library::Beta4::Keeps_Target(&tower, &attacker));
		tower.Target = &dead;
		Check("fix 42: a dead target is let go", !Library::Beta4::Keeps_Target(&tower, &attacker));
		tower.Owner = &human;
		tower.Target = &attacker;
		Check("fix 42: a human's object as before", !Library::Beta4::Keeps_Target(&tower, &dead));
		tower.Owner = &ai;
		tower.Target = nullptr;
		Check("fix 55: the earner's house", Library::Beta4::Earner_House(&first, &victims) == (npext ? &ai : &victims));
		Check("fix 66: the one before the index fired", Library::Beta4::Firing_Occupant(&garrison, 0) == (npext ? 2 : 0)
			&& Library::Beta4::Firing_Occupant(&garrison, 2) == (npext ? 1 : 2));
		Check("fix 80: the dominator's house", Library::Beta4::Dominator_House(&ai, &human) == (npext ? &ai : &human));
	}
	Library::Clear();
	garrison.Occupants.Clear();
	SessionClass::Instance.GameMode = savedMode;
}

// Batch 18: ground fixes (69, 72, 77).
void TestBatch18()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	UnitTypeClass & boatType = *new UnitTypeClass("B4NOSEA"); // kept
	boatType.NavalTargeting = 6;
	UnitTypeClass & subType = *new UnitTypeClass("B4NOLAND"); // kept
	subType.LandTargeting = 1;
	FakeUnit boat;
	boat.Type = &boatType;
	boat.Owner = &side;
	FakeUnit sub;
	sub.Type = &subType;
	sub.Owner = &side;
	CellClass * const sea = MapClass::Instance.GetCellAt(CellStruct{4, 4});
	CellClass * const shore = MapClass::Instance.GetCellAt(CellStruct{6, 6});
	LandType const seaLand = sea->Land;
	LandType const shoreLand = shore->Land;
	sea->Land = LandType::Water;
	shore->Land = LandType::Clear;
	static TerrainTypeClass treeType;
	static FakeTerrain tree;
	tree.Type = &treeType;
	tree.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	InfantryTypeClass & sealType = *new InfantryTypeClass("B4SEALW"); // kept
	FakeInfantry seal;
	seal.Type = &sealType;
	seal.Owner = &side;
	seal.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};

	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Ground_Illegal(&boat, sea) && !Library::Beta4::Ground_Illegal(&sub, &tree)
		&& !Library::Beta4::No_Prone(&seal));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 72: no open water", Library::Beta4::Ground_Illegal(&boat, sea) == npext);
		Check("fix 72: land as before", !Library::Beta4::Ground_Illegal(&boat, shore));
		Check("fix 77: no tree on land", Library::Beta4::Ground_Illegal(&sub, &tree) == npext);
		Check("fix 77: a land cell as before", !Library::Beta4::Ground_Illegal(&sub, shore));
		seal.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
		Check("fix 69: no prone on water", Library::Beta4::No_Prone(&seal) == npext);
		seal.OnBridge = true;
		Check("fix 69: on a bridge as before", !Library::Beta4::No_Prone(&seal));
		seal.OnBridge = false;
		seal.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		Check("fix 69: on land as before", !Library::Beta4::No_Prone(&seal));
	}
	Library::Clear();
	sea->Land = seaLand;
	shore->Land = shoreLand;
}

// Batch 19: repair and building fixes (31, 32, 53, 95).
void TestBatch19()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & yardType = *new BuildingTypeClass("B4NAVYD"); // kept
	yardType.UnitRepair = true;
	yardType.Naval = true;
	BuildingTypeClass & depotType = *new BuildingTypeClass("B4DEPOT"); // kept
	depotType.UnitRepair = true;
	FakeBuilding yard;
	yard.Type = &yardType;
	yard.Owner = &side;
	FakeBuilding depot;
	depot.Type = &depotType;
	depot.Owner = &side;
	UnitTypeClass & dolphinType = *new UnitTypeClass("B4DOLPH"); // kept
	dolphinType.Organic = true;
	UnitTypeClass & shipType = *new UnitTypeClass("B4DEST"); // kept
	FakeUnit dolphin;
	dolphin.Type = &dolphinType;
	dolphin.Owner = &side;
	FakeUnit ship;
	ship.Type = &shipType;
	ship.Owner = &side;
	AircraftTypeClass & jetType = *new AircraftTypeClass("B4HARR"); // kept
	AircraftTypeClass & rocketType = *new AircraftTypeClass("B4V3RKT"); // kept
	rocketType.MissileSpawn = true;
	FakeAircraft jet;
	jet.Type = &jetType;
	jet.Owner = &side;
	FakeAircraft rocket;
	rocket.Type = &rocketType;
	rocket.Owner = &side;
	BuildingTypeClass & sensorType = *new BuildingTypeClass("B4SENSOR"); // kept
	sensorType.SensorArray = true;
	sensorType.SensorsSight = 9;
	sensorType.CloakRadiusInCells = 4;
	BuildingTypeClass & derrickType = *new BuildingTypeClass("B4DERRICK"); // kept
	derrickType.NeedsEngineer = true;
	derrickType.BuildingAnim[1].Powered = true;
	derrickType.BuildingAnim[2].Powered = false;
	FakeBuilding derrick;
	derrick.Type = &derrickType;
	derrick.Owner = &side;

	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Shipyard_Refuses(&yard, &dolphin) && !Library::Beta4::Aircraft_Self_Heals(&jet)
		&& Library::Beta4::Sensor_Radius(&sensorType) == -1 && !Library::Beta4::Tech_Anim_Down(&derrick, 1));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 31: a shipyard refuses a dolphin", Library::Beta4::Shipyard_Refuses(&yard, &dolphin) == npext);
		Check("fix 31: a ship as before", !Library::Beta4::Shipyard_Refuses(&yard, &ship));
		Check("fix 31: a depot as before", !Library::Beta4::Shipyard_Refuses(&depot, &dolphin));
		Check("fix 32: an aircraft heals", Library::Beta4::Aircraft_Self_Heals(&jet) == npext);
		Check("fix 32: not a MissileSpawn one", !Library::Beta4::Aircraft_Self_Heals(&rocket));
		Check("fix 32: a vehicle is gamemd's own case", !Library::Beta4::Aircraft_Self_Heals(&ship));
		Check("fix 53: the ring is SensorsSight", Library::Beta4::Sensor_Radius(&sensorType) == (npext ? 9 : -1));
		Check("fix 53: another building as before", Library::Beta4::Sensor_Radius(&yardType) == -1);
		derrick.HasEngineer = false;
		Check("fix 95: no engineer, stopped", Library::Beta4::Tech_Anim_Down(&derrick, 1) == npext);
		Check("fix 95: an unpowered slot as before", !Library::Beta4::Tech_Anim_Down(&derrick, 2));
		derrick.HasEngineer = true;
		Check("fix 95: with its engineer, running", !Library::Beta4::Tech_Anim_Down(&derrick, 1));
	}
	Library::Clear();
}

// Batch 20: sensor, erase and pip fixes (12, 39, 88).
void TestBatch20()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & tankType = *new BuildingTypeClass("B4ERASED"); // kept
	FakeBuilding tank;
	tank.Type = &tankType;
	tank.Owner = &side;
	CCINIClass rules;
	rules.WriteString("B4PIPGI", "Strength", "125");
	rules.WriteString("B4PIPSET", "Pip", "red");

	Library::Clear();
	tank.BeingWarpedOut = true;
	Check("unchosen: gamemd's", !Library::Gamma5::Sensors_Tracked() && !Library::Beta4::Erased_Quiet(&tank)
		&& !Library::Beta4::Pip_Kept(&rules, "B4PIPGI", "Pip"));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 12: Ares's sensor tracking", Library::Gamma5::Sensors_Tracked() == npext);
		tank.BeingWarpedOut = true;
		Check("fix 39: no power-off art while erased", Library::Beta4::Erased_Quiet(&tank));
		tank.BeingWarpedOut = false;
		Check("fix 39: an EMP or power loss as before", !Library::Beta4::Erased_Quiet(&tank));
		Check("fix 88: no Pip= keeps the pip", Library::Beta4::Pip_Kept(&rules, "B4PIPGI", "Pip") == npext);
		Check("fix 88: a Pip= is read", !Library::Beta4::Pip_Kept(&rules, "B4PIPSET", "Pip"));
		if (npext) {
			// The reader itself: green (1) kept, not the name at index 1.
			CheckIs("fix 88: the reader keeps green", rules.ReadPip("B4PIPGI", "Pip", 1), 1);
			CheckIs("fix 88: a named pip", rules.ReadPip("B4PIPSET", "Pip", 1), 4);
		}
	}
	Library::Clear();
	CheckIs("unchosen: gamemd's index quirk (green read as yellow)", rules.ReadPip("B4PIPGI", "Pip", 1), 2);
}

// Batch 21: NPSE 2.0's CloakStop=, FireWhileMoving=, SuppressionThreshold=
// and AIBuildWalls=.
void TestBatch21()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	UnitTypeClass & stealthType = *new UnitTypeClass("B6STEALTH"); // kept
	stealthType.Cloakable = true;
	stealthType.CloakStop = true;
	UnitTypeClass & drone = *new UnitTypeClass("B6DRONE"); // kept
	drone.SuppressionThreshold = -1;
	UnitTypeClass & plain = *new UnitTypeClass("B6PLAIN"); // kept
	FakeUnit stealth;
	stealth.Type = &stealthType;
	stealth.Owner = &side;
	FakeUnit parasite;
	parasite.Type = &drone;
	parasite.Owner = &side;
	FakeUnit other;
	other.Type = &plain;
	other.Owner = &side;
	AircraftTypeClass & heliType = *new AircraftTypeClass("B6HELI"); // kept
	FakeAircraft heli;
	heli.Type = &heliType;
	heli.Owner = &side;
	WeaponTypeClass & still = *new WeaponTypeClass("B6STILL"); // kept
	still.FireWhileMoving = false;
	WeaponTypeClass & moving = *new WeaponTypeClass("B6MOVING"); // kept
	CCINIClass rules;
	rules.WriteString("General", "AIBuildWalls", "no");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	Library::Clear();
	Library::Beta4::Read_Ai_General(&rules);
	Check("unchosen: gamemd's", !Library::Beta4::Cloak_Stopped(&stealth) && !Library::Beta4::Parasite_Survives(&parasite)
		&& !Library::Beta4::No_Walls() && !Library::Beta4::Must_Stop(&heli, &still));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		Library::Beta4::Read_Ai_General(&rules);
		Check("CloakStop=: the flag only standing still", Library::Beta4::Cloak_Stopped(&stealth) == npse);
		Check("CloakStop=: another type as before", !Library::Beta4::Cloak_Stopped(&other));
		Check("SuppressionThreshold below 0: the parasite lives", Library::Beta4::Parasite_Survives(&parasite) == npse);
		Check("SuppressionThreshold 0 as before", !Library::Beta4::Parasite_Survives(&other));
		Check("AIBuildWalls=no: no walls", Library::Beta4::No_Walls() == npse);
		Check("FireWhileMoving=: no locomotor, not moving", !Library::Beta4::Must_Stop(&heli, &still));
		Check("FireWhileMoving=yes as before", !Library::Beta4::Must_Stop(&heli, &moving));
	}
	Library::Clear();
	rules.WriteString("General", "AIBuildWalls", "yes");
	Library::Select(Library::Id::Beta6);
	Library::Beta4::Read_Ai_General(&rules);
	Check("AIBuildWalls=yes: walls", !Library::Beta4::No_Walls());
	Library::Clear();
	Library::Beta4::Read_Ai_General(&rules);
	CCINIClass::INI_Rules = saved;
}

// Batch 22: NPSE 2.0's TreeTargeting=, FlyingDeath=, IsCrewed=, CrewEscape=.
void TestBatch22()
{
	WarheadTypeClass & axe = *new WarheadTypeClass("B6AXE"); // kept
	axe.Wood = true;
	WarheadTypeClass & saw = *new WarheadTypeClass("B6SAW"); // kept
	saw.Wood = true;
	WarheadTypeClass & bullet = *new WarheadTypeClass("B6BULLET"); // kept
	WeaponTypeClass & axeWeapon = *new WeaponTypeClass("B6AXEW"); // kept
	axeWeapon.Warhead = &axe;
	WeaponTypeClass & sawWeapon = *new WeaponTypeClass("B6SAWW"); // kept
	sawWeapon.Warhead = &saw;
	WeaponTypeClass & gun = *new WeaponTypeClass("B6GUNW"); // kept
	gun.Warhead = &bullet;
	InfantryTypeClass & flung = *new InfantryTypeClass("B6FLUNG"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("B6CREWED"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("B6UNCREWED"); // kept
	CCINIClass rules;
	rules.WriteString("B6AXE", "TreeTargeting", "yes");
	rules.WriteString("B6BULLET", "TreeTargeting", "yes");
	rules.WriteString("B6FLUNG", "FlyingDeath", "yes");
	rules.WriteString("B6CREWED", "IsCrewed", "yes");
	rules.WriteString("B6CREWED", "CrewEscape", "75%");
	rules.WriteString("B6UNCREWED", "CrewEscape", "10%");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		for (WarheadTypeClass * warhead : {&axe, &saw, &bullet}) {
			Library::Beta4::Read_Warhead_Type(warhead, &rules);
		}
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&flung, &tank, &plain}) {
			Library::Beta4::Read_Techno_Type(type, &rules);
		}
	};

	Library::Clear();
	read();
	Check("unchosen: gamemd's", !Library::Beta4::Tree_Targeting(&gun, false) && Library::Beta4::Tree_Targeting(&gun, true)
		&& !Library::Beta4::Flying_Death(&flung) && Library::Beta4::Crew_Escape(&tank, 0.25) == 0.25);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		read();
		Check("TreeTargeting=yes on a Wood warhead", Library::Beta4::Tree_Targeting(&axeWeapon, false) == npse);
		Check("TreeTargeting left out: the rules'", !Library::Beta4::Tree_Targeting(&sawWeapon, false)
			&& Library::Beta4::Tree_Targeting(&sawWeapon, true));
		Check("Wood=no: never", Library::Beta4::Tree_Targeting(&gun, true) == !npse);
		Check("FlyingDeath=yes", Library::Beta4::Flying_Death(&flung) == npse);
		Check("IsCrewed=yes: its own CrewEscape", Library::Beta4::Crew_Escape(&tank, 0.25) == (npse ? 0.75 : 0.25));
		Check("no IsCrewed: the rules'", Library::Beta4::Crew_Escape(&plain, 0.25) == 0.25);
	}
	Library::Clear();
	read();
	CCINIClass::INI_Rules = saved;
}

// Batch 23: NPSE 2.0's OccupyBuildingRange=, OccupyWeaponRange= and
// DestroyableBridges=.
void TestBatch23()
{
	WeaponTypeClass & far = *new WeaponTypeClass("B6FARGUN"); // kept
	WeaponTypeClass & wild = *new WeaponTypeClass("B6WILDGUN"); // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("B6PLAINGUN"); // kept
	CCINIClass rules;
	rules.WriteString("B6FARGUN", "OccupyWeaponRange", "9");
	rules.WriteString("B6WILDGUN", "OccupyWeaponRange", "400");
	rules.WriteString("General", "OccupyBuildingRange", "11");
	rules.WriteString("CombatDamage", "DestroyableBridges", "yes");
	CCINIClass map;
	map.WriteString("CombatDamage", "DestroyableBridges", "no");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	bool const savedBridges = SessionClass::Instance.Config.BridgeDestruction;
	auto read = [&]() {
		Library::Beta4::Read_General(&rules);
		for (WeaponTypeClass * weapon : {&far, &wild, &plain}) {
			Library::Beta4::Read_Weapon_Type(weapon, &rules);
		}
	};

	Library::Clear();
	read();
	Check("unchosen: gamemd's", Library::Beta4::Occupy_Range(&far, 6) == 6 && Library::Beta4::Occupy_Acquire(6) == 6
		&& Library::Beta4::Bridges_Destroyable(true) && !Library::Beta4::Bridges_Destroyable(false));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		read();
		Check("OccupyWeaponRange=: the weapon's own", Library::Beta4::Occupy_Range(&far, 6) == (npse ? 9 : 6));
		Check("OccupyWeaponRange=: at most 255", Library::Beta4::Occupy_Range(&wild, 6) == (npse ? 255 : 6));
		Check("OccupyWeaponRange= left out: the rules'", Library::Beta4::Occupy_Range(&plain, 6) == 6);
		Check("OccupyBuildingRange=", Library::Beta4::Occupy_Acquire(6) == (npse ? 11 : 6));
		SessionClass::Instance.GameMode = 0;
		Check("DestroyableBridges=yes: the map's [Basic] not asked", Library::Beta4::Bridges_Destroyable(false) == npse);
		SessionClass::Instance.GameMode = 5;
		SessionClass::Instance.Config.BridgeDestruction = false;
		Check("DestroyableBridges=yes: a game set to keep them", !Library::Beta4::Bridges_Destroyable(npse ? true : false));
		SessionClass::Instance.Config.BridgeDestruction = true;
		Library::Beta4::Read_General(&map);
		Check("DestroyableBridges: the map's [CombatDamage] overrides", Library::Beta4::Bridges_Destroyable(true) == !npse);
	}
	Library::Clear();
	read();
	SessionClass::Instance.GameMode = savedMode;
	SessionClass::Instance.Config.BridgeDestruction = savedBridges;
	CCINIClass::INI_Rules = saved;
}

// Batch 24: NPSE 2.0's CloningFacility= and Cloneable= (Ares's cloning).
void TestBatch24()
{
	UnitTypeClass & tank = *new UnitTypeClass("B6CLONETANK"); // kept
	BuildingTypeClass & factory = *new BuildingTypeClass("B6WARFACT"); // kept
	factory.Factory = AbstractType::UnitType;
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	FakeBuilding plant;
	plant.Type = &factory;
	plant.Owner = &side;
	CCINIClass rules;
	rules.WriteString("B6CLONETANK", "BuiltAt", "B6NOWHERE");
	rules.WriteString("B6CLONETANK", "Cloneable", "no");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	Library::Clear();
	Library::Beta4::Read_Techno_Type(&tank, &rules);
	Check("unchosen: gamemd's vats", !Library::Gamma2::Clones());

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		Library::Beta4::Read_Techno_Type(&tank, &rules);
		Check("CloningFacility=: Ares's cloning", Library::Gamma2::Clones() == npse);
		Check("no BuiltAt= (Ares's own key)", Library::Gamma2::Built_At(&tank, &plant));
	}
	Library::Clear();
	CCINIClass::INI_Rules = saved;
}

// Batch 25: NPSE 2.0's AirShrapnelWeapon=, ShrapnelWeapons= and ActiveAttack=.
void TestBatch25()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BulletTypeClass & flak = *new BulletTypeClass("B6AIRFRAG"); // kept
	BulletTypeClass & frag = *new BulletTypeClass("B6ALLFRAG"); // kept
	BulletTypeClass & plain = *new BulletTypeClass("B6NOFRAG"); // kept
	UnitTypeClass & tankType = *new UnitTypeClass("B6ACTIVE"); // kept
	UnitTypeClass & quietType = *new UnitTypeClass("B6PASSIVE"); // kept
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &side;
	FakeUnit quiet;
	quiet.Type = &quietType;
	quiet.Owner = &side;
	CCINIClass rules;
	rules.WriteString("B6AIRFRAG", "AirShrapnelWeapon", "yes");
	rules.WriteString("B6ALLFRAG", "ShrapnelWeapons", "yes");
	rules.WriteString("B6ACTIVE", "ActiveAttack", "yes");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	TypedFakeBullet bullet;
	auto read = [&]() {
		for (BulletTypeClass * type : {&flak, &frag, &plain}) {
			Library::Beta4::Read_Projectile(type, &rules);
		}
		Library::Beta4::Read_Techno_Type(&tankType, &rules);
		Library::Beta4::Read_Techno_Type(&quietType, &rules);
	};

	Library::Clear();
	read();
	bullet.Type = &frag;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("unchosen: gamemd's", !Library::Beta4::Shrapnel_Allowed(&bullet) && !Library::Beta4::Active_Attack(&tank));

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		read();
		bullet.Target = nullptr;
		bullet.Type = &frag;
		Check("ShrapnelWeapons=yes: over anything", Library::Beta4::Shrapnel_Allowed(&bullet) == npse);
		bullet.Type = &flak;
		Check("AirShrapnelWeapon=yes: no target, held as before", !Library::Beta4::Shrapnel_Allowed(&bullet));
		quiet.OnBridge = true;
		bullet.Target = &quiet;
		Check("AirShrapnelWeapon=yes: a bridge counts as air", Library::Beta4::Shrapnel_Allowed(&bullet) == npse);
		quiet.OnBridge = false;
		Check("AirShrapnelWeapon=yes: a ground target as before", !Library::Beta4::Shrapnel_Allowed(&bullet));
		bullet.Type = &plain;
		quiet.OnBridge = true;
		Check("neither key: as before", !Library::Beta4::Shrapnel_Allowed(&bullet));
		quiet.OnBridge = false;
		bullet.Target = nullptr;
		SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
		Check("ActiveAttack=yes in a skirmish", Library::Beta4::Active_Attack(&tank) == npse);
		Check("ActiveAttack left out", !Library::Beta4::Active_Attack(&quiet));
		SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
		Check("ActiveAttack=yes: not in a network game", !Library::Beta4::Active_Attack(&tank));
	}
	bullet.Type = nullptr;
	Library::Clear();
	read();
	SessionClass::Instance.GameMode = savedMode;
	CCINIClass::INI_Rules = saved;
}

// Batch 26: NPSE 2.0's EMP fixes (selection, superweapon power, the
// low-power animation, radar and superweapon buildings as targets).
void TestBatch26()
{
	static HouseTypeClass sideType;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.Type = &sideType;
	theirs.ArrayIndex = 1;
	WarheadTypeClass & pulse = *new WarheadTypeClass("B6PULSE"); // kept
	pulse.EMEffect = true;
	pulse.CellSpread = 3.0f;
	pulse.PercentAtMax = 1.0f;
	pulse.AffectsAllies = true;
	for (double & verse : pulse.Verses) {
		verse = 1.0;
	}
	BuildingTypeClass & radarType = *new BuildingTypeClass("B6RADAR"); // kept
	BuildingTypeClass & superType = *new BuildingTypeClass("B6SUPER"); // kept
	BuildingTypeClass & shedType = *new BuildingTypeClass("B6SHED");   // kept
	for (BuildingTypeClass * type : {&radarType, &superType, &shedType}) {
		type->Powered = false;
		type->InvisibleInGame = true; // switched off without its anims
	}
	radarType.Radar = true;
	superType.SuperWeapon = 0;
	superType.Power = -50;
	shedType.Power = -50; // no superweapon
	UnitTypeClass & tankType = *new UnitTypeClass("B6EMPTANK"); // kept
	int const x = 30 * 256 + 128;
	CoordStruct const hit{x, x, 0};
	FakeBuilding radar;
	FakeBuilding super;
	FakeBuilding shed;
	radar.Type = &radarType;
	super.Type = &superType;
	shed.Type = &shedType;
	for (FakeBuilding * building : {&radar, &super, &shed}) {
		building->IsAlive = true;
		building->InLimbo = false;
		building->Health = 100;
		building->Owner = &theirs;
		building->Location = hit;
	}
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &theirs;
	CCINIClass rules;
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto zero = [&]() {
		for (TechnoClass * techno : std::initializer_list<TechnoClass *>{&radar, &super, &shed, &tank}) {
			techno->EMPLockRemaining = 0;
		}
	};

	Library::Clear();
	tank.EMPLockRemaining = 100;
	super.HasPower = true;
	super.EMPLockRemaining = 100;
	Check("unchosen: an EMPed unit is band-selected as before", !Library::Beta4::Emp_Unpicked(&tank));
	Check("unchosen: superweapon power as before", Library::Beta4::Super_Powered(&super));
	Check("unchosen: no low-power animation", !Library::Beta4::Emp_Low_Power(&super));
	zero();

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		bool const npse = id == Library::Id::Beta6;
		zero();
		theirs.PowerBlackoutTimer.Start(0);
		Library::Beta4::Emp_Blast(hit, 100, nullptr, &pulse, nullptr);
		Check("emp: a Radar=yes building", (radar.EMPLockRemaining > 0) == npse);
		Check("emp: a superweapon building drawing power", (super.EMPLockRemaining > 0) == npse);
		Check("emp: a building drawing power, no superweapon: not", shed.EMPLockRemaining == 0);
		zero();
		Check("not EMPed: band-selected", !Library::Beta4::Emp_Unpicked(&tank));
		tank.EMPLockRemaining = 100;
		Check("EMPed: left out of band selection", Library::Beta4::Emp_Unpicked(&tank) == npse);
		super.HasPower = true;
		Check("superweapon powered", Library::Beta4::Super_Powered(&super));
		super.EMPLockRemaining = 100;
		Check("EMPed: superweapon unpowered", Library::Beta4::Super_Powered(&super) == !npse);
		Check("EMPed: the low-power animation", Library::Beta4::Emp_Low_Power(&super) == npse);
		super.HasPower = false;
		Check("unpowered: unpowered", !Library::Beta4::Super_Powered(&super));
		zero();
	}
	Library::Clear();
	CCINIClass::INI_Rules = saved;
}

// Batch 27: NPSE 2.0's CanBeDetected=.
void TestBatch27()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	UnitTypeClass & ghostType = *new UnitTypeClass("B6GHOST");     // kept
	UnitTypeClass & plainType = *new UnitTypeClass("B6SEEN");      // kept
	BuildingTypeClass & hutType = *new BuildingTypeClass("B6HUT"); // kept
	FakeUnit ghost;
	ghost.Type = &ghostType;
	ghost.Owner = &side;
	FakeUnit plain;
	plain.Type = &plainType;
	plain.Owner = &side;
	FakeBuilding hut;
	hut.Type = &hutType;
	hut.Owner = &side;
	CCINIClass rules;
	rules.WriteString("B6GHOST", "CanBeDetected", "no");
	rules.WriteString("B6HUT", "CanBeDetected", "no");
	rules.WriteString("B6SEEN", "CanBeDetected", "yes");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Beta4::Read_Techno_Type(&ghostType, &rules);
		Library::Beta4::Read_Techno_Type(&plainType, &rules);
		Library::Beta4::Read_Techno_Type(&hutType, &rules);
	};
	Library::Clear();
	read();
	Check("unchosen: detected as before", !Library::Beta4::Undetectable(&ghost));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		read();
		Check("CanBeDetected=no: a vehicle", Library::Beta4::Undetectable(&ghost) == npse);
		Check("CanBeDetected=no: a building", Library::Beta4::Undetectable(&hut) == npse);
		Check("CanBeDetected=yes", !Library::Beta4::Undetectable(&plain));
		int detection = 0;
		if (npse) {
			Check("CanBeDetected=no: off the radar", !ghost.IsRadarVisible(&detection) && !hut.IsRadarVisible(&detection));
			Check("CanBeDetected=no: no psychic line", !ghost.IsPsychicSensed());
		}
	}
	Library::Clear();
	read();
	CCINIClass::INI_Rules = saved;
}

// Batch 28: NPSE 2.0's PrismType= and its keys per building.
void TestBatch28()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & stockType = *new BuildingTypeClass("B6ATESLA"); // kept
	BuildingTypeClass & redType = *new BuildingTypeClass("B6REDPRISM"); // kept
	BuildingTypeClass & blueType = *new BuildingTypeClass("B6BLUEPRISM"); // kept
	BuildingTypeClass & allType = *new BuildingTypeClass("B6ANYPRISM"); // kept
	BuildingTypeClass & offType = *new BuildingTypeClass("B6NOTPRISM"); // kept
	FakeBuilding stock;
	FakeBuilding red;
	FakeBuilding blue;
	FakeBuilding any;
	FakeBuilding off;
	stock.Type = &stockType;
	red.Type = &redType;
	blue.Type = &blueType;
	any.Type = &allType;
	off.Type = &offType;
	for (FakeBuilding * building : {&stock, &red, &blue, &any, &off}) {
		building->Owner = &side;
	}
	CCINIClass rules;
	rules.WriteString("B6REDPRISM", "PrismType", "yes");
	rules.WriteString("B6REDPRISM", "PrismSupportModifier", "150%");
	rules.WriteString("B6REDPRISM", "PrismSupportMax", "3");
	rules.WriteString("B6REDPRISM", "PrismSupportDelay", "60");
	rules.WriteString("B6REDPRISM", "PrismSupportDuration", "20");
	rules.WriteString("B6REDPRISM", "PrismSupportDelayElite", "10");
	rules.WriteString("B6REDPRISM", "PrismGroup", "1");
	rules.WriteString("B6BLUEPRISM", "PrismType", "yes");
	rules.WriteString("B6BLUEPRISM", "PrismGroup", "2");
	rules.WriteString("B6ANYPRISM", "PrismType", "yes");
	rules.WriteString("B6NOTPRISM", "PrismType", "no");
	rules.WriteString("B6NOTPRISM", "PrismSupportMax", "5");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	RulesClass & global = *RulesClass::Instance;
	BuildingTypeClass * const savedPrism = global.PrismType;
	int const savedMax = global.PrismSupportMax;
	int const savedModifier = global.PrismSupportModifier;
	int const savedDuration = global.PrismSupportDuration;
	global.PrismType = &stockType;
	global.PrismSupportMax = 8;
	global.PrismSupportModifier = 50;
	global.PrismSupportDuration = 15;
	auto read = [&]() {
		for (BuildingTypeClass * type : {&stockType, &redType, &blueType, &allType, &offType}) {
			Library::Beta4::Read_Techno_Type(type, &rules);
		}
	};
	Library::Clear();
	read();
	Check("unchosen: only the rules' prism", Library::Beta4::Is_Prism(&stockType) && !Library::Beta4::Is_Prism(&redType));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		read();
		Check("the rules' PrismType", Library::Beta4::Is_Prism(&stockType));
		Check("PrismType=yes", Library::Beta4::Is_Prism(&redType) == npse && Library::Beta4::Is_Prism(&allType) == npse);
		Check("PrismType=no", !Library::Beta4::Is_Prism(&offType));
		Check("its PrismSupportMax", Library::Beta4::Prism_Max(&red) == (npse ? 3 : 8));
		Check("its PrismSupportModifier (percent)", Library::Beta4::Prism_Modifier(&red) == (npse ? 150 : 50));
		Check("its PrismSupportDuration", Library::Beta4::Prism_Duration(&red) == (npse ? 20 : 15));
		Check("keys left out: the notes' defaults", Library::Beta4::Prism_Max(&any) == (npse ? 8 : 8)
			&& Library::Beta4::Prism_Modifier(&any) == (npse ? 100 : 50));
		Check("not a prism: the rules'", Library::Beta4::Prism_Max(&off) == 8 && Library::Beta4::Prism_Max(&stock) == 8);
		Check("its PrismSupportDelay", Library::Beta4::Prism_Support_Delay(&red, 45) == (npse ? 60 : 45));
		red.Veterancy = VeterancyStruct(2.0f);
		Check("its PrismSupportDelayElite", Library::Beta4::Prism_Support_Delay(&red, 45) == (npse ? 10 : 45));
		red.Veterancy = VeterancyStruct(0.0f);
		Check("a group supports its own", Library::Beta4::Prism_Supports(&red, &red) == npse);
		Check("two groups do not", !Library::Beta4::Prism_Supports(&red, &blue) && !Library::Beta4::Prism_Supports(&blue, &red));
		Check("group 0 supports all and is supported by all", Library::Beta4::Prism_Supports(&any, &red) == npse
			&& Library::Beta4::Prism_Supports(&red, &any) == npse && Library::Beta4::Prism_Supports(&stock, &blue));
		Check("not a prism does not support", !Library::Beta4::Prism_Supports(&off, &stock));
	}
	Library::Clear();
	read();
	global.PrismType = savedPrism;
	global.PrismSupportMax = savedMax;
	global.PrismSupportModifier = savedModifier;
	global.PrismSupportDuration = savedDuration;
	CCINIClass::INI_Rules = saved;
}

// Batch 29: NPSE 2.0's neutral garrison rules, the open-topped guard range,
// falling deployers and lifted vehicles.
void TestBatch29()
{
	static HouseTypeClass neutralType;
	static HouseTypeClass playerType;
	neutralType.MultiplayPassive = true;
	HouseClass & neutral = *new HouseClass; // kept
	neutral.Type = &neutralType;
	HouseClass & player = *new HouseClass; // kept
	player.Type = &playerType;
	BuildingTypeClass & bunkerType = *new BuildingTypeClass("B6NBUNKER"); // kept
	BuildingTypeClass & houseType = *new BuildingTypeClass("B6NHOUSE");   // kept
	bunkerType.CanBeOccupied = true;
	bunkerType.TechLevel = 3;
	houseType.CanBeOccupied = true;
	houseType.TechLevel = -1;
	FakeBuilding bunker;
	bunker.Type = &bunkerType;
	bunker.Owner = &neutral;
	FakeBuilding house;
	house.Type = &houseType;
	house.Owner = &neutral;
	FakeBuilding mine;
	mine.Type = &bunkerType;
	mine.Owner = &player;

	WeaponTypeClass & cannon = *new WeaponTypeClass("B6FORTGUN"); // kept
	WeaponTypeClass & rifle = *new WeaponTypeClass("B6FORTRIFLE"); // kept
	cannon.Range = 512;
	rifle.Range = 1280;
	UnitTypeClass & fortType = *new UnitTypeClass("B6FORT"); // kept
	fortType.OpenTopped = true;
	fortType.Weapon[0].WeaponType = &cannon;
	InfantryTypeClass & riderType = *new InfantryTypeClass("B6RIDER"); // kept
	riderType.Weapon[0].WeaponType = &rifle;
	FakeUnit fort;
	fort.Type = &fortType;
	fort.Owner = &player;
	FakeInfantry rider;
	rider.Type = &riderType;
	rider.Owner = &player;
	fort.Passengers.FirstPassenger = &rider;

	Library::Clear();
	int range = 0;
	Check("unchosen: neutral bunkers as before", !Library::Beta4::Neutral_Locked(&bunker));
	Check("unchosen: the shortest range", !Library::Beta4::Open_Guard_Range(&fort, &range) && fort.GetGuardRange(1) == 1024);
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npse = id == Library::Id::Beta6;
		Check("a neutral garrison with a TechLevel", Library::Beta4::Neutral_Locked(&bunker) == npse);
		Check("TechLevel=-1: as before", !Library::Beta4::Neutral_Locked(&house));
		Check("not neutral: as before", !Library::Beta4::Neutral_Locked(&mine));
		Check("the open-topped guard range", fort.GetGuardRange(1) == (npse ? 2560 : 1024));
		Check("firing range unchanged", fort.GetWeaponRange(0) == 512);
		fort.Passengers.FirstPassenger = nullptr;
		Check("empty: its own", fort.GetGuardRange(1) == 1024);
		fort.Passengers.FirstPassenger = &rider;
		fort.HasParachute = true;
		Check("under a parachute: no deploy", Library::Beta4::Falling_No_Deploy(&fort) == npse);
		fort.HasParachute = false;
		fort.IsFallingDown = true;
		Check("falling: no deploy", Library::Beta4::Falling_No_Deploy(&fort) == npse);
		fort.IsFallingDown = false;
		Check("landed: as before", !Library::Beta4::Falling_No_Deploy(&fort));
		fort.IsAttackedByLocomotor = true;
		Check("held by a magnetron: not chronoshifted", Library::Beta4::Chrono_Lifted(&fort) == npse);
		fort.IsAttackedByLocomotor = false;
		Check("not held: as before", !Library::Beta4::Chrono_Lifted(&fort));
	}
	fort.Passengers.FirstPassenger = nullptr;
	Library::Clear();
}

// Batch 30: NPatch Extended's fixes 8, 14, 21 and 45.
void TestBatch30()
{
	BuildingTypeClass & yardType = *new BuildingTypeClass("B4NAVALYARD"); // kept
	BuildingTypeClass & plantType = *new BuildingTypeClass("B4WARPLANT"); // kept
	yardType.Naval = true;
	FakeBuilding yard;
	yard.Type = &yardType;
	FakeBuilding plant;
	plant.Type = &plantType;
	UnitTypeClass & hoverType = *new UnitTypeClass("B4HOVERIFV"); // kept
	FakeUnit hover;
	hover.Type = &hoverType;
	FakeUnit squid;
	squid.Type = &hoverType;
	static char waveKey = 0;
	WaveClass const * const wave = reinterpret_cast<WaveClass const *>(&waveKey);

	Library::Clear();
	hover.ParasiteEatingMe = &squid;
	Library::Gamma1::Note_Beam(&hover, 1);
	Library::Gamma1::Note_Wave(wave, 1);
	Check("unchosen: gamemd's", !Library::Beta4::Shipyard_Exposes(&yard) && !Library::Beta4::Transport_Held(&hover)
		&& Library::Gamma1::Beam_Weapon(&hover) == 0 && Library::Gamma1::Wave_Weapon(wave) == 0
		&& !Library::Beta4::Fix(45));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id != Library::Id::Beta6;
		Check("fix 8: a ship in a naval factory", Library::Beta4::Shipyard_Exposes(&yard) == npext);
		Check("fix 8: a war factory as before", !Library::Beta4::Shipyard_Exposes(&plant));
		Check("fix 21: a transport a Squid holds", Library::Beta4::Transport_Held(&hover) == npext);
		hover.ParasiteEatingMe = nullptr;
		Check("fix 21: a free one as before", !Library::Beta4::Transport_Held(&hover));
		hover.ParasiteEatingMe = &squid;
		// Clear forgets the noted ones.
		Library::Gamma1::Note_Beam(&hover, 1);
		Library::Gamma1::Note_Wave(wave, 1);
		Check("fix 14: the beam's weapon", Library::Gamma1::Beam_Weapon(&hover) == (npext ? 1 : 0));
		Check("fix 14: the wave's weapon", Library::Gamma1::Wave_Weapon(wave) == (npext ? 1 : 0));
		Check("fix 45: no deploy types in type select", Library::Beta4::Fix(45) == npext);
	}
	hover.ParasiteEatingMe = nullptr;
	Library::Gamma1::Note_Beam(nullptr, 0);
	Library::Gamma1::Forget_Wave(wave);
	Library::Clear();
}

// Batch 31: NPatch Extended's fixes 25, 36 and 37.
void TestBatch31()
{
	UnitTypeClass & dolphinType = *new UnitTypeClass("B4DOLPHIN"); // kept
	UnitTypeClass & tankType = *new UnitTypeClass("B4REPTANK");    // kept
	dolphinType.Organic = true;
	FakeUnit dolphin;
	dolphin.Type = &dolphinType;
	FakeUnit tank;
	tank.Type = &tankType;
	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Repairs_On_Pads() && !Library::Beta4::Organic_Unrepaired(&dolphin)
		&& !Library::Beta4::Radar_Drops(16));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id != Library::Id::Beta6;
		Check("fix 36: fighters on pads", Library::Beta4::Repairs_On_Pads() == npext);
		Check("fix 37: an Organic=yes vehicle", Library::Beta4::Organic_Unrepaired(&dolphin) == npext);
		Check("fix 37: another as before", !Library::Beta4::Organic_Unrepaired(&tank));
		Check("fix 25: C4 dropped on the radar", Library::Beta4::Radar_Drops(16) == npext);
		Check("fix 25: an attack kept", !Library::Beta4::Radar_Drops(5));
	}
	Library::Clear();
}

// Batch 32: NPatch Extended's fixes 30 and 96.
void TestBatch32()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	HouseClass & other = *new HouseClass; // kept
	other.Type = &sideType;
	side.ArrayIndex = 0;
	other.ArrayIndex = 1;
	InfantryTypeClass & tanyaType = *new InfantryTypeClass("B4TANYA"); // kept
	InfantryTypeClass & borisType = *new InfantryTypeClass("B4BORIS"); // kept
	InfantryTypeClass & rocketType = *new InfantryTypeClass("B4ROCKET"); // kept
	tanyaType.C4 = true;
	borisType.AirstrikeTeam = 1;
	BuildingTypeClass & labType = *new BuildingTypeClass("B4CAPTLAB"); // kept
	FakeInfantry tanya;
	tanya.Type = &tanyaType;
	tanya.Owner = &side;
	FakeInfantry boris;
	boris.Type = &borisType;
	boris.Owner = &side;
	FakeInfantry rocketeer;
	rocketeer.Type = &rocketType;
	rocketeer.Owner = &other;
	FakeInfantry gi;
	gi.Type = &rocketType;
	gi.Owner = &side;
	FakeBuilding lab;
	lab.Type = &labType;
	lab.Owner = &side; // captured by the side's engineer
	tanya.Target = &lab;
	boris.Target = &lab;
	gi.Target = &lab;
	rocketeer.IsCrashing = true;
	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Friendly_Target_Dropped(&tanya) && !Library::Beta4::Crashing_Target(&rocketeer));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 30: Tanya leaves a friendly building", Library::Beta4::Friendly_Target_Dropped(&tanya) == npext);
		Check("fix 30: Boris too", Library::Beta4::Friendly_Target_Dropped(&boris) == npext);
		Check("fix 30: others as before", !Library::Beta4::Friendly_Target_Dropped(&gi));
		lab.Owner = &other;
		Check("fix 30: an enemy building kept", !Library::Beta4::Friendly_Target_Dropped(&tanya));
		lab.Owner = &side;
		Check("fix 96: a crashing soldier", Library::Beta4::Crashing_Target(&rocketeer) == npext);
		rocketeer.IsCrashing = false;
		Check("fix 96: flying as before", !Library::Beta4::Crashing_Target(&rocketeer));
		rocketeer.IsCrashing = true;
	}
	tanya.Target = nullptr;
	boris.Target = nullptr;
	gi.Target = nullptr;
	Library::Clear();
}

// Batch 33: NPatch Extended's fixes 29 and 74.
void TestBatch33()
{
	UnitTypeClass & copterType = *new UnitTypeClass("B4COPTER");     // kept
	UnitTypeClass & boomType = *new UnitTypeClass("B4BOOMCOPTER");  // kept
	UnitTypeClass & tankType = *new UnitTypeClass("B4MAGNETRON");   // kept
	copterType.Crashable = true;
	boomType.Crashable = true;
	boomType.Explodes = true;
	FakeUnit copter;
	copter.Type = &copterType;
	FakeUnit boom;
	boom.Type = &boomType;
	FakeUnit magnetron;
	magnetron.Type = &tankType;
	FakeUnit tank;
	tank.Type = &tankType;
	copter.Height = 0;
	boom.Height = 0;
	magnetron.LocomotorTarget = &tank;
	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Ground_Crash_Escape(&copter) && !Library::Beta4::Stop_Drops(&magnetron));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 29: a helicopter on the ground", Library::Beta4::Ground_Crash_Escape(&copter) == npext);
		Check("fix 29: Explodes=yes as before", !Library::Beta4::Ground_Crash_Escape(&boom));
		Check("fix 29: a vehicle that does not crash: gamemd's own", !Library::Beta4::Ground_Crash_Escape(&tank));
		copter.Height = 0x200; // the fakes' GetHeight
		Check("fix 29: in the air as before", !Library::Beta4::Ground_Crash_Escape(&copter));
		copter.Height = 0;
		Check("fix 74: stop drops the held", Library::Beta4::Stop_Drops(&magnetron) == npext);
		Check("fix 74: nothing held", !Library::Beta4::Stop_Drops(&tank));
	}
	magnetron.LocomotorTarget = nullptr;
	Library::Clear();
}

// Batch 34: the keys NPatch Extended no longer reads.
void TestBatch34()
{
	CCINIClass ini;
	ini.WriteString("B4OLDGUN", "DistributedWeaponFire", "yes");
	ini.WriteString("B4OLDGUN", "Damage", "12");
	ini.WriteString("B4OLDWH", "Veinhole", "yes");
	ini.WriteString("B4OLDWH", "Wall", "yes");
	for (int pass = 0; pass < 3; ++pass) {
		Library::Clear();
		if (pass == 1) {
			Library::Select(Library::Id::Beta4);
		} else if (pass == 2) {
			Library::Select(Library::Id::Beta6);
		}
		bool const npext = pass == 1;
		WeaponTypeClass & gun = *new WeaponTypeClass("B4OLDGUN"); // kept
		WarheadTypeClass & warhead = *new WarheadTypeClass("B4OLDWH"); // kept
		gun.LoadFromINI(&ini);
		warhead.LoadFromINI(&ini);
		Check("withdrawn: DistributedWeaponFire= not read", gun.DistributedWeaponFire == !npext);
		Check("withdrawn: the weapon's other keys read", gun.Damage == 12);
		Check("withdrawn: Veinhole= not read", warhead.Veinhole == !npext);
		Check("withdrawn: the warhead's other keys read", warhead.Wall);
	}
	Library::Clear();
}

// Batch 35: NPatch Extended's fix 97 and build note #172.
void TestBatch35()
{
	UnitTypeClass & robotType = *new UnitTypeClass("B4ROBOT"); // kept
	FakeUnit robot;
	robot.Type = &robotType;
	robot.Deactivated = true;
	FakeUnit tank;
	tank.Type = &robotType;
	Library::Clear();
	Check("unchosen: gamemd's", Library::Beta4::Back_Buffer_Default() && !Library::Beta4::Emp_Keeps_Off(&robot));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 97: VideoBackBuffer= defaults to no", Library::Beta4::Back_Buffer_Default() == !npext);
		Check("#172: a deactivated Robot Tank stays off", Library::Beta4::Emp_Keeps_Off(&robot) == npext);
		Check("#172: an active one powers on", !Library::Beta4::Emp_Keeps_Off(&tank));
	}
	Library::Clear();
}

// Batch 36: NPatch Extended's fix 78.
void TestBatch36()
{
	static HouseTypeClass sideType;
	HouseClass & side = *new HouseClass; // kept
	side.Type = &sideType;
	BuildingTypeClass & alliedFactory = *new BuildingTypeClass("B4GAWEAP"); // kept
	BuildingTypeClass & sovietFactory = *new BuildingTypeClass("B4NAWEAP"); // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("B4GAYARD");          // kept
	BuildingTypeClass & barracks = *new BuildingTypeClass("B4GAPILE");      // kept
	BuildingTypeClass & vats = *new BuildingTypeClass("B4NACLON");          // kept
	BuildingTypeClass & wall = *new BuildingTypeClass("B4GAWALL");          // kept
	alliedFactory.Factory = AbstractType::UnitType;
	sovietFactory.Factory = AbstractType::UnitType;
	yard.Factory = AbstractType::UnitType;
	yard.Naval = true;
	barracks.Factory = AbstractType::InfantryType;
	vats.Cloning = true;
	FakeBuilding factory;
	factory.Type = &sovietFactory;
	factory.Owner = &side;
	FakeBuilding cloner;
	cloner.Type = &vats;
	cloner.Owner = &side;
	FakeBuilding fence;
	fence.Type = &wall;
	fence.Owner = &side;
	Library::Clear();
	Check("unchosen: gamemd's", !Library::Beta4::Type_Selects_Building(&factory, "B4NAWEAP"));
	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		bool const npext = id == Library::Id::Beta4;
		Check("fix 78: its own type", Library::Beta4::Type_Selects_Building(&factory, "B4NAWEAP") == npext);
		Check("fix 78: another side's war factory", Library::Beta4::Type_Selects_Building(&factory, "B4GAWEAP") == npext);
		Check("fix 78: not a shipyard", !Library::Beta4::Type_Selects_Building(&factory, "B4GAYARD"));
		Check("fix 78: cloning vats with barracks", Library::Beta4::Type_Selects_Building(&cloner, "B4GAPILE") == npext);
		Check("fix 78: a wall by its own type", Library::Beta4::Type_Selects_Building(&fence, "B4GAWALL") == npext);
		Check("fix 78: not with a factory", !Library::Beta4::Type_Selects_Building(&fence, "B4GAWEAP"));
		Check("fix 78: a name of no building", !Library::Beta4::Type_Selects_Building(&factory, "B4NOSUCH"));
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	world.Rules.VeteranRatio = 3.0;
	world.Rules.VeteranCap = 2.0;
	TestChoosing();

	static HouseTypeClass redType;
	HouseClass & red = *new HouseClass; // kept
	red.Type = &redType;
	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("B4CLOAK");   // kept
	new VocClass("B4DECLOAK"); // kept
	new VocClass("B4GENERAL"); // kept
	int const cloak = VocClass::FindIndex("B4CLOAK");
	int const decloak = VocClass::FindIndex("B4DECLOAK");
	int const general = VocClass::FindIndex("B4GENERAL");
	Check("the sounds have names", cloak >= 0 && decloak >= 0 && general >= 0);

	UnitTypeClass & tankType = *new UnitTypeClass("B4TANK");     // kept
	UnitTypeClass & plainType = *new UnitTypeClass("B4PLAIN");   // kept
	UnitTypeClass & ifvType = *new UnitTypeClass("B4IFV");       // kept
	UnitTypeClass & carrierType = *new UnitTypeClass("B4CARRY"); // kept
	AircraftTypeClass & jetType = *new AircraftTypeClass("B4JET"); // kept
	UnitTypeClass & preyType = *new UnitTypeClass("B4PREY");     // kept
	BuildingTypeClass & prismType = *new BuildingTypeClass("B4PRISM"); // kept
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tankType), static_cast<TechnoTypeClass *>(&ifvType),
			static_cast<TechnoTypeClass *>(&carrierType), static_cast<TechnoTypeClass *>(&jetType)}) {
		type->Trainable = true;
		type->Cost = 1000;
	}
	plainType.Cost = 1000;
	plainType.Trainable = false; // gamemd's default is yes
	preyType.Cost = 600;
	tankType.IsGattling = true;
	plainType.IsGattling = true;
	ifvType.OpenTopped = true;

	CCINIClass rules;
	rules.WriteString("AudioVisual", "DecloakSound", "B4GENERAL");
	rules.WriteString("General", "PrismSupportDelayVeteran", "30");
	rules.WriteString("General", "PrismSupportDelayElite", "15");
	rules.WriteString("General", "MindControllerGainExperienceRatio", "25%");
	rules.WriteString("B4TANK", "CloakSound", "B4CLOAK");
	rules.WriteString("B4TANK", "DecloakSound", "B4DECLOAK");
	rules.WriteString("B4TANK", "IsCyclicGattling", "yes");
	rules.WriteString("B4PLAIN", "IsCyclicGattling", "no");
	rules.WriteString("B4TANK", "TurretROT", "12");
	rules.WriteString("B4IFV", "TrainPassengers", "yes");
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto read = [&]() {
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tankType), static_cast<TechnoTypeClass *>(&plainType),
				static_cast<TechnoTypeClass *>(&ifvType), static_cast<TechnoTypeClass *>(&carrierType),
				static_cast<TechnoTypeClass *>(&jetType), static_cast<TechnoTypeClass *>(&prismType)}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &red;
	FakeUnit plain;
	plain.Type = &plainType;
	plain.Owner = &red;
	FakeBuilding prism;
	prism.Type = &prismType;
	prism.Owner = &red;

	// Not chosen: gamemd's.
	Library::Clear();
	read();
	Check("unchosen: the sounds given", Library::Beta4::Cloak_Sound(&tank, true, 7) == 7
		&& Library::Beta4::Cloak_Sound(&tank, false, 7) == 7);
	Check("unchosen: no cycle, no turret rate", !Library::Beta4::Cyclic_Gattling(&tankType)
		&& Library::Beta4::Turret_ROT(&tankType, 5) == 5);
	prism.Veterancy = VeterancyStruct(2.0f);
	Check("unchosen: the rules' delay", Library::Beta4::Prism_Support_Delay(&prism, 45) == 45);

	for (Library::Id id : {Library::Id::Beta4, Library::Id::Beta5, Library::Id::Beta6}) {
		Library::Clear();
		Library::Select(id);
		read();
		bool const npext = id != Library::Id::Beta6;
		Check("cloak: the type's", Library::Beta4::Cloak_Sound(&tank, true, 7) == cloak);
		Check("decloak: the type's", Library::Beta4::Cloak_Sound(&tank, false, 7) == decloak);
		Check("decloak: the general one", Library::Beta4::Cloak_Sound(&plain, false, 7) == general);
		Check("cloak: none given, the rules'", Library::Beta4::Cloak_Sound(&plain, true, 7) == 7);
		Check("gattling: cycles", Library::Beta4::Cyclic_Gattling(&tankType) && !Library::Beta4::Cyclic_Gattling(&plainType));
		Check("turret: NPExt's only", Library::Beta4::Turret_ROT(&tankType, 5) == (npext ? 12 : 5)
			&& Library::Beta4::Turret_ROT(&plainType, 5) == 5);
		prism.Veterancy = VeterancyStruct(0.0f);
		Check("prism: a rookie, the rules'", Library::Beta4::Prism_Support_Delay(&prism, 45) == 45);
		prism.Veterancy = VeterancyStruct(1.0f);
		Check("prism: veteran", Library::Beta4::Prism_Support_Delay(&prism, 45) == 30);
		prism.Veterancy = VeterancyStruct(2.0f);
		Check("prism: elite", Library::Beta4::Prism_Support_Delay(&prism, 45) == 15);
	}
	CCINIClass empty; // Beta 6 still chosen, its keys read
	Library::Read_General(&empty);
	Check("a later read without the key keeps it", Library::Beta4::Cloak_Sound(&plain, false, 7) == general);
	rules.WriteString("AudioVisual", "DecloakSound", "");
	CCINIClass fresh;
	CCINIClass::INI_Rules = &fresh;
	Library::Read_General(&fresh);
	Check("a new rules file starts again", Library::Beta4::Cloak_Sound(&plain, false, 7) == 7);
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("AudioVisual", "DecloakSound", "B4GENERAL");

	// Experience.
	Library::Clear();
	Library::Select(Library::Id::Beta4);
	read();
	FakeUnit prey;
	prey.Type = &preyType;
	prey.Owner = &red;
	auto expect = [](float from, int share) {
		VeterancyStruct value(from);
		value.Add(1000, share);
		return value.Veterancy;
	};

	// 5: mind control, 25% to the controller.
	FakeUnit controller;
	controller.Type = &tankType;
	controller.Owner = &red;
	FakeUnit puppet;
	puppet.Type = &tankType;
	puppet.Owner = &red;
	puppet.MindControlledBy = &controller;
	Check("mind control: shared here", Library::Beta4::Share_Experience(&prey, &puppet, 600));
	Check("mind control: a quarter to the controller", controller.Veterancy.Veterancy == expect(0.0f, 150));
	Check("mind control: the rest to the unit", puppet.Veterancy.Veterancy == expect(0.0f, 450));
	FakeUnit dull;
	dull.Type = &plainType;
	dull.Owner = &red;
	dull.MindControlledBy = &controller;
	float const before = controller.Veterancy.Veterancy;
	Check("mind control: an untrainable unit, nobody", Library::Beta4::Share_Experience(&prey, &dull, 600)
		&& controller.Veterancy.Veterancy == before);
	puppet.MindControlledBy = nullptr;

	// 2: passengers.
	FakeUnit ifv;
	ifv.Type = &ifvType;
	ifv.Owner = &red;
	FakeUnit rider;
	rider.Type = &tankType;
	rider.Owner = &red;
	rider.Transporter = &ifv;
	rider.InOpenToppedTransport = true;
	Check("passenger: shared here", Library::Beta4::Share_Experience(&prey, &rider, 600));
	Check("passenger: his own", rider.Veterancy.Veterancy == expect(0.0f, 600) && ifv.Veterancy.Veterancy == 0.0f);
	rider.Veterancy = VeterancyStruct(2.0f);
	Library::Beta4::Share_Experience(&prey, &rider, 600);
	Check("passenger: elite, to the vehicle", ifv.Veterancy.Veterancy == expect(0.0f, 600)
		&& rider.Veterancy.Veterancy == 2.0f);
	rider.Transporter = &tank; // no TrainPassengers=
	Check("passenger: another vehicle, gamemd's", !Library::Beta4::Share_Experience(&prey, &rider, 600));
	rider.Transporter = nullptr;
	rider.InOpenToppedTransport = false;

	// 22: a carrier's aircraft.
	FakeUnit carrier;
	carrier.Type = &carrierType;
	carrier.Owner = &red;
	FakeAircraft jet;
	jet.Type = &jetType;
	jet.Owner = &red;
	jet.SpawnOwner = &carrier;
	Check("spawn: shared here", Library::Beta4::Share_Experience(&prey, &jet, 600));
	Check("spawn: both gain", jet.Veterancy.Veterancy == expect(0.0f, 600)
		&& carrier.Veterancy.Veterancy == expect(0.0f, 600));
	SpawnManagerClass * const manager = new SpawnManagerClass(&carrier, &jetType, 0, 0, 0);
	SpawnControl * const node = new SpawnControl;
	node->Unit = &jet;
	manager->SpawnedNodes.AddItem(node);
	carrier.SpawnManager = manager;
	jet.Veterancy = VeterancyStruct(0.5f);
	carrier.Veterancy = VeterancyStruct(1.0f);
	Library::Beta4::Promote_Spawns(&carrier);
	Check("promoted carrier: its aircraft veteran", jet.Veterancy.IsVeteran());
	carrier.Veterancy = VeterancyStruct(2.0f);
	Library::Beta4::Promote_Spawns(&carrier);
	Check("elite carrier: its aircraft elite", jet.Veterancy.IsElite());
	Library::Clear();
	Library::Select(Library::Id::Beta6);
	read();
	jet.Veterancy = VeterancyStruct(0.0f);
	Check("beta6: no carrier sharing", !Library::Beta4::Share_Experience(&prey, &jet, 600));
	Library::Beta4::Promote_Spawns(&carrier);
	Check("beta6: no promotion", jet.Veterancy.Veterancy == 0.0f);
	carrier.SpawnManager = nullptr;
	manager->SpawnedNodes.Clear();
	delete node;
	delete manager;

	TestBatch2();
	TestBatch3();
	TestBatch4();
	TestBatch5();
	TestBatch5Buildings();
	TestBatch6();
	TestBatch7();
	TestBatch8();
	TestBatch9();
	TestBatch10();
	TestBatch11();
	TestBatch12();
	TestBatch13();
	TestBatch14();
	TestBatch15();
	TestBatch16();
	TestBatch17();
	TestBatch18();
	TestBatch19();
	TestBatch20();
	TestBatch21();
	TestBatch22();
	TestBatch23();
	TestBatch24();
	TestBatch25();
	TestBatch26();
	TestBatch27();
	TestBatch28();
	TestBatch29();
	TestBatch30();
	TestBatch31();
	TestBatch32();
	TestBatch33();
	TestBatch34();
	TestBatch35();
	TestBatch36();
	Library::Clear();
	Check("unchosen: gamemd's sharing", !Library::Beta4::Share_Experience(&prey, &puppet, 600));
	CCINIClass::INI_Rules = savedRules;
	AudioController::SystemStarted = started;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
