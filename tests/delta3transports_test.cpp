// Library Delta 3 (Phobos 0.3), batch d-3b: the transport and upkeep keys.
// PassengerDeletion.*= (the passenger aboard longest after Rate frames
// times its Size=, the grinder's refund with Soylent=, friends' only with
// SoylentFriendlies=); Passengers.SyncOwner= (the passengers asked to take
// the new owner, not abducted ones; the old one back after leaving, not
// with RevertOnExit=no); AutoFire= (its own cell or itself, only with no
// target); AutoDeath.*= (out of ammo: killed by the C4 warhead; after the
// delay: removed; a building with a build-up: sold, without one: killed);
// the OpenTopped.*= overrides (by themselves and through
// TechnoClass::GetWeaponRange) and Explodes.KillPassengers=. Delta 2
// keeps gamemd's ways. TechnoClass::Update, SetOwningHouse, GetFireError,
// the damage, the threat scans, ReceiveDamage and TemporalClass::Update
// are checked by the code review. Expected values by hand.
// AutoDeath= of a parasite inside its victim: let go, then dies there.
// Delta 4 (Phobos 0.4): UseCostAsRate= (the cost times CostMultiplier=,
// at most CostRateCap=), AllowedHouses= (the enemy aboard longest),
// SoylentMultiplier= on the whole cost, the refund shown with
// DisplaySoylent=, the transport scoring the kill (not with DontScore=), a
// Gunner= transport's next gunner, and the countdown held under EMP.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "parasite/parasiteclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void Place(ObjectClass & object, int x, int y)
{
	object.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
}

void TestDeletion(HouseClass & house)
{
	UnitTypeClass & truck = *new UnitTypeClass("D3XTRUCK");       // kept
	UnitTypeClass & grinder = *new UnitTypeClass("D3XGRIND");     // kept
	InfantryTypeClass & big = *new InfantryTypeClass("D3XBIG");   // kept
	InfantryTypeClass & small = *new InfantryTypeClass("D3XSMALL"); // kept
	big.TechnoTypeClass::Size = 2.0; // (InfantryTypeClass::Size() is a slot)
	big.Cost = 300;
	small.TechnoTypeClass::Size = 1.0;
	CCINIClass ini;
	ini.WriteString("D3XTRUCK", "PassengerDeletion.Rate", "10");
	ini.WriteString("D3XTRUCK", "PassengerDeletion.Soylent", "yes");
	ini.WriteString("D3XGRIND", "PassengerDeletion.Rate", "10");
	ini.WriteString("D3XGRIND", "PassengerDeletion.Rate.SizeMultiply", "no");
	ini.WriteString("D3XGRIND", "PassengerDeletion.Soylent", "yes");
	Series(Library::Id::Delta3);
	Read(ini, {&truck, &grinder, &big, &small});

	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &truck;
	carrier.Owner = &house;
	Place(carrier, 5, 5);
	FakeInfantry & first = *new FakeInfantry;  // kept
	FakeInfantry & second = *new FakeInfantry; // kept
	first.Type = &big;
	second.Type = &small;
	carrier.Passengers.AddPassenger(&first);
	carrier.Passengers.AddPassenger(&second); // the chain: second, first
	int const refund = big.GetRefund(nullptr, false);
	int const balance = house.Balance;
	Unsorted::CurrentFrame = 100;
	Library::Delta3::Update_Techno(&carrier);
	Unsorted::CurrentFrame = 119;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta3: aboard for 10 x Size 2 frames, not yet", first.UnInits == 0 && carrier.Passengers.NumPassengers == 2);
	Unsorted::CurrentFrame = 120;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta3: the passenger aboard longest goes", first.UnInits == 1 && second.UnInits == 0
		&& carrier.Passengers.NumPassengers == 1 && carrier.Passengers.FirstPassenger == &second);
	CheckIs("delta3: Soylent, the grinder's refund to the transport's owner", house.Balance - balance, refund);
	Library::Delta3::Update_Techno(&carrier);
	Unsorted::CurrentFrame = 129;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta3: the next one waits 10 x Size 1", second.UnInits == 0);
	Unsorted::CurrentFrame = 130;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta3: then goes", second.UnInits == 1 && carrier.Passengers.FirstPassenger == nullptr);

	FakeUnit & mill = *new FakeUnit;          // kept
	FakeInfantry & friendly = *new FakeInfantry; // kept
	mill.Type = &grinder;
	mill.Owner = &house;
	Place(mill, 6, 6);
	friendly.Type = &big;
	friendly.Owner = &house;
	mill.Passengers.AddPassenger(&friendly);
	int const before = house.Balance;
	Unsorted::CurrentFrame = 200;
	Library::Delta3::Update_Techno(&mill);
	Unsorted::CurrentFrame = 210;
	Library::Delta3::Update_Techno(&mill);
	Check("delta3: SizeMultiply=no, 10 frames", friendly.UnInits == 1);
	CheckIs("delta3: a friend pays nothing without SoylentFriendlies", house.Balance, before);

	FakeInfantry & late = *new FakeInfantry; // kept
	late.Type = &small;
	mill.Passengers.AddPassenger(&late);
	Series(Library::Id::Delta2);
	Library::Delta3::Update_Techno(&mill);
	Unsorted::CurrentFrame = 400;
	Library::Delta3::Update_Techno(&mill);
	Check("delta2: aboard as gamemd", late.UnInits == 0 && mill.Passengers.FirstPassenger == &late);
}

