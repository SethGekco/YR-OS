// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch b: the warheads' keys
// read (and none without the series), the splash and anim list picks,
// MindControl.Anim='s ring outside a capture, and a detonation: the
// disguise taken off, the mind control broken, the critical damage by
// kind and ImmuneToCrit=, and the reach (CellSpread=, else the target).
// The hooks (BulletClass::Detonate, MapClass::SelectDamageAnimation,
// CaptureManagerClass::CaptureUnit's ring) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W12n;

namespace {

struct Blow
{
	void const * Victim;
	int Damage;
	WarheadTypeClass * Warhead;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		blows.push_back(Blow{this, *damage, warhead});
		return DamageState::Unaffected;
	}
};

void Place(Struck & unit, UnitTypeClass & type, int x, int y)
{
	unit.Type = &type;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.Location = CoordStruct{x, y, 0};
}

int Blows_On(void const * victim)
{
	int count = 0;
	for (Blow const & blow : blows) {
		count += blow.Victim == victim ? 1 : 0;
	}
	return count;
}

void TestRead()
{
	WarheadTypeClass & wet = *new WarheadTypeClass("D2WET"); // kept
	AnimTypeClass & small = *new AnimTypeClass("D2SPLSM");    // kept
	AnimTypeClass & medium = *new AnimTypeClass("D2SPLMD");   // kept
	AnimTypeClass & large = *new AnimTypeClass("D2SPLLG");    // kept
	AnimTypeClass & ring = *new AnimTypeClass("D2RING");      // kept
	CCINIClass ini;
	ini.WriteString("D2WET", "SplashList", "D2SPLSM, D2SPLMD,none, D2SPLLG");
	ini.WriteString("D2WET", "MindControl.Anim", "D2RING");

	Library::Clear();
	Library::Read_Warhead_Type(&wet, &ini);
	AnimTypeClass * chosen = nullptr;
	Check("not chosen: no splash list", !Library::Delta2::Splash(&wet, 0, chosen));
	wet.EMEffect = true;
	Check("not chosen: EMEffect picks at random", Library::Delta2::Anim_List_Random(&wet));

	Library::Select(Library::Id::Delta2);
	Library::Read_Warhead_Type(&wet, &ini);
	Check("EMEffect no longer picks", !Library::Delta2::Anim_List_Random(&wet));
	Check("small damage: the first", Library::Delta2::Splash(&wet, 10, chosen) && chosen == &small);
	Check("35: the second", Library::Delta2::Splash(&wet, 35, chosen) && chosen == &medium);
	Check("much: the last", Library::Delta2::Splash(&wet, 5000, chosen) && chosen == &large);
	Check("below 0: the first", Library::Delta2::Splash(&wet, -100, chosen) && chosen == &small);
	Check("outside a capture: the rules' ring", Library::Delta2::Control_Anim(&ring) == &ring
		&& Library::Delta2::Control_Anim(nullptr) == nullptr);

	ini.WriteString("D2WET", "SplashList.PickRandom", "yes");
	ini.WriteString("D2WET", "AnimList.PickRandom", "yes");
	Library::Read_Warhead_Type(&wet, &ini);
	Check("AnimList.PickRandom", Library::Delta2::Anim_List_Random(&wet));
	bool listed = true;
	for (int i = 0; i < 20; ++i) {
		listed = listed && Library::Delta2::Splash(&wet, 0, chosen) && (chosen == &small || chosen == &medium || chosen == &large);
	}
	Check("at random: one of the list", listed);

	Library::Clear();
	Check("cleared: no splash list", !Library::Delta2::Splash(&wet, 0, chosen));
	wet.EMEffect = false;
}

