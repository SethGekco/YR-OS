// Library Delta 3 (Phobos 0.3), batch d-1: the warheads. 0.3's critical
// hits (Delta 2's file, by series): a chance in percents, Crit.Warhead= on
// each techno hit, Crit.AffectBelowPercent=, Crit.AnimList= in the
// AnimList= pick's place only after a hit (a splash kept, once per
// bullet), none from an intercepted bullet; RemoveDisguise= on a
// PermaDisguise soldier; sinking units passed over. Delta 3's own keys:
// NotHuman.DeathSequence=, AllowDamageOnSelf=, DecloakDamagedTargets=,
// ShakeIsLocal= with no view, the money text for the houses listed, and
// DetonateOnAllMapObjects='s filters (kinds, houses, types, Verses) and
// no repeat from its own detonations; LaunchSW= (only the weapons the
// house has with .RealLaunch=, any listed without, at the cell). Delta 2 keeps its ways. The hooks
// (BulletClass::Detonate, MapClass::DamageArea, the ReceiveDamage
// functions) and the projectile-less detonation are checked by the code
// review. Expected values by hand. Delta 4 (Phobos 0.4): RequireVerses=
// against a standing shield's armor, and a building considered a vehicle
// among the units of the Affected Target list.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Detonation)(WarheadTypeClass *, int, TechnoClass *, TechnoClass *);
extern void (*Super_Launch)(SuperClass *, CellStruct const &, bool);
} // namespace Delta3
} // namespace Library

using namespace W12n;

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

// What Detonate_On was asked to do.
struct Asked
{
	WarheadTypeClass * Warhead;
	int Damage;
	TechnoClass * Target;
	TechnoClass * Firer;
};
std::vector<Asked> asked;
BulletClass * again = nullptr; // a bullet to go off once more from inside
TechnoClass * renewed = nullptr; // an object made anew at its address

void Record(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	asked.push_back(Asked{warhead, damage, target, firer});
	if (renewed != nullptr) {
		renewed->UniqueID += 1000;
		renewed = nullptr;
	}
	if (again != nullptr) {
		BulletClass * const bullet = again;
		again = nullptr;
		Library::Delta3::Detonated(bullet, CoordStruct{0, 0, 0});
	}
}

bool Asked_Of(std::vector<TechnoClass *> const & targets)
{
	if (asked.size() != targets.size()) {
		return false;
	}
	for (std::size_t i = 0; i < targets.size(); ++i) {
		if (asked[i].Target != targets[i]) {
			return false;
		}
	}
	return true;
}