void TestDeletion4()
{
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;  // kept
	mine.Type = new HouseTypeClass("D4XMINE"); // kept
	foe.Type = new HouseTypeClass("D4XFOE");   // kept
	mine.ArrayIndex = 2;
	foe.ArrayIndex = 3;
	UnitTypeClass & bus = *new UnitTypeClass("D4XBUS");            // kept
	UnitTypeClass & ifv = *new UnitTypeClass("D4XIFV");            // kept
	InfantryTypeClass & dear = *new InfantryTypeClass("D4XDEAR");  // kept
	InfantryTypeClass & cheap = *new InfantryTypeClass("D4XCHEAP"); // kept
	dear.Cost = 300;
	dear.TechnoTypeClass::Size = 1.0;
	dear.IFVMode = 1;
	cheap.Cost = 100;
	cheap.TechnoTypeClass::Size = 1.0;
	cheap.IFVMode = 2;
	bus.Cost = 500;
	ifv.Cost = 500;
	ifv.Gunner = true;
	CCINIClass ini;
	ini.WriteString("D4XBUS", "PassengerDeletion.UseCostAsRate", "yes");
	ini.WriteString("D4XBUS", "PassengerDeletion.CostMultiplier", "50%");
	ini.WriteString("D4XBUS", "PassengerDeletion.CostRateCap", "100");
	ini.WriteString("D4XBUS", "PassengerDeletion.Soylent", "yes");
	ini.WriteString("D4XBUS", "PassengerDeletion.SoylentMultiplier", "2.0");
	ini.WriteString("D4XBUS", "PassengerDeletion.AllowedHouses", "enemies");
	ini.WriteString("D4XBUS", "PassengerDeletion.DisplaySoylent", "yes");
	ini.WriteString("D4XIFV", "PassengerDeletion.Rate", "10");
	ini.WriteString("D4XIFV", "PassengerDeletion.DontScore", "yes");
	Series(Library::Id::Delta4);
	Read(ini, {&bus, &ifv, &dear, &cheap});
	HouseClass * const player = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &mine;
	Library::Gamma7::Reset_Cash();

	FakeUnit & coach = *new FakeUnit; // kept
	coach.Type = &bus;
	coach.Owner = &mine;
	Place(coach, 8, 8);
	FakeInfantry & friendly = *new FakeInfantry; // kept
	FakeInfantry & older = *new FakeInfantry;    // kept
	FakeInfantry & newer = *new FakeInfantry;    // kept
	friendly.Type = &dear;
	friendly.Owner = &mine;
	older.Type = &dear;
	older.Owner = &foe;
	newer.Type = &cheap;
	newer.Owner = &foe;
	coach.Passengers.AddPassenger(&friendly);
	coach.Passengers.AddPassenger(&older);
	coach.Passengers.AddPassenger(&newer); // the chain: newer, older, friendly
	int const balance = mine.Balance;
	int const points = mine.PointTotal;
	Unsorted::CurrentFrame = 1000;
	Library::Delta3::Update_Techno(&coach);
	Unsorted::CurrentFrame = 1099;
	Library::Delta3::Update_Techno(&coach);
	Check("delta4: 300 x 50% is 150 frames, capped at 100: not yet", older.UnInits == 0 && coach.Passengers.NumPassengers == 3);
	Unsorted::CurrentFrame = 1100;
	Library::Delta3::Update_Techno(&coach);
	Check("delta4: the enemy aboard longest goes, not the friend", older.UnInits == 1 && friendly.UnInits == 0
		&& newer.UnInits == 0 && coach.Passengers.NumPassengers == 2);
	CheckIs("delta4: the whole cost, times SoylentMultiplier=2", mine.Balance - balance, 600);
	CheckIs("delta4: scored as the transport's kill", mine.PointTotal - points, 300);
	int shown = 0;
	unsigned color = 1;
	Check("delta4: DisplaySoylent= shows it", Library::Gamma7::Last_Shown_Text(&shown, &color) && shown == 600);
	Library::Delta3::Update_Techno(&coach);
	Unsorted::CurrentFrame = 1149;
	Library::Delta3::Update_Techno(&coach);
	Check("delta4: the next enemy: 100 x 50%, not yet", newer.UnInits == 0);
	Unsorted::CurrentFrame = 1150;
	Library::Delta3::Update_Techno(&coach);
	Check("delta4: then it goes", newer.UnInits == 1);
	for (int frame = 1151; frame < 1400; ++frame) {
		Unsorted::CurrentFrame = frame;
		Library::Delta3::Update_Techno(&coach);
	}
	Check("delta4: AllowedHouses=enemies: the friend stays", friendly.UnInits == 0
		&& coach.Passengers.NumPassengers == 1 && coach.Passengers.FirstPassenger == &friendly);

	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &ifv;
	carrier.Owner = &mine;
	Place(carrier, 9, 9);
	FakeInfantry & gunner = *new FakeInfantry; // kept
	FakeInfantry & spare = *new FakeInfantry;  // kept
	gunner.Type = &dear;
	gunner.Owner = &foe;
	spare.Type = &cheap;
	spare.Owner = &foe;
	carrier.Passengers.AddPassenger(&gunner);
	carrier.ReceiveGunner(&gunner);
	carrier.Passengers.AddPassenger(&spare);
	CheckIs("delta4: the first aboard mans the weapon", carrier.CurrentWeaponNumber, 1);
	int const before = mine.PointTotal;
	Unsorted::CurrentFrame = 2000;
	Library::Delta3::Update_Techno(&carrier);
	Unsorted::CurrentFrame = 2010;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta4: Rate=10: the gunner goes", gunner.UnInits == 1 && carrier.Passengers.FirstPassenger == &spare);
	Check("delta4: the gunner is let go", carrier.GunnersRemoved == 1 && carrier.LastGunnerRemoved == &gunner);
	CheckIs("delta4: the one aboard now mans the weapon (IFVMode=2)", carrier.CurrentWeaponNumber, 2);
	CheckIs("delta4: DontScore=yes: no score", mine.PointTotal, before);
	Library::Delta3::Update_Techno(&carrier);
	carrier.EMPLockRemaining = 50;
	for (int frame = 2011; frame <= 2030; ++frame) {
		Unsorted::CurrentFrame = frame;
		Library::Delta3::Update_Techno(&carrier);
		Library::Delta3::Update_Techno(&carrier); // twice in a frame: held once
	}
	Check("delta4: under EMP the countdown waits", spare.UnInits == 0);
	carrier.EMPLockRemaining = 0;
	for (int frame = 2031; frame < 2040; ++frame) {
		Unsorted::CurrentFrame = frame;
		Library::Delta3::Update_Techno(&carrier);
	}
	Check("delta4: 20 frames held: not before 2040", spare.UnInits == 0);
	Unsorted::CurrentFrame = 2040;
	Library::Delta3::Update_Techno(&carrier);
	Check("delta4: then it goes", spare.UnInits == 1 && carrier.Passengers.FirstPassenger == nullptr);
	Check("delta4: emptied: the last gunner let go", carrier.GunnersRemoved == 2 && carrier.LastGunnerRemoved == &spare);
	HouseClass::CurrentPlayer = player;
}