void TestDetonation()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2CTANK");     // kept
	UnitTypeClass & armored = *new UnitTypeClass("D2CARMOR"); // kept
	WarheadTypeClass & crit = *new WarheadTypeClass("D2CRIT"); // kept
	WarheadTypeClass & point = *new WarheadTypeClass("D2POINT"); // kept
	WarheadTypeClass & none = *new WarheadTypeClass("D2NONE");   // kept
	crit.CellSpread = 2.0f;
	CCINIClass ini;
	ini.WriteString("D2CRIT", "RemoveDisguise", "yes");
	ini.WriteString("D2CRIT", "RemoveMindControl", "yes");
	ini.WriteString("D2CRIT", "Crit.Chance", "1.0");
	ini.WriteString("D2CRIT", "Crit.ExtraDamage", "50");
	ini.WriteString("D2CRIT", "Crit.Affects", "units");
	ini.WriteString("D2POINT", "Crit.Chance", "1.0");
	ini.WriteString("D2POINT", "Crit.ExtraDamage", "7");
	ini.WriteString("D2NONE", "Crit.Chance", "1.0");
	ini.WriteString("D2NONE", "Crit.ExtraDamage", "9");
	ini.WriteString("D2NONE", "Crit.Affects", "infantry, buildings");
	ini.WriteString("D2CARMOR", "ImmuneToCrit", "yes");

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	for (WarheadTypeClass * warhead : {&crit, &point, &none}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	Library::Read_Techno_Type(&tank, &ini);
	Library::Read_Techno_Type(&armored, &ini);

	HouseTypeClass & land = *new HouseTypeClass("D2CLAND"); // kept
	auto victims = std::make_unique<HouseClass>();
	auto controllers = std::make_unique<HouseClass>();
	victims->Type = controllers->Type = &land;
	victims->ArrayIndex = 0;
	controllers->ArrayIndex = 1;

	Struck near;
	Place(near, tank, 1000, 1000);
	near.Owner = victims.get();
	near.Disguised = true;
	Struck shielded;
	Place(shielded, armored, 1100, 1000);
	shielded.Owner = victims.get();
	Struck far;
	Place(far, tank, 1000 + 3 * 256, 1000);
	far.Owner = victims.get();

	// `near` mind controlled by a master of the other house.
	FakeInfantry master;
	master.Owner = controllers.get();
	CaptureManagerClass manager(&master, 3, false);
	master.CaptureManager = &manager;
	ControlNode * const node = new ControlNode;
	node->Unit = &near;
	node->OriginalOwner = victims.get();
	manager.ControlNodes.AddItem(node);
	near.MindControlledBy = &master;
	near.Owner = controllers.get();

	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("disguise taken off", !near.Disguised);
	Check("mind control broken", near.MindControlledBy == nullptr && manager.ControlNodes.Count == 0
		&& near.LastOwningHouseSet == victims.get());
	Check("critical damage in the spread", Blows_On(&near) == 1 && blows.front().Damage == 50
		&& blows.front().Warhead == &crit);
	Check("immune to crits", Blows_On(&shielded) == 0);
	Check("outside the spread", Blows_On(&far) == 0);

	// No spread: only the target.
	blows.clear();
	Library::Delta2::Detonated(&point, CoordStruct{1000, 1000, 0}, nullptr, &far);
	Check("no spread: the target only", Blows_On(&far) == 1 && Blows_On(&near) == 0 && blows.front().Damage == 7);
	blows.clear();
	Library::Delta2::Detonated(&point, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("no spread, no target: none", blows.empty());

	// Affects no vehicles.
	blows.clear();
	Library::Delta2::Detonated(&none, CoordStruct{1000, 1000, 0}, nullptr, &near);
	Check("a kind not named: none", blows.empty());

	// LIBRARY Delta6 (Phobos 0.5) CellSpread.Cylinder=, AffectsAir=,
	// AffectsGround=: the effects' reach as the damage's.
	{
		WarheadTypeClass & tube = *new WarheadTypeClass("D2CTUBE"); // kept
		tube.CellSpread = 2.0f; // 512
		ini.WriteString("D2CTUBE", "Crit.Chance", "1.0");
		ini.WriteString("D2CTUBE", "Crit.ExtraDamage", "5");
		ini.WriteString("D2CTUBE", "CellSpread.Cylinder", "yes");
		Struck high;
		Place(high, tank, 1000, 1000);
		high.Location.Z = 700;
		high.Height = 700;
		high.Owner = victims.get();
		auto hit = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Warhead_Type(&tube, &ini);
			Library::Read_Techno_Type(&tank, &ini);
			Library::Read_Techno_Type(&armored, &ini);
			blows.clear();
			Library::Delta2::Detonated(&tube, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
		};
		hit(Library::Id::Delta5);
		Check("delta5 Cylinder=yes: a sphere, 700 up is out of reach", Blows_On(&high) == 0 && Blows_On(&near) == 1);
		hit(Library::Id::Delta6);
		Check("delta6 Cylinder: 700 up straight over is reached", Blows_On(&high) == 1 && Blows_On(&near) == 1
			&& Blows_On(&far) == 0);
		ini.WriteString("D2CTUBE", "AffectsGround", "no");
		hit(Library::Id::Delta6);
		Check("delta6 AffectsGround=no: only the one in the air", Blows_On(&high) == 1 && Blows_On(&near) == 0);
		ini.WriteString("D2CTUBE", "AffectsGround", "yes");
		ini.WriteString("D2CTUBE", "AffectsAir", "no");
		hit(Library::Id::Delta6);
		Check("delta6 AffectsAir=no: only the one on the ground", Blows_On(&high) == 0 && Blows_On(&near) == 1);
		// AffectsInvokerOnly=: the effects reach only the firer (.Reverse=:
		// all but it).
		WarheadTypeClass & self = *new WarheadTypeClass("D2CSELF"); // kept
		self.CellSpread = 2.0f;
		ini.WriteString("D2CSELF", "Crit.Chance", "1.0");
		ini.WriteString("D2CSELF", "Crit.ExtraDamage", "5");
		ini.WriteString("D2CSELF", "AffectsInvokerOnly", "yes");
		Struck mate;
		Place(mate, tank, 1200, 1000);
		mate.Owner = victims.get();
		auto fire = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Warhead_Type(&self, &ini);
			Library::Read_Techno_Type(&tank, &ini);
			Library::Read_Techno_Type(&armored, &ini);
			blows.clear();
			Library::Delta2::Detonated(&self, CoordStruct{1000, 1000, 0}, &near, nullptr);
		};
		fire(Library::Id::Delta5);
		Check("delta5 AffectsInvokerOnly=yes: the spread", Blows_On(&near) == 1 && Blows_On(&mate) == 1);
		fire(Library::Id::Delta6);
		Check("delta6 AffectsInvokerOnly: only the firer", Blows_On(&near) == 1 && Blows_On(&mate) == 0);
		ini.WriteString("D2CSELF", "AffectsInvokerOnly.Reverse", "yes");
		fire(Library::Id::Delta6);
		Check("delta6 Reverse: all but the firer", Blows_On(&near) == 0 && Blows_On(&mate) == 1);

		Library::Clear();
		Library::Select(Library::Id::Delta2);
		for (WarheadTypeClass * warhead : {&crit, &point, &none}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		Library::Read_Techno_Type(&tank, &ini);
		Library::Read_Techno_Type(&armored, &ini);
		high.IsAlive = false;
	}

	// LIBRARY Delta6 (Phobos 0.5) ReverseEngineer= with Gamma 12: the
	// firer's house learns the type of each techno in the spread (not
	// one outside it).
	{
		WarheadTypeClass & reverse = *new WarheadTypeClass("D2CREVERSE"); // kept
		UnitTypeClass & lone = *new UnitTypeClass("D2CLONE");             // kept
		reverse.CellSpread = 1.0f;
		lone.TechLevel = -1;
		lone.BuildLimit = 10;
		int const savedLevel = tank.TechLevel;
		int const savedLimit = tank.BuildLimit;
		tank.TechLevel = -1;
		tank.BuildLimit = 10;
		far.Type = &lone;
		ini.WriteString("D2CREVERSE", "ReverseEngineer", "yes");
		Library::Clear();
		Library::Select(Library::Id::Gamma12);
		Library::Select(Library::Id::Delta6);
		Library::Read_Warhead_Type(&reverse, &ini);
		Library::Delta2::Detonated(&reverse, CoordStruct{1000, 1000, 0}, &master, nullptr);
		Check("delta6 ReverseEngineer=: the firer's house learns the tank",
			Library::Gamma2::Reverse_Engineered(controllers.get(), &tank));
		Check("delta6 ReverseEngineer=: not the type outside the spread",
			!Library::Gamma2::Reverse_Engineered(controllers.get(), &lone));
		Library::Clear();
		Library::Select(Library::Id::Delta2);
		far.Type = &tank;
		tank.TechLevel = savedLevel;
		tank.BuildLimit = savedLimit;
	}

	// Not chosen: nothing.
	Library::Clear();
	near.Disguised = true;
	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("not chosen: nothing", near.Disguised && blows.empty());

	master.CaptureManager = nullptr;
	near.Owner = shielded.Owner = far.Owner = nullptr;
}

} // namespace