void TestCrits()
{
	LentRules lent;
	UnitTypeClass & tank = *new UnitTypeClass("D3WTANK"); // kept
	tank.Strength = 200;
	InfantryTypeClass & spyType = *new InfantryTypeClass("D3WSPY"); // kept
	spyType.CanDisguise = true;
	spyType.PermaDisguise = true;
	spyType.Strength = 100;
	WarheadTypeClass & crit = *new WarheadTypeClass("D3WCRIT"); // kept
	crit.CellSpread = 2.0f;
	WarheadTypeClass & low = *new WarheadTypeClass("D3WLOW"); // kept
	low.CellSpread = 2.0f;
	WarheadTypeClass & boom = *new WarheadTypeClass("D3WBOOM"); // kept
	WarheadTypeClass & quiet = *new WarheadTypeClass("D3WQUIET"); // kept
	AnimTypeClass & plain = *new AnimTypeClass("D3WPLAIN");   // kept
	AnimTypeClass & spark1 = *new AnimTypeClass("D3WSPRK1");  // kept
	AnimTypeClass & spark2 = *new AnimTypeClass("D3WSPRK2");  // kept
	AnimTypeClass & splash = *new AnimTypeClass("D3WSPLSH");  // kept
	crit.AnimList.AddItem(&plain);
	CCINIClass ini;
	ini.WriteString("D3WCRIT", "RemoveDisguise", "yes");
	ini.WriteString("D3WCRIT", "Crit.Chance", "100%");
	ini.WriteString("D3WCRIT", "Crit.ExtraDamage", "30");
	ini.WriteString("D3WCRIT", "Crit.Affects", "units");
	ini.WriteString("D3WCRIT", "Crit.AnimList", "D3WSPRK1, D3WSPRK2");
	ini.WriteString("D3WLOW", "Crit.Chance", "1.0");
	ini.WriteString("D3WLOW", "Crit.ExtraDamage", "5");
	ini.WriteString("D3WLOW", "Crit.AffectBelowPercent", "50%");
	ini.WriteString("D3WLOW", "Crit.Warhead", "D3WBOOM");
	ini.WriteString("D3WQUIET", "Crit.Chance", "1.0");
	ini.WriteString("D3WQUIET", "Crit.ExtraDamage", "4");
	ini.WriteString("D3WQUIET", "Crit.SuppressWhenIntercepted", "yes");
	ini.WriteString("D3WGUARD", "Interceptor", "yes");
	ini.WriteString("D3WSHELL", "Interceptable", "yes");

	HouseTypeClass & country = *new HouseTypeClass("D3WLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ArrayIndex = 0;
	house->SideIndex = 0;

	Struck near;
	near.Type = &tank;
	Place(near, 1000, 1000);
	near.Owner = house.get();
	Struck hale;
	hale.Type = &tank;
	Place(hale, 1100, 1000);
	hale.Health = 150; // 75%
	hale.Owner = house.get();
	Struck sinker;
	sinker.Type = &tank;
	Place(sinker, 1000, 1100);
	sinker.IsSinking = true;
	sinker.Owner = house.get();
	FakeInfantry spy;
	spy.Type = &spyType;
	Place(spy, 900, 1000);
	spy.Owner = house.get();
	BulletClass & shell = *new BulletClass; // kept
	shell.Health = 30;

	Series(Library::Id::Delta3);
	for (WarheadTypeClass * warhead : {&crit, &low, &boom, &quiet}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	spy.Disguised = true;
	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, &shell);
	Check("delta3: a crit in percents", Blows_On(&near) == 1 && blows.front().Damage == 30);
	Check("delta3: a sinking unit passed over", Blows_On(&sinker) == 0);
	Check("delta3: a PermaDisguise soldier's disguise off", !spy.Disguised);
	Check("delta3: the AnimList pick gives way, by damage", Library::Delta2::Crit_Anim(&shell, &plain) == &spark2);
	Check("delta3: once", Library::Delta2::Crit_Anim(&shell, &plain) == &plain);
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, &shell);
	Check("delta3: a splash stays", Library::Delta2::Crit_Anim(&shell, &splash) == &splash);
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, &shell);
	Check("delta3: no pick at all: the crit's", Library::Delta2::Crit_Anim(&shell, nullptr) == &spark2);
	shell.Health = 10;
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, &shell);
	Check("delta3: little damage: the first", Library::Delta2::Crit_Anim(&shell, &plain) == &spark1);
	shell.Health = 30;
	// Nothing hit (the units are far): no animation.
	Library::Delta2::Detonated(&crit, CoordStruct{8000, 8000, 0}, nullptr, nullptr, &shell);
	Check("delta3: no crit, no crit animation", Library::Delta2::Crit_Anim(&shell, &plain) == &plain);

	// Crit.AffectBelowPercent= and Crit.Warhead=.
	asked.clear();
	blows.clear();
	auto const real = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	Library::Delta2::Detonated(&low, CoordStruct{1000, 1000, 0}, &near, nullptr);
	Library::Delta3::Detonation = real;
	bool const warheadOnNear = asked.size() == 1 && asked[0].Target == &near && asked[0].Warhead == &boom
		&& asked[0].Damage == 5 && asked[0].Firer == &near;
	Check("delta3: Crit.Warhead= on the one at half strength, not the hale", warheadOnNear && blows.empty());

	// Crit.SuppressWhenIntercepted=.
	UnitTypeClass & guardType = *new UnitTypeClass("D3WGUARD"); // kept
	BulletTypeClass & shellType = *new BulletTypeClass("D3WSHELL"); // kept
	Library::Read_Techno_Type(&guardType, &ini);
	Library::Read_Bullet_Type(&shellType, &ini);
	FakeUnit guard;
	guard.Type = &guardType;
	TypedFakeBullet caught;
	caught.Type = &shellType;
	caught.IsAlive = true;
	Library::Delta2::Interceptor_Hit(&guard, &caught);
	Check("delta3: intercepted", Library::Delta2::Intercepted(&caught));
	blows.clear();
	Library::Delta2::Detonated(&quiet, CoordStruct{1000, 1000, 0}, nullptr, &near, &caught);
	Check("delta3: no crit from an intercepted bullet", blows.empty());
	Library::Delta2::Detonated(&quiet, CoordStruct{1000, 1000, 0}, nullptr, &near, &shell);
	Check("delta3: from another, the crit", Blows_On(&near) == 1);

	// Delta 2: the sinking unit hit, the PermaDisguise kept, no Crit.Warhead=.
	Series(Library::Id::Delta2);
	ini.WriteString("D3WCRIT", "Crit.Chance", "1.0");
	ini.WriteString("D3WCRIT", "Crit.AnimList", "none"); // Delta 2 would make them on each
	for (WarheadTypeClass * warhead : {&crit, &low, &boom, &quiet}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	spy.Disguised = true;
	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, &shell);
	Check("delta2: the sinking unit hit too", Blows_On(&sinker) == 1 && Blows_On(&near) == 1);
	Check("delta2: the PermaDisguise put back", spy.Disguised);
	Check("delta2: the AnimList pick kept", Library::Delta2::Crit_Anim(&shell, &plain) == &plain);
	spy.Location = CoordStruct{8000, 8000, 0}; // out of reach: Delta 2 hits every kind
	blows.clear();
	Library::Delta2::Detonated(&low, CoordStruct{1000, 1000, 0}, nullptr, &near);
	Check("delta2: plain extra damage, the hale too", Blows_On(&near) == 1 && Blows_On(&hale) == 1
		&& blows.front().Damage == 5);

	Library::Clear();
	near.Owner = hale.Owner = sinker.Owner = spy.Owner = nullptr;
}