void TestSync(HouseClass & house, HouseClass & enemy)
{
	UnitTypeClass & ifv = *new UnitTypeClass("D3XIFV");   // kept
	UnitTypeClass & keep = *new UnitTypeClass("D3XKEEP"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3XVAN"); // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D3XGI"); // kept
	CCINIClass ini;
	ini.WriteString("D3XIFV", "Passengers.SyncOwner", "yes");
	ini.WriteString("D3XKEEP", "Passengers.SyncOwner", "yes");
	ini.WriteString("D3XKEEP", "Passengers.SyncOwner.RevertOnExit", "no");
	Series(Library::Id::Delta3);
	Read(ini, {&ifv, &keep, &plain, &man});

	FakeUnit & carrier = *new FakeUnit;     // kept
	FakeInfantry & rider = *new FakeInfantry; // kept
	FakeInfantry & taken = *new FakeInfantry; // kept
	carrier.Type = &ifv;
	carrier.Owner = &enemy; // just changed hands
	for (FakeInfantry * man_ : {&rider, &taken}) {
		man_->Type = &man;
		man_->Owner = &house;
		carrier.Passengers.AddPassenger(man_);
		man_->Transporter = &carrier;
	}
	Library::Delta3::Abducted(&taken);
	Library::Delta3::Sync_Passengers(&carrier);
	Check("delta3: SyncOwner, the passenger takes the new owner", rider.OwningHousesSet == 1
		&& rider.LastOwningHouseSet == &enemy && !rider.LastOwningHouseAnnounce);
	CheckIs("delta3: not an abducted one", taken.OwningHousesSet, 0);
	Check("delta3: Synced", Library::Delta3::Synced(&carrier));

	Library::Delta3::Update_Techno(&rider);
	CheckIs("delta3: no revert while aboard", rider.OwningHousesSet, 1);
	carrier.Passengers.RemovePassenger(&rider);
	rider.Transporter = nullptr;
	Place(rider, 7, 7);
	Library::Delta3::Update_Techno(&rider);
	Check("delta3: out, the old owner back", rider.OwningHousesSet == 2 && rider.LastOwningHouseSet == &house);
	Library::Delta3::Update_Techno(&rider);
	CheckIs("delta3: once", rider.OwningHousesSet, 2);

	FakeUnit & other = *new FakeUnit;        // kept
	FakeInfantry & stays = *new FakeInfantry; // kept
	other.Type = &keep;
	other.Owner = &enemy;
	stays.Type = &man;
	stays.Owner = &house;
	other.Passengers.AddPassenger(&stays);
	stays.Transporter = &other;
	Library::Delta3::Sync_Passengers(&other);
	other.Passengers.RemovePassenger(&stays);
	stays.Transporter = nullptr;
	Place(stays, 8, 8);
	Library::Delta3::Update_Techno(&stays);
	Check("delta3: RevertOnExit=no keeps the new owner", stays.OwningHousesSet == 1 && stays.LastOwningHouseSet == &enemy);

	FakeUnit & van = *new FakeUnit;         // kept
	FakeInfantry & sits = *new FakeInfantry; // kept
	van.Type = &plain;
	van.Owner = &enemy;
	sits.Type = &man;
	sits.Owner = &house;
	van.Passengers.AddPassenger(&sits);
	Library::Delta3::Sync_Passengers(&van);
	Check("delta3: no key, gamemd's", sits.OwningHousesSet == 0 && !Library::Delta3::Synced(&van));
	Series(Library::Id::Delta2);
	FakeInfantry & later = *new FakeInfantry; // kept
	later.Type = &man;
	later.Owner = &house;
	carrier.Passengers.AddPassenger(&later);
	Library::Delta3::Sync_Passengers(&carrier);
	Check("delta2: gamemd's", later.OwningHousesSet == 0 && !Library::Delta3::Synced(&carrier));
}