// LIBRARY Delta6 UnlimboDetonate= (Phobos 0.5): a LimboLaunch= firer back
// on the map where its warhead goes off; it is not put anywhere (Unlimbo
// recorded), its target, selection and idling seen through its slots.
struct Rider : FakeUnit
{
	bool Unlimbo(CoordStruct const & coords, DirType) override
	{
		PlacedAt = coords;
		InLimbo = false;
		IsOnMap = true;
		return true;
	}
	bool Select() override
	{
		++Selects;
		return true;
	}
	void SetTarget(AbstractClass * target) override { Target = target; }
	void SetDestination(AbstractClass *, bool) override {}
	bool EnterIdleMode(bool, bool) override
	{
		++Idles;
		return true;
	}
	void UpdateSight(bool, bool, bool, HouseClass *, int) override { ++Sights; }
	CoordStruct PlacedAt{-1, -1, -1};
	int Selects = 0;
	int Idles = 0;
	int Sights = 0;
};

void TestUnlimbo()
{
	static UnitTypeClass & type = *new UnitTypeClass("D2URIDER"); // kept
	static WarheadTypeClass & warhead = *new WarheadTypeClass("D2UBACK"); // kept
	static WeaponTypeClass & weapon = *new WeaponTypeClass("D2URIDE"); // kept
	weapon.Warhead = &warhead;
	weapon.LimboLaunch = true;
	static HouseClass house;
	house.IsInPlayerControl = true; // a campaign game: the player's
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	Struck aim;
	Place(aim, type, 3000, 3000);
	CoordStruct const there{1000, 1100, 0};
	auto ready = [&](Rider & rider) {
		rider.Type = &type;
		rider.Owner = &house;
		rider.IsAlive = true;
		rider.Health = 100;
		rider.IsSelected = true;
		Library::Delta6::Limbo_Launch(&rider, &weapon);
		rider.IsSelected = false;
		rider.InLimbo = true;
		rider.IsOnMap = false;
		rider.Target = nullptr;
	};
	auto read = [&](Library::Id id, CCINIClass & ini) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Warhead_Type(&warhead, &ini);
	};
	CCINIClass ini;
	ini.WriteString("D2UBACK", "UnlimboDetonate", "yes");
	ini.WriteString("D2UBACK", "UnlimboDetonate.ForceLocation", "yes");
	{
		read(Library::Id::Delta5, ini);
		Rider rider;
		ready(rider);
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		Check("delta5 UnlimboDetonate: stays off the map", rider.InLimbo && rider.PlacedAt.X == -1);
	}
	{
		read(Library::Id::Delta6, ini);
		Rider rider;
		ready(rider);
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		Check("delta6 ForceLocation: at the detonation point", !rider.InLimbo && rider.PlacedAt == there);
		Check("delta6 KeepTarget (default): the projectile's target", rider.Target == &aim && rider.Idles == 0);
		Check("delta6 KeepSelected (default): selected again", rider.Selects == 1);
		Check("delta6: the map revealed around it", rider.Sights == 1);
	}
	{
		read(Library::Id::Delta6, ini);
		Rider rider;
		ready(rider);
		rider.InLimbo = false;
		rider.IsOnMap = true;
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		Check("delta6: a firer on the map is left alone", rider.PlacedAt.X == -1 && rider.Selects == 0);
	}
	{
		CCINIClass off;
		off.WriteString("D2UBACK", "UnlimboDetonate", "yes");
		off.WriteString("D2UBACK", "UnlimboDetonate.ForceLocation", "yes");
		off.WriteString("D2UBACK", "UnlimboDetonate.KeepTarget", "no");
		off.WriteString("D2UBACK", "UnlimboDetonate.KeepSelected", "no");
		read(Library::Id::Delta6, off);
		Rider rider;
		ready(rider);
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		Check("delta6 KeepTarget=no: no target, idle", !rider.InLimbo && rider.Target == nullptr && rider.Idles == 1);
		Check("delta6 KeepSelected=no: not selected", rider.Selects == 0);
	}
	{
		CCINIClass near;
		near.WriteString("D2UBACK", "UnlimboDetonate", "yes");
		read(Library::Id::Delta6, near);
		Rider rider;
		ready(rider);
		auto const savedZone = type.MovementZone;
		type.MovementZone = static_cast<decltype(type.MovementZone)>(-1);
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		type.MovementZone = savedZone;
		// The test map has no passability or zones: NearbyLocation finds
		// no place, and the firer comes out at the point itself.
		Check("delta6 not forced, no free place found: at the point", !rider.InLimbo && rider.PlacedAt == there);
	}
	{
		read(Library::Id::Delta6, ini);
		Rider rider;
		ready(rider);
		Library::Delta6::Limbo_Launch(&rider, &weapon); // not selected now
		Library::Delta2::Detonated(&warhead, there, &rider, &aim);
		Check("delta6: not selected as it fired: not selected", rider.Selects == 0);
	}
	Library::Clear();
	aim.Type = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
}

int main()
{
	static World world;
	world.Reset();
	TestRead();
	TestDetonation();
	TestUnlimbo();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