void TestKeys()
{
	WarheadTypeClass & keyed = *new WarheadTypeClass("D3WKEYS"); // kept
	WarheadTypeClass & odd = *new WarheadTypeClass("D3WODD");    // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D3WPLN");  // kept
	CCINIClass ini;
	ini.WriteString("D3WKEYS", "TransactMoney", "100");
	ini.WriteString("D3WKEYS", "TransactMoney.Display", "yes");
	ini.WriteString("D3WKEYS", "TransactMoney.Display.Houses", "enemies");
	ini.WriteString("D3WKEYS", "TransactMoney.Display.Offset", "5,-7");
	ini.WriteString("D3WKEYS", "NotHuman.DeathSequence", "3");
	ini.WriteString("D3WKEYS", "AllowDamageOnSelf", "yes");
	ini.WriteString("D3WKEYS", "DecloakDamagedTargets", "no");
	ini.WriteString("D3WKEYS", "ShakeIsLocal", "yes");
	ini.WriteString("D3WODD", "NotHuman.DeathSequence", "9");
	CoordStruct const here{1000, 1000, 0};
	int const die1 = static_cast<int>(Sequence::Die1);
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;

	Series(Library::Id::Delta2);
	Library::Read_Warhead_Type(&keyed, &ini);
	Check("delta2: Die1", Library::Delta3::Death_Sequence(&keyed, die1) == die1);
	Check("delta2: no self damage, decloaks, shakes", !Library::Delta3::Damages_Self(&keyed)
		&& Library::Delta3::Decloaks(&keyed) && Library::Delta3::Shake_Here(&keyed, here));

	Series(Library::Id::Delta3);
	for (WarheadTypeClass * warhead : {&keyed, &odd, &plain}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	Check("delta3: Die3", Library::Delta3::Death_Sequence(&keyed, die1) == static_cast<int>(Sequence::Die3));
	Check("delta3: 9 is none", Library::Delta3::Death_Sequence(&odd, die1) == die1);
	Check("delta3: self damage, stays cloaked", Library::Delta3::Damages_Self(&keyed) && !Library::Delta3::Decloaks(&keyed));
	Check("delta3: the defaults", !Library::Delta3::Damages_Self(&plain) && Library::Delta3::Decloaks(&plain));
	Check("delta3: local, no view: no shake", !Library::Delta3::Shake_Here(&keyed, here));
	Check("delta3: not local: shakes", Library::Delta3::Shake_Here(&plain, here));

	// The money text: to the enemies of the firer's house (and an observer).
	HouseTypeClass & country = *new HouseTypeClass("D3WMONEY"); // kept
	auto ours = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	ours->Type = theirs->Type = &country;
	ours->ArrayIndex = 0;
	theirs->ArrayIndex = 1;
	static UnitTypeClass gunType;
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = ours.get();
	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &keyed;
	shot.Owner = &gun;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::Observer = nullptr;
	int const before = Library::Gamma7::Cash_Texts();
	HouseClass::CurrentPlayer = theirs.get();
	Library::Delta3::Detonated(&shot, here);
	Check("delta3: an enemy sees the money", Library::Gamma7::Cash_Texts() == before + 1);
	HouseClass::CurrentPlayer = ours.get();
	Library::Delta3::Detonated(&shot, here);
	Check("delta3: the firer's own house does not", Library::Gamma7::Cash_Texts() == before + 1);
	HouseClass::Observer = ours.get();
	Library::Delta3::Detonated(&shot, here);
	Check("delta3: an observer sees all", Library::Gamma7::Cash_Texts() == before + 2);
	HouseClass::Observer = nullptr;
	shot.Owner = nullptr;
	HouseClass::CurrentPlayer = theirs.get();
	Library::Delta3::Detonated(&shot, here);
	Check("delta3: no firer, no money moved, no text", Library::Gamma7::Cash_Texts() == before + 2);

	Series(Library::Id::Delta2);
	shot.Owner = &gun;
	int const delta2Before = Library::Gamma7::Cash_Texts();
	Library::Delta3::Detonated(&shot, here);
	Check("delta2: no text", Library::Gamma7::Cash_Texts() == delta2Before);

	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	TacticalClass::Instance = savedTactical;
	gun.Owner = nullptr;
	shot.Owner = nullptr;
	Library::Clear();
}

void TestOnAll()
{
	UnitTypeClass & tank = *new UnitTypeClass("D3WOTANK");     // kept
	UnitTypeClass & skipped = *new UnitTypeClass("D3WOIGN");   // kept
	UnitTypeClass & armored = *new UnitTypeClass("D3WOARM");   // kept
	UnitTypeClass & only = *new UnitTypeClass("D3WOONLY");     // kept
	InfantryTypeClass & soldier = *new InfantryTypeClass("D3WOMAN"); // kept
	armored.Armor = 1;
	WarheadTypeClass & all = *new WarheadTypeClass("D3WOALL");   // kept
	WarheadTypeClass & typed = *new WarheadTypeClass("D3WOTYP"); // kept
	WarheadTypeClass & none = *new WarheadTypeClass("D3WONONE"); // kept
	for (WarheadTypeClass * warhead : {&all, &typed, &none}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
	}
	all.Verses[1] = 0.0;
	CCINIClass ini;
	ini.WriteString("D3WOALL", "DetonateOnAllMapObjects", "yes");
	ini.WriteString("D3WOALL", "DetonateOnAllMapObjects.AffectTargets", "units, infantry");
	ini.WriteString("D3WOALL", "DetonateOnAllMapObjects.AffectHouses", "enemies");
	ini.WriteString("D3WOALL", "DetonateOnAllMapObjects.IgnoreTypes", "D3WOIGN");
	ini.WriteString("D3WOALL", "DetonateOnAllMapObjects.RequireVerses", "yes");
	ini.WriteString("D3WOTYP", "DetonateOnAllMapObjects", "yes");
	ini.WriteString("D3WOTYP", "DetonateOnAllMapObjects.AffectTargets", "all");
	ini.WriteString("D3WOTYP", "DetonateOnAllMapObjects.AffectHouses", "all");
	ini.WriteString("D3WOTYP", "DetonateOnAllMapObjects.AffectTypes", "D3WOONLY");
	ini.WriteString("D3WONONE", "DetonateOnAllMapObjects", "yes");

	HouseTypeClass & country = *new HouseTypeClass("D3WOLAND"); // kept
	auto ours = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	ours->Type = theirs->Type = &country;
	ours->ArrayIndex = 0;
	theirs->ArrayIndex = 1;

	FakeUnit gun;
	gun.Type = &tank;
	Place(gun, 100, 100);
	gun.Owner = ours.get();
	FakeUnit enemy;
	enemy.Type = &tank;
	Place(enemy, 2000, 2000);
	enemy.Owner = theirs.get();
	FakeUnit ignored;
	ignored.Type = &skipped;
	Place(ignored, 2100, 2000);
	ignored.Owner = theirs.get();
	FakeUnit plated;
	plated.Type = &armored;
	Place(plated, 2200, 2000);
	plated.Owner = theirs.get();
	FakeUnit sunk;
	sunk.Type = &tank;
	Place(sunk, 2300, 2000);
	sunk.IsSinking = true;
	sunk.Owner = theirs.get();
	FakeUnit listed;
	listed.Type = &only;
	Place(listed, 2400, 2000);
	listed.Owner = ours.get();
	FakeInfantry man;
	man.Type = &soldier;
	Place(man, 2500, 2000);
	man.Owner = theirs.get();

	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &all;
	shot.Owner = &gun;
	shot.Health = 40;

	auto const real = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	Series(Library::Id::Delta3);
	for (WarheadTypeClass * warhead : {&all, &typed, &none}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: the enemies' units and infantry, Verses not 0, not ignored, not sinking", Asked_Of({&enemy, &man}));
	Check("delta3: the bullet's damage, the firer", !asked.empty() && asked[0].Damage == 40 && asked[0].Firer == &gun
		&& asked[0].Warhead == &all);

	// No firing house: the houses do not count.
	BulletClass & stray = *new BulletClass; // kept
	stray.WH = &all;
	stray.Health = 40;
	asked.clear();
	Library::Delta3::Detonated(&stray, CoordStruct{0, 0, 0});
	Check("delta3: no house known: every house", Asked_Of({&gun, &enemy, &listed, &man}));

	// The types listed narrow it.
	shot.WH = &typed;
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: only the types listed", Asked_Of({&listed}));

	// Nothing given: nothing.
	shot.WH = &none;
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: no targets or houses: nothing", asked.empty());

	// Its own detonations start no more.
	shot.WH = &typed;
	again = &shot;
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: not again from inside", Asked_Of({&listed}) && again == nullptr);

	// A target the first one's blast replaced (its address taken by a
	// new object, as Ares' rubble does) is passed over.
	shot.WH = &all;
	enemy.UniqueID = 501;
	man.UniqueID = 502;
	renewed = &man;
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: not one made anew at a target's address", Asked_Of({&enemy}) && renewed == nullptr);

	Series(Library::Id::Delta2);
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta2: nothing", asked.empty());

	Library::Delta3::Detonation = real;
	Library::Clear();
	for (TechnoClass * techno : std::vector<TechnoClass *>{&gun, &enemy, &ignored, &plated, &sunk, &listed, &man}) {
		techno->Owner = nullptr;
	}
	shot.Owner = nullptr;
}

// A unit that answers its layer itself (the shield's update asks for it;
// FakeUnit's would ask the locomotor it lacks, E_POINTER without fixes).
struct Grounded : FakeUnit {
	Layer InWhichLayer() const override { return Layer::Ground; }
};

void TestOnAll4()
{
	UnitTypeClass & guarded = *new UnitTypeClass("D4WOGRD");          // kept
	BuildingTypeClass & cart = *new BuildingTypeClass("D4WOCART");    // kept
	WarheadTypeClass & blast = *new WarheadTypeClass("D4WOBLST");     // kept
	for (double & verse : blast.Verses) {
		verse = 1.0;
	}
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D4WOSHLD");
	ini.WriteString("D4WOSHLD", "Strength", "100");
	ini.WriteString("D4WOSHLD", "Armor", "heavy");
	ini.WriteString("D4WOGRD", "ShieldType", "D4WOSHLD");
	ini.WriteString("D4WOCART", "ConsideredVehicle", "yes");
	ini.WriteString("D4WOBLST", "DetonateOnAllMapObjects", "yes");
	ini.WriteString("D4WOBLST", "DetonateOnAllMapObjects.AffectTargets", "units");
	ini.WriteString("D4WOBLST", "DetonateOnAllMapObjects.AffectHouses", "all");
	ini.WriteString("D4WOBLST", "DetonateOnAllMapObjects.RequireVerses", "yes");
	int const heavy = ini.ReadArmorType("D4WOSHLD", "Armor", 0);
	blast.Verses[heavy] = 0.0;

	Grounded shielded;
	shielded.Type = &guarded;
	Place(shielded, 3000, 3000);
	FakeBuilding wagon;
	wagon.Type = &cart;
	Place(wagon, 3100, 3000);
	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &blast;
	shot.Health = 40;
	auto const real = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	auto read = [&]() {
		Library::Delta2::Read_Shield_Types(&ini);
		Library::Read_Techno_Type(&guarded, &ini);
		Library::Read_Techno_Type(&cart, &ini);
		Library::Read_Warhead_Type(&blast, &ini);
		Library::Delta2::Update_Shield(&shielded);
	};
	Series(Library::Id::Delta3);
	read();
	Check("delta3: the shield stands", Library::Delta2::Shield_Strength(&shielded) > 0);
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta3: the techno's own armor; the building not a unit", Asked_Of({&shielded}));
	Series(Library::Id::Delta4);
	read();
	Check("delta4: the shield stands", Library::Delta2::Shield_Strength(&shielded) > 0);
	asked.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{0, 0, 0});
	Check("delta4: the shield's armor (0%) skips it; the vehicle-like building is a unit", Asked_Of({&wagon}));
	Library::Delta3::Detonation = real;
	Library::Clear();
	wagon.InLimbo = true; // never placed on the map's cells
}

// What LaunchSW= launched.
struct Launched
{
	SuperClass * Super;
	CellStruct Cell;
	bool Player;
};
std::vector<Launched> launched;

void Record_Launch(SuperClass * super, CellStruct const & cell, bool isPlayer)
{
	launched.push_back(Launched{super, cell, isPlayer});
}

void TestLaunch()
{
	SuperWeaponTypeClass & first = *new SuperWeaponTypeClass("D3WSW1");  // kept
	SuperWeaponTypeClass & second = *new SuperWeaponTypeClass("D3WSW2"); // kept
	WarheadTypeClass & real = *new WarheadTypeClass("D3WLSW");   // kept
	WarheadTypeClass & free = *new WarheadTypeClass("D3WLSWF");  // kept
	CCINIClass ini;
	ini.WriteString("D3WLSW", "LaunchSW", "D3WSW1, D3WSW2, D3WNOSW");
	ini.WriteString("D3WLSWF", "LaunchSW", "D3WSW2");
	ini.WriteString("D3WLSWF", "LaunchSW.RealLaunch", "no");

	HouseTypeClass & country = *new HouseTypeClass("D3WSLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	SuperClass had{};
	had.Type = &first;
	had.Owner = house.get();
	had.IsPresent = true;
	SuperClass hadNot{};
	hadNot.Type = &second;
	hadNot.Owner = house.get();
	hadNot.IsPresent = false;
	house->Supers.AddItem(&had);
	house->Supers.AddItem(&hadNot);
	static UnitTypeClass gunType;
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = house.get();
	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &real;
	shot.Owner = &gun;
	CoordStruct const where{5 * 256 + 10, 7 * 256 + 200, 0};
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = house.get();
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Record_Launch;

	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&real, &ini);
	Library::Read_Warhead_Type(&free, &ini);
	launched.clear();
	Library::Delta3::Detonated(&shot, where);
	Check("delta3: a real launch: only the weapon the house has, at the cell, the player's",
		launched.size() == 1 && launched[0].Super == &had && launched[0].Cell.X == 5 && launched[0].Cell.Y == 7
		&& launched[0].Player);
	shot.WH = &free;
	launched.clear();
	Library::Delta3::Detonated(&shot, where);
	Check("delta3: not real: launched all the same", launched.size() == 1 && launched[0].Super == &hadNot);
	HouseClass::CurrentPlayer = nullptr;
	launched.clear();
	Library::Delta3::Detonated(&shot, where);
	Check("delta3: not the player's", launched.size() == 1 && !launched[0].Player);
	shot.Owner = nullptr;
	launched.clear();
	Library::Delta3::Detonated(&shot, where);
	Check("delta3: no house, nothing", launched.empty());

	Series(Library::Id::Delta2);
	shot.Owner = &gun;
	launched.clear();
	Library::Delta3::Detonated(&shot, where);
	Check("delta2: nothing", launched.empty());

	Library::Delta3::Super_Launch = realLaunch;
	HouseClass::CurrentPlayer = savedPlayer;
	house->Supers.Clear();
	gun.Owner = nullptr;
	shot.Owner = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestCrits();
	TestKeys();
	TestOnAll();
	TestOnAll4();
	TestLaunch();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