void TestAutoFire(HouseClass & house)
{
	UnitTypeClass & cell = *new UnitTypeClass("D3XPULSE"); // kept
	UnitTypeClass & self = *new UnitTypeClass("D3XSELF");  // kept
	CCINIClass ini;
	ini.WriteString("D3XPULSE", "AutoFire", "yes");
	ini.WriteString("D3XSELF", "AutoFire", "yes");
	ini.WriteString("D3XSELF", "AutoFire.TargetSelf", "yes");
	Series(Library::Id::Delta3);
	Read(ini, {&cell, &self});
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &cell;
	unit.Owner = &house;
	Place(unit, 5, 6);
	Library::Delta3::Update_Techno(&unit);
	Check("delta3: AutoFire, its own cell", unit.TargetsSet == 1 && unit.LastTargetSet != nullptr
		&& unit.LastTargetSet == unit.GetCell());
	unit.Type = &self;
	unit.LastTargetSet = nullptr;
	Library::Delta3::Update_Techno(&unit);
	Check("delta3: AutoFire.TargetSelf, itself", unit.TargetsSet == 2 && unit.LastTargetSet == &unit);
	unit.Target = &house;
	Library::Delta3::Update_Techno(&unit);
	CheckIs("delta3: not with a target", unit.TargetsSet, 2);
	unit.Target = nullptr;
	Series(Library::Id::Delta2);
	Library::Delta3::Update_Techno(&unit);
	CheckIs("delta2: gamemd's", unit.TargetsSet, 2);

	// Phobos 0.5 renamed them AutoTargetOwnPosition= and .Self=: read
	// from Delta 6 only.
	UnitTypeClass & renamed = *new UnitTypeClass("D3XRENAMED"); // kept
	CCINIClass newer;
	newer.WriteString("D3XRENAMED", "AutoTargetOwnPosition", "yes");
	newer.WriteString("D3XRENAMED", "AutoTargetOwnPosition.Self", "yes");
	unit.Type = &renamed;
	Series(Library::Id::Delta5);
	Read(newer, {&renamed});
	Library::Delta3::Update_Techno(&unit);
	CheckIs("delta5: the new names not read", unit.TargetsSet, 2);
	Series(Library::Id::Delta6);
	Read(newer, {&renamed});
	unit.LastTargetSet = nullptr;
	Library::Delta3::Update_Techno(&unit);
	Check("delta6: AutoTargetOwnPosition.Self=, itself", unit.TargetsSet == 3 && unit.LastTargetSet == &unit);
	Series(Library::Id::Delta6);
	Read(ini, {&self});
	unit.Type = &self;
	unit.LastTargetSet = nullptr;
	Library::Delta3::Update_Techno(&unit);
	Check("delta6: the old names still read", unit.TargetsSet == 4 && unit.LastTargetSet == &unit);
	unit.Type = &cell;
}

void TestAutoDeath(HouseClass & house)
{
	UnitTypeClass & spent = *new UnitTypeClass("D3XSPENT");     // kept
	UnitTypeClass & timed = *new UnitTypeClass("D3XTIMED");     // kept
	BuildingTypeClass & booth = *new BuildingTypeClass("D3XBOOTH"); // kept
	spent.Ammo = 5;
	CCINIClass ini;
	ini.WriteString("D3XSPENT", "AutoDeath.Behavior", "kill");
	ini.WriteString("D3XSPENT", "AutoDeath.OnAmmoDepletion", "yes");
	ini.WriteString("D3XTIMED", "AutoDeath.Behavior", "vanish");
	ini.WriteString("D3XTIMED", "AutoDeath.AfterDelay", "30");
	ini.WriteString("D3XBOOTH", "AutoDeath.Behavior", "sell");
	ini.WriteString("D3XBOOTH", "AutoDeath.AfterDelay", "1");
	Series(Library::Id::Delta3);
	Read(ini, {&spent, &timed, &booth});

	FakeUnit & gun = *new FakeUnit; // kept
	gun.Type = &spent;
	gun.Owner = &house;
	Place(gun, 6, 5);
	gun.Ammo = 1;
	Check("delta3: ammo left, alive", !Library::Delta3::Update_Techno(&gun) && gun.DamagesReceived == 0);
	gun.Ammo = 0;
	Check("delta3: OnAmmoDepletion, killed", Library::Delta3::Update_Techno(&gun) && gun.DamagesReceived == 1
		&& gun.LastDamage == 100 && gun.LastDamageWarhead == RulesClass::Instance->C4Warhead
		&& gun.LastDamageIgnoredDefenses && gun.LastDamageAttacker == nullptr);

	FakeUnit & clock = *new FakeUnit; // kept
	clock.Type = &timed;
	clock.Owner = &house;
	Place(clock, 7, 6);
	Unsorted::CurrentFrame = 500;
	Library::Delta3::Update_Techno(&clock);
	Unsorted::CurrentFrame = 529;
	Check("delta3: AfterDelay, not yet", !Library::Delta3::Update_Techno(&clock) && clock.UnInits == 0);
	Unsorted::CurrentFrame = 530;
	Check("delta3: vanish, removed", Library::Delta3::Update_Techno(&clock) && clock.UnInits == 1
		&& clock.DamagesReceived == 0);

	// Phobos 0.4.0.2's fix, in every series: one vanishing from a tank
	// bunker lets the bunker go first.
	FakeUnit & tank = *new FakeUnit; // kept
	tank.Type = &timed;
	tank.Owner = &house;
	Place(tank, 7, 8);
	FakeBuilding & bunker = *new FakeBuilding; // kept
	bunker.Type = &booth;
	bunker.Owner = &house;
	Place(bunker, 8, 8);
	bunker.BunkerLinkedItem = &tank;
	tank.BunkerLinkedItem = &bunker;
	bunker.TankBunkerState = 1;
	Unsorted::CurrentFrame = 700;
	Library::Delta3::Update_Techno(&tank);
	Unsorted::CurrentFrame = 730;
	Check("delta3: vanish from a bunker, the bunker let go first", Library::Delta3::Update_Techno(&tank)
		&& tank.UnInits == 1 && bunker.BunkerLinkedItem == nullptr && tank.BunkerLinkedItem == nullptr
		&& bunker.TankBunkerState == 0);

	FakeBuilding & shop = *new FakeBuilding; // kept
	shop.Type = &booth;
	shop.Owner = &house;
	Place(shop, 8, 7);
	shop.HasBuildUp = true;
	Unsorted::CurrentFrame = 600;
	Library::Delta3::Update_Techno(&shop);
	Unsorted::CurrentFrame = 601;
	Library::Delta3::Update_Techno(&shop);
	Check("delta3: sell, a building with a build-up is sold", (shop.CurrentMission == Mission::Selling
		|| shop.QueuedMission == Mission::Selling) && shop.DamagesReceived == 0);
	FakeBuilding & stall = *new FakeBuilding; // kept
	stall.Type = &booth;
	stall.Owner = &house;
	Place(stall, 9, 8);
	Library::Delta3::Update_Techno(&stall);
	Unsorted::CurrentFrame = 602;
	Library::Delta3::Update_Techno(&stall);
	CheckIs("delta3: sell, without a build-up killed", stall.DamagesReceived, 1);

	// A parasite inside its victim lets go and dies there (0.4's crash
	// fix, kept for Delta 3 too).
	FakeUnit & leech = *new FakeUnit; // kept
	FakeUnit & host = *new FakeUnit;  // kept
	leech.Type = &timed;
	leech.Owner = &house;
	Place(leech, 9, 9);
	leech.InLimbo = true;
	host.Type = &timed;
	host.Owner = &house;
	Place(host, 9, 9);
	ParasiteClass & bite = *new ParasiteClass(&leech); // kept
	bite.Victim = &host;
	leech.ParasiteImUsing = &bite;
	host.ParasiteEatingMe = &leech;
	host.ParalysisTimer.Start(100);
	Unsorted::CurrentFrame = 700;
	Library::Delta3::Update_Techno(&leech);
	Unsorted::CurrentFrame = 730;
	Check("delta3: a parasite inside goes", Library::Delta3::Update_Techno(&leech) && leech.UnInits == 1
		&& leech.Health == 0 && leech.DamagesReceived == 0);
	Check("delta3: its victim lets go of it", host.ParasiteEatingMe == nullptr && bite.Victim == nullptr
		&& host.ParalysisTimer.GetTimeLeft() == 0);
	leech.ParasiteImUsing = nullptr;

	FakeUnit & late = *new FakeUnit; // kept
	late.Type = &spent;
	late.Owner = &house;
	Place(late, 6, 7);
	late.Ammo = 0;
	Series(Library::Id::Delta2);
	Check("delta2: gamemd's", !Library::Delta3::Update_Techno(&late) && late.DamagesReceived == 0);
	shop.Type = nullptr;
	stall.Type = nullptr;
}

// A soldier whose slot 245 asks Delta 6 first, as TechnoClass::
// SetOwningHouse does (tests/w11a_owner_test.cpp), then takes the house.
struct Defector : FakeInfantry
{
	bool SetOwningHouse(HouseClass * to, bool announce) override
	{
		Library::Delta6::Owner_Changing(this, Owner, to);
		FakeInfantry::SetOwningHouse(to, announce);
		Owner = to;
		return true;
	}
};

// Library Delta 6 (Phobos 0.5) AutoDeath.OnOwnerChange=.
void TestOwnerDeath(HouseClass & house, HouseClass & enemy)
{
	InfantryTypeClass & turncoat = *new InfantryTypeClass("D6XTURN"); // kept
	InfantryTypeClass & loyal = *new InfantryTypeClass("D6XLOYAL");   // kept
	UnitTypeClass & bus = *new UnitTypeClass("D6XBUS");               // kept
	CCINIClass ini;
	ini.WriteString("D6XTURN", "AutoDeath.Behavior", "kill");
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange", "yes");
	ini.WriteString("D6XLOYAL", "AutoDeath.Behavior", "kill");
	ini.WriteString("D6XLOYAL", "AutoDeath.OnOwnerChange", "yes");
	ini.WriteString("D6XBUS", "Passengers.SyncOwner", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
		Read(ini, {&turncoat, &loyal, &bus});
	};

	Defector & man = *new Defector; // kept
	man.Type = &turncoat;
	man.Owner = &house;
	Place(man, 10, 10);
	read(Library::Id::Delta5);
	man.SetOwningHouse(&enemy, false);
	Check("delta5 OnOwnerChange=yes: gamemd's, alive", !Library::Delta3::Update_Techno(&man) && man.DamagesReceived == 0);
	read(Library::Id::Delta6);
	Check("delta6: nothing due before a change", !Library::Delta3::Update_Techno(&man) && man.DamagesReceived == 0);
	man.SetOwningHouse(&house, false);
	Check("delta6: changed hands, killed at its update", Library::Delta3::Update_Techno(&man) && man.DamagesReceived == 1
		&& man.LastDamageWarhead == RulesClass::Instance->C4Warhead && man.LastDamageIgnoredDefenses);
	Check("delta6: once", !Library::Delta3::Update_Techno(&man) && man.DamagesReceived == 1);
	man.SetOwningHouse(&house, false);
	Check("delta6: the same house is no change", !Library::Delta6::Owner_Change_Due(&man));

	// Human to computer and back.
	house.IsHumanPlayer = true;
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange.HumanToComputer", "no");
	read(Library::Id::Delta6);
	man.SetOwningHouse(&enemy, false);
	Check("delta6 HumanToComputer=no: human to computer, alive", !Library::Delta6::Owner_Change_Due(&man));
	man.SetOwningHouse(&house, false);
	Check("delta6: computer to human, OnOwnerChange='s", Library::Delta6::Owner_Change_Due(&man));
	Library::Delta3::Forget_Transport(&man);
	Check("delta6: forgotten when it goes", !Library::Delta6::Owner_Change_Due(&man));
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange", "no");
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange.HumanToComputer", "yes");
	read(Library::Id::Delta6);
	man.SetOwningHouse(&enemy, false);
	Check("delta6 OnOwnerChange=no, HumanToComputer=yes: due", Library::Delta6::Owner_Change_Due(&man));
	Library::Delta3::Forget_Transport(&man);
	man.SetOwningHouse(&house, false);
	Check("delta6 ComputerToHuman not given: OnOwnerChange=no's", !Library::Delta6::Owner_Change_Due(&man));
	house.IsHumanPlayer = false;
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange", "yes");
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange.HumanToComputer", "");

	// A synced passenger: boarding changes hands; the owner it gets back
	// on leaving is a change unless IgnoreRevertOnExit=.
	ini.WriteString("CombatDamage", "AutoDeath.OnOwnerChange.IgnoreRevertOnExit", "yes");
	ini.WriteString("D6XTURN", "AutoDeath.OnOwnerChange.IgnoreRevertOnExit", "no");
	read(Library::Id::Delta6);
	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &bus;
	carrier.Owner = &enemy;
	Defector & rider = *new Defector; // kept
	Defector & stays = *new Defector; // kept
	rider.Type = &turncoat;
	stays.Type = &loyal;
	for (Defector * aboard : {&rider, &stays}) {
		aboard->Owner = &house;
		Place(*aboard, 11, 11);
		aboard->InLimbo = true;
		carrier.Passengers.AddPassenger(aboard);
		aboard->Transporter = &carrier;
	}
	Library::Delta3::Sync_Passengers(&carrier);
	Check("delta6: boarding a SyncOwner= transport changes hands", rider.Owner == &enemy && stays.Owner == &enemy
		&& Library::Delta6::Owner_Change_Due(&rider) && Library::Delta6::Owner_Change_Due(&stays));
	Library::Delta6::Forget_Owner_Change(&rider); // as if already asked (Delta 3's saved owners kept)
	Library::Delta6::Forget_Owner_Change(&stays);
	for (Defector * aboard : {&rider, &stays}) {
		carrier.Passengers.RemovePassenger(aboard);
		aboard->Transporter = nullptr;
		Place(*aboard, 11, 11);
	}
	Check("delta6 the type's IgnoreRevertOnExit=no: the old owner back, killed",
		Library::Delta3::Update_Techno(&rider) && rider.Owner == &house && rider.DamagesReceived == 1);
	Check("delta6 [CombatDamage] IgnoreRevertOnExit=yes: the old owner back, alive",
		!Library::Delta3::Update_Techno(&stays) && stays.Owner == &house && stays.DamagesReceived == 0);
	Library::Clear();
	Check("cleared", !Library::Delta6::Owner_Change_Due(&rider));
}

// Library Delta 6 (Phobos 0.5): OpenTopped.AllowFiringIfAttackedByLocomotor=,
// OpenTransport.RangeBonus=, OpenTransport.DamageMultiplier=.
// Delta 6 (Phobos 0.5) AutoDeath.AllowLimboed= ([CombatDamage]'s, yes): no
// death by AutoDeath= while in limbo.
void TestLimboDeath(HouseClass & house, HouseClass & enemy)
{
	InfantryTypeClass & ghost = *new InfantryTypeClass("D6XGHOST"); // kept
	CCINIClass ini;
	ini.WriteString("D6XGHOST", "AutoDeath.Behavior", "kill");
	ini.WriteString("D6XGHOST", "AutoDeath.OnOwnerChange", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
		Read(ini, {&ghost});
	};
	Defector & man = *new Defector; // kept
	man.Type = &ghost;
	man.Owner = &house;
	Place(man, 12, 10);
	auto due = [&](Library::Id id, bool inLimbo) {
		read(id);
		man.Owner = &house;
		man.SetOwningHouse(&enemy, false);
		man.InLimbo = inLimbo;
		bool const answer = Library::Delta3::Death_Due(&man);
		man.InLimbo = false;
		Library::Delta3::Forget_Transport(&man);
		return answer;
	};
	Check("delta6 not given, in limbo: due (yes)", due(Library::Id::Delta6, true));
	ini.WriteString("CombatDamage", "AutoDeath.AllowLimboed", "no");
	Check("delta6 [CombatDamage] =no, in limbo: held", !due(Library::Id::Delta6, true));
	Check("delta6 [CombatDamage] =no, on the map: due", due(Library::Id::Delta6, false));
	ini.WriteString("D6XGHOST", "AutoDeath.AllowLimboed", "yes");
	Check("delta6 the type's =yes over it, in limbo: due", due(Library::Id::Delta6, true));
	ini.WriteString("D6XGHOST", "AutoDeath.AllowLimboed", "no");
	ini.WriteString("CombatDamage", "AutoDeath.AllowLimboed", "yes");
	Check("delta6 the type's =no, in limbo: held", !due(Library::Id::Delta6, true));
	// The mark stays: out of limbo it dies.
	read(Library::Id::Delta6);
	man.Owner = &house;
	man.SetOwningHouse(&enemy, false);
	man.InLimbo = true;
	Check("delta6 held while in limbo", !Library::Delta3::Death_Due(&man));
	man.InLimbo = false;
	Check("delta6 out of limbo: due", Library::Delta3::Death_Due(&man));
	Library::Clear();
}

void TestOpenTopped6()
{
	UnitTypeClass & open = *new UnitTypeClass("D6XOPEN");   // kept
	UnitTypeClass & roof = *new UnitTypeClass("D6XROOF");   // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D6XOTMAN"); // kept
	InfantryTypeClass & gi = *new InfantryTypeClass("D6XOTGI");   // kept
	open.OpenTopped = true;
	roof.OpenTopped = true;
	CCINIClass ini;
	ini.WriteString("D6XOPEN", "OpenTopped.AllowFiringIfAttackedByLocomotor", "no");
	ini.WriteString("D6XOTMAN", "OpenTransport.RangeBonus", "2");
	ini.WriteString("D6XOTMAN", "OpenTransport.DamageMultiplier", "1.5");
	ini.WriteString("CombatDamage", "OpenTransport.RangeBonus", "1");
	ini.WriteString("CombatDamage", "OpenTransport.DamageMultiplier", "2");
	auto read = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
		Read(ini, {&open, &roof, &man, &gi});
	};
	RulesClass const & rules = *RulesClass::Instance;
	FakeUnit & transport = *new FakeUnit; // kept
	FakeUnit & other = *new FakeUnit;     // kept
	FakeInfantry & rider = *new FakeInfantry; // kept
	FakeInfantry & plain = *new FakeInfantry; // kept
	transport.Type = &open;
	other.Type = &roof;
	rider.Type = &man;
	plain.Type = &gi;
	for (FakeInfantry * aboard : {&rider, &plain}) {
		aboard->InOpenToppedTransport = true;
		aboard->Transporter = &transport;
	}
	transport.IsAttackedByLocomotor = true;
	other.IsAttackedByLocomotor = true;
	using namespace Library::Delta3;
	using Library::Delta6::Locomotor_Holds_Fire;
	double const base = static_cast<double>(rules.OpenToppedDamageMultiplier);

	read(Library::Id::Delta5);
	Check("delta5: held by a locomotor, firing", !Locomotor_Holds_Fire(&rider));
	Check("delta5: the rules' bonus and multiplier", Open_Range_Bonus(&rider) == rules.OpenToppedRangeBonus
		&& Open_Damage_Multiplier(&rider) == base);
	read(Library::Id::Delta6);
	Check("delta6 the transport's no: held", Locomotor_Holds_Fire(&rider) && Locomotor_Holds_Fire(&plain));
	transport.IsAttackedByLocomotor = false;
	Check("delta6: not held by one, firing", !Locomotor_Holds_Fire(&rider));
	rider.Transporter = &other;
	Check("delta6 [General]'s yes: firing", !Locomotor_Holds_Fire(&rider));
	CheckIs("delta6 the passenger's OpenTransport.RangeBonus=2", Open_Range_Bonus(&rider), rules.OpenToppedRangeBonus + 2);
	CheckIs("delta6 [CombatDamage]'s 1", Open_Range_Bonus(&plain), rules.OpenToppedRangeBonus + 1);
	Check("delta6 the passenger's multiplier with the transport's", Open_Damage_Multiplier(&rider) == base * 1.5);
	Check("delta6 [CombatDamage]'s 2", Open_Damage_Multiplier(&plain) == base * 2.0);
	ini.WriteString("General", "OpenTopped.AllowFiringIfAttackedByLocomotor", "no");
	read(Library::Id::Delta6);
	Check("delta6 [General] no: held in the other too", Locomotor_Holds_Fire(&rider));
	rider.InOpenToppedTransport = false;
	Check("delta6: not open-topped, firing", !Locomotor_Holds_Fire(&rider));
	Library::Clear();
	for (FakeInfantry * aboard : {&rider, &plain}) {
		aboard->InOpenToppedTransport = false;
		aboard->Transporter = nullptr;
	}
}

void TestOpenTopped()
{
	UnitTypeClass & open = *new UnitTypeClass("D3XOPEN");   // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3XROOF");  // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D3XOTMAN"); // kept
	open.OpenTopped = true;
	plain.OpenTopped = true;
	open.Explodes = true;
	CCINIClass ini;
	ini.WriteString("D3XOPEN", "OpenTopped.RangeBonus", "5");
	ini.WriteString("D3XOPEN", "OpenTopped.DamageMultiplier", "0.5");
	ini.WriteString("D3XOPEN", "OpenTopped.WarpDistance", "9");
	ini.WriteString("D3XOPEN", "OpenTopped.IgnoreRangefinding", "yes");
	ini.WriteString("D3XOPEN", "OpenTopped.AllowFiringIfDeactivated", "no");
	ini.WriteString("D3XOPEN", "Explodes.KillPassengers", "no");
	Series(Library::Id::Delta3);
	Read(ini, {&open, &plain, &man});
	RulesClass const & rules = *RulesClass::Instance;

	FakeUnit & transport = *new FakeUnit; // kept
	FakeUnit & roof = *new FakeUnit;      // kept
	FakeInfantry & rider = *new FakeInfantry; // kept
	transport.Type = &open;
	roof.Type = &plain;
	rider.Type = &man;
	rider.InOpenToppedTransport = true;
	rider.Transporter = &transport;
	using namespace Library::Delta3;
	CheckIs("delta3: OpenTopped.RangeBonus", Open_Range_Bonus(&rider), 5);
	Check("delta3: OpenTopped.DamageMultiplier", Open_Damage_Multiplier(&rider) == 0.5);
	CheckIs("delta3: OpenTopped.WarpDistance", Open_Warp_Distance(&rider), 9);
	Check("delta3: OpenTopped.IgnoreRangefinding", Ignore_Rangefinding(&transport) && !Ignore_Rangefinding(&roof));
	Check("delta3: firing while the transport is active", !Transport_Holds_Fire(&rider));
	transport.Deactivated = true;
	Check("delta3: AllowFiringIfDeactivated=no, held", Transport_Holds_Fire(&rider));
	Check("delta3: Explodes.KillPassengers=no", Spare_Passengers(&transport) && !Spare_Passengers(&roof));
	rider.Transporter = &roof;
	Check("delta3: no keys, the rules'", Open_Range_Bonus(&rider) == rules.OpenToppedRangeBonus
		&& Open_Damage_Multiplier(&rider) == static_cast<double>(rules.OpenToppedDamageMultiplier)
		&& Open_Warp_Distance(&rider) == rules.OpenToppedWarpDistance);
	roof.Deactivated = true;
	Check("delta3: no key, firing as gamemd", !Transport_Holds_Fire(&rider));

	// Through GetWeaponRange: the passengers' shorter range, or not.
	WeaponTypeClass & cannon = *new WeaponTypeClass("D3XCANNON"); // kept
	WeaponTypeClass & rifle = *new WeaponTypeClass("D3XRIFLE");   // kept
	cannon.Range = 1024;
	rifle.Range = 512;
	open.Weapon[0].WeaponType = &cannon;
	plain.Weapon[0].WeaponType = &cannon;
	man.Weapon[0].WeaponType = &rifle;
	rider.Transporter = nullptr;
	FakeInfantry & inside = *new FakeInfantry; // kept
	FakeInfantry & under = *new FakeInfantry;  // kept
	inside.Type = &man;
	under.Type = &man;
	transport.Passengers.AddPassenger(&inside);
	roof.Passengers.AddPassenger(&under);
	CheckIs("delta3: IgnoreRangefinding, the transport's own range", transport.TechnoClass::GetWeaponRange(0), 1024);
	CheckIs("delta3: else the passengers' shorter", roof.TechnoClass::GetWeaponRange(0), 512);
	Series(Library::Id::Delta2);
	CheckIs("delta2: the passengers' shorter", transport.TechnoClass::GetWeaponRange(0), 512);
	rider.Transporter = &transport;
	CheckIs("delta2: the rules' bonus", Open_Range_Bonus(&rider), rules.OpenToppedRangeBonus);
	Check("delta2: firing as gamemd, passengers die as gamemd", !Transport_Holds_Fire(&rider) && !Spare_Passengers(&transport));

	// Delta 4 (Phobos 0.4) OpenTopped.ShareTransportTarget=no: the
	// transport's target is not handed on (SetTargetForPassengers); a
	// clearing still is.
	ini.WriteString("D3XOPEN", "OpenTopped.ShareTransportTarget", "no");
	// (Recording passengers: SetTarget's answer is what is asked.)
	FakeUnit & foe = *new FakeUnit; // kept
	foe.Type = &plain;
	static FakeFoot seated;
	static FakeFoot below;
	FootClass * const savedInside = transport.Passengers.FirstPassenger;
	FootClass * const savedUnder = roof.Passengers.FirstPassenger;
	transport.Passengers.FirstPassenger = &seated;
	roof.Passengers.FirstPassenger = &below;
	auto share = [&](FakeUnit & carrier, FakeFoot & passenger, AbstractClass * target) {
		passenger.TargetsSet = 0;
		passenger.LastTargetSet = nullptr;
		carrier.SetTargetForPassengers(target);
		return passenger.TargetsSet == 1 && passenger.LastTargetSet == target;
	};
	Series(Library::Id::Delta3);
	Read(ini, {&open, &plain, &man});
	Check("delta3: ShareTransportTarget= not read, shared", share(transport, seated, &foe));
	Series(Library::Id::Delta4);
	Read(ini, {&open, &plain, &man});
	Check("delta4 ShareTransportTarget=no: not shared", !share(transport, seated, &foe) && seated.TargetsSet == 0);
	Check("delta4 no key: shared as gamemd", share(roof, below, &foe));
	Check("delta4 ShareTransportTarget=no: a clearing still reaches them", share(transport, seated, nullptr));
	transport.Passengers.FirstPassenger = savedInside;
	roof.Passengers.FirstPassenger = savedUnder;
	Series(Library::Id::Delta2);
}

} // namespace

int main()
{
	World world;
	HouseClass & house = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass; // kept
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	TestDeletion(house);
	TestDeletion4();
	TestSync(house, enemy);
	TestAutoFire(house);
	TestAutoDeath(house);
	TestOwnerDeath(house, enemy);
	TestLimboDeath(house, enemy);
	TestOpenTopped();
	TestOpenTopped6();
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
