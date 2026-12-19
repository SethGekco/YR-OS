// Library Delta 3 (Phobos 0.3), batch d-6a: the animations' keys
// (delta3anims.cpp). Damage.Delay=, Damage.ApplyOncePerLoop= and
// Damage.DealtByInvoker= deal through MapClass::DamageArea on the test
// map; Layer.UseObjectLayer= through AnimClass::InWhichLayer and the
// display; CreateUnit= with a vehicle type that makes recorders (a
// defeated house's going to the civilians from Delta 4);
// DestroyAnim.Random= and the DestroyAnim's owner, killer and facings.
// The weapon's detonation (a projectile made through COM), the remapped
// drawing and the hooks in AnimClass::Update, SetOwnerObject and Draw and
// UnitClass::Explode are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

struct Blow
{
	int Damage;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	HouseClass * House;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass * attacker, bool, bool,
		HouseClass * house) override
	{
		blows.push_back(Blow{*damage, warhead, attacker, house});
		return DamageState::Unaffected;
	}
};

struct Flier : FakeUnit
{
	Layer InWhichLayer() const override { return Layer::Top; }
};

std::vector<FakeUnit *> made;

class Maker : public UnitTypeClass
{
public:
	using UnitTypeClass::UnitTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeUnit * const unit = new FakeUnit; // kept
		unit->Type = this;
		unit->Owner = owner;
		unit->UnlimboResult = true;
		made.push_back(unit);
		return unit;
	}
};

AnimTypeClass & Anim_Type(char const * id, double damage)
{
	AnimTypeClass & type = *new AnimTypeClass; // kept
	std::strcpy(type.ID, id);
	type.Damage = damage;
	return type;
}

void Read(std::initializer_list<Library::Id> ids, CCINIClass & ini, std::initializer_list<AnimTypeClass *> types)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	for (AnimTypeClass * type : types) {
		Library::Read_Anim_Type(type, &ini);
	}
}

void TestDamage()
{
	RulesClass & rules = *RulesClass::Instance;
	WarheadTypeClass * const flame = rules.FlameDamage2;
	WarheadTypeClass & fire = *new WarheadTypeClass("D3AFIRE"); // kept
	rules.FlameDamage2 = &fire;
	AnimTypeClass & slow = Anim_Type("D3ASLOW", 10.0);
	AnimTypeClass & once = Anim_Type("D3AONCE", 10.0);
	AnimTypeClass & invoked = Anim_Type("D3AINVOKED", 10.0);
	AnimTypeClass & plain = Anim_Type("D3APLAIN", 10.0);
	AnimTypeClass & armed = Anim_Type("D3AARMED", 10.0);
	WeaponTypeClass & bare = *new WeaponTypeClass("D3ABARE"); // kept: no Projectile=
	(void)bare;
	CCINIClass ini;
	ini.WriteString("D3ASLOW", "Damage.Delay", "3");
	ini.WriteString("D3AONCE", "Damage.ApplyOncePerLoop", "yes");
	ini.WriteString("D3AONCE", "Damage.Delay", "2");
	ini.WriteString("D3AINVOKED", "Damage.DealtByInvoker", "yes");
	ini.WriteString("D3AARMED", "Weapon", "D3ABARE");
	auto const types = {&slow, &once, &invoked, &plain, &armed};

	Struck victim;
	Place(victim, Centre(5, 5));
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	ObjectClass * const first = cell->FirstObject;
	victim.NextObject = nullptr;
	cell->FirstObject = &victim;
	auto anim = [](AnimTypeClass & type) {
		AnimClass * const made = new AnimClass(&type, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
		made->Location = Centre(5, 5);
		return made;
	};
	AnimClass * const delayed = anim(slow);
	AnimClass * const looped = anim(once);
	AnimClass * const owned = anim(invoked);
	AnimClass * const bland = anim(plain);
	AnimClass * const shooter = anim(armed);

	Read({Library::Id::Delta2}, ini, types);
	Check("Delta2: gamemd's", !Library::Delta3::Delayed_Damage(delayed) && blows.empty());

	Read({Library::Id::Gamma11, Library::Id::Delta3}, ini, types);
	Check("no delay: gamemd's", !Library::Delta3::Delayed_Damage(bland) && blows.empty());
	int dealt = 0;
	for (int frame = 0; frame < 7; ++frame) {
		Check("Damage.Delay=3: taken over (before Ares's)", Library::Delta3::Delayed_Damage(delayed));
		dealt = static_cast<int>(blows.size());
		if (frame == 0) {
			Check("the first frame deals at once", dealt == 1 && blows[0].Damage == 10 && blows[0].Warhead == &fire
				&& blows[0].Attacker == nullptr);
		}
	}
	CheckIs("frames 0, 3 and 6", dealt, 3);
	blows.clear();
	slow.Damage = 0.5;
	Check("Damage below 1: gamemd's", !Library::Delta3::Delayed_Damage(delayed) && blows.empty());
	slow.Damage = 10.0;

	// Once a loop, after the second frame of each.
	for (int frame = 0; frame < 5; ++frame) {
		Check("once a loop: taken over", Library::Delta3::Delayed_Damage(looped));
		if (frame == 0) {
			Check("not after the first frame", blows.empty());
		}
	}
	CheckIs("once in the first loop", static_cast<int>(blows.size()), 1);
	Library::Delta3::Anim_Loop_Over(looped);
	Library::Delta3::Delayed_Damage(looped);
	Library::Delta3::Delayed_Damage(looped);
	CheckIs("again after the next loop's second frame", static_cast<int>(blows.size()), 2);
	blows.clear();

	// Dealt by the invoker: a warhead animation's firer.
	HouseClass & ours = *new HouseClass; // kept
	HouseClass & theirs = *new HouseClass; // kept
	FakeUnit & gun = *new FakeUnit; // kept
	gun.Owner = &ours;
	owned->Owner = &theirs;
	Check("no invoker: the warhead's way, no source", Library::Delta3::Anim_Hit(owned, 7, Centre(5, 5), &fire)
		&& blows.size() == 1 && blows[0].Attacker == nullptr && blows[0].House == &theirs);
	blows.clear();
	Library::Delta3::Anim_Invoker(owned, &gun, &ours);
	Check("the firer deals it", Library::Delta3::Anim_Hit(owned, 7, Centre(5, 5), &fire) && blows.size() == 1
		&& blows[0].Damage == 7 && blows[0].Attacker == &gun && blows[0].House == &ours);
	blows.clear();
	Library::Delta3::Forget_Invoker(&gun);
	Check("0.3.0.1: a dead firer's house still deals it", Library::Delta3::Anim_Hit(owned, 7, Centre(5, 5), &fire)
		&& blows.size() == 1 && blows[0].Attacker == nullptr && blows[0].House == &ours);
	blows.clear();
	// Attached with no invoker noted: the techno it follows.
	AnimClass * const riding = anim(invoked);
	riding->OwnerObject = &gun;
	Check("attached: the object it follows", Library::Delta3::Anim_Hit(riding, 3, Centre(5, 5), &fire)
		&& blows.size() == 1 && blows[0].Attacker == &gun && blows[0].House == &ours);
	// The Weapon= projectile's target: the cell; from Delta 5 (Phobos
	// 0.4.0.2) the object it is attached to, at its centre.
	gun.Location = Centre(6, 6);
	CoordStruct at = Centre(5, 5);
	Check("attached: the weapon at the cell", Library::Delta3::Weapon_Target(riding, at)
		== MapClass::Instance.GetCellAt(CellStruct{5, 5}) && at.X == Centre(5, 5).X);
	Read({Library::Id::Delta5}, ini, types);
	at = Centre(5, 5);
	AbstractClass * const snapped = Library::Delta3::Weapon_Target(riding, at);
	CoordStruct gunAt;
	gun.GetCoords(&gunAt);
	Check("Delta5: attached: the weapon on the object", snapped == &gun && at.X == gunAt.X && at.Y == gunAt.Y);
	at = Centre(5, 5);
	Check("Delta5: not attached: the cell", Library::Delta3::Weapon_Target(owned, at)
		== MapClass::Instance.GetCellAt(CellStruct{5, 5}));
	Read({Library::Id::Gamma11, Library::Id::Delta3}, ini, types);
	riding->OwnerObject = nullptr;
	blows.clear();
	Check("no keys: Ares's or gamemd's way", !Library::Delta3::Anim_Hit(bland, 7, Centre(5, 5), &fire) && blows.empty());
	Check("a weapon without Projectile=: gamemd's way", !Library::Delta3::Anim_Hit(shooter, 7, Centre(5, 5), &fire));

	Library::Clear();
	Library::Delta3::Forget_Anim(owned);
	Library::Delta3::Forget_Anim(delayed);
	Library::Delta3::Forget_Anim(looped);
	cell->FirstObject = first;
	rules.FlameDamage2 = flame;
	blows.clear();
}

void TestPlacement()
{
	AnimTypeClass & follows = Anim_Type("D3AFOLLOWS", 0.0);
	AnimTypeClass & own = Anim_Type("D3AOWN", 0.0);
	AnimTypeClass & bare = Anim_Type("D3ABAREL", 0.0);
	own.Layer = Layer::Air;
	CCINIClass ini;
	ini.WriteString("D3AFOLLOWS", "Layer.UseObjectLayer", "yes");
	ini.WriteString("D3AFOLLOWS", "UseCenterCoordsIfAttached", "yes");
	ini.WriteString("D3AFOLLOWS", "HideIfNoOre.Threshold", "5");
	ini.WriteString("D3AOWN", "Layer.UseObjectLayer", "no");
	auto const types = {&follows, &own, &bare};
	Flier flier;
	AnimClass follower;
	AnimClass owner;
	AnimClass plain;
	follower.Type = &follows;
	owner.Type = &own;
	plain.Type = &bare;
	for (AnimClass * anim : {&follower, &owner, &plain}) {
		anim->OwnerObject = &flier;
	}

	Read({Library::Id::Delta2}, ini, types);
	Check("Delta2: attached on the ground", follower.InWhichLayer() == Layer::Ground);
	Check("Delta2: not centred", !Library::Delta3::Center_Attached(&follows));

	Read({Library::Id::Delta3}, ini, types);
	Check("Layer.UseObjectLayer=yes: the object's", follower.InWhichLayer() == Layer::Top);
	Check("Layer.UseObjectLayer=no: its own", owner.InWhichLayer() == Layer::Air);
	Check("not given: the ground", plain.InWhichLayer() == Layer::Ground);
	follower.OwnerObject = nullptr;
	Check("not attached: its own layer", follower.InWhichLayer() == follows.Layer);
	follower.OwnerObject = &flier;
	Check("UseCenterCoordsIfAttached=yes", Library::Delta3::Center_Attached(&follows)
		&& !Library::Delta3::Center_Attached(&bare));

	// Phobos 0.5 (Delta 6) replaced it: AttachedAnimPosition=, default,
	// center or ground (the centre at the ground's height).
	{
		CCINIClass at;
		at.WriteString("D3AFOLLOWS", "UseCenterCoordsIfAttached", "yes");
		at.WriteString("D3AOWN", "AttachedAnimPosition", "ground");
		at.WriteString("D3ABAREL", "AttachedAnimPosition", "center");
		auto const centred = [&] {
			return std::vector<bool>{Library::Delta3::Center_Attached(&follows), Library::Delta3::Center_Attached(&own),
				Library::Delta3::Center_Attached(&bare), Library::Delta3::Ground_Attached(&own)};
		};
		Read({Library::Id::Delta5}, at, types);
		Check("Delta5: UseCenterCoordsIfAttached= only", centred() == std::vector<bool>{true, false, false, false});
		Read({Library::Id::Delta6}, at, types);
		Check("Delta6: AttachedAnimPosition= only", centred() == std::vector<bool>{false, true, true, true});
		flier.Location = CoordStruct{1000, 1200, 900};
		owner.Location = CoordStruct{0, 0, 0};
		CoordStruct where;
		owner.GetCoords(&where);
		Check("Delta6: ground: the ground's height", where.X == 1000 && where.Y == 1200
			&& where.Z == MapClass::Instance.GetZPos(where) && where.Z != 900);
		Read({Library::Id::Delta5}, at, types);
		owner.GetCoords(&where);
		Check("Delta5: the object's height", where.Z == 900);
		Read({Library::Id::Delta3}, ini, types);
	}

	// It moves with its object into the new layer.
	follower.LastLayer = Layer::Ground;
	Library::Delta3::Anim_Update(&follower);
	Check("moved to its object's layer", follower.LastLayer == Layer::Top);
	DisplayClass::Instance.Remove(&follower);
	plain.LastLayer = Layer::Ground;
	Library::Delta3::Anim_Update(&plain);
	Check("not given: left where it is", plain.LastLayer == Layer::Ground);
	plain.LastLayer = Layer::None;

	CellClass & cell = *MapClass::Instance.GetCellAt(CellStruct{7, 7});
	unsigned char const stage = cell.OverlayData;
	cell.OverlayData = 3;
	Check("ore below the threshold: hidden", Library::Delta3::Below_Ore_Threshold(&follows, &cell));
	cell.OverlayData = 5;
	Check("ore at the threshold: shown", !Library::Delta3::Below_Ore_Threshold(&follows, &cell));
	cell.OverlayData = 0;
	Check("no threshold: gamemd's", !Library::Delta3::Below_Ore_Threshold(&bare, &cell));
	cell.OverlayData = stage;
	Check("no RemapAnim: gamemd's palette", Library::Delta3::Remap_Convert(&follower) == nullptr);

	for (AnimClass * anim : {&follower, &owner, &plain}) {
		anim->OwnerObject = nullptr;
		anim->Type = nullptr;
	}
	Library::Clear();
}

void TestCreateUnit()
{
	Maker & wreck = *new Maker("D3AMADE"); // kept
	wreck.Turret = true;
	UnitTypeClass & tank = *new UnitTypeClass("D3ATANK"); // kept
	tank.Turret = true;
	AnimTypeClass & burning = Anim_Type("D3AWRECK", 0.0);
	AnimTypeClass & fixed = Anim_Type("D3AFIXED", 0.0);
	AnimTypeClass & nothing = Anim_Type("D3ANOTHING", 0.0);
	for (int i = 0; i < 8; ++i) {
		tank.DestroyAnim.AddItem(&burning);
	}
	CCINIClass ini;
	ini.WriteString("D3ATANK", "DestroyAnim.Random", "no");
	ini.WriteString("D3AWRECK", "CreateUnit", "D3AMADE");
	ini.WriteString("D3AWRECK", "CreateUnit.Owner", "Killer");
	ini.WriteString("D3AWRECK", "CreateUnit.InheritFacings", "yes");
	ini.WriteString("D3AWRECK", "CreateUnit.InheritTurretFacings", "yes");
	ini.WriteString("D3AWRECK", "CreateUnit.Mission", "Area_Guard");
	ini.WriteString("D3AFIXED", "CreateUnit", "D3AMADE");
	ini.WriteString("D3AFIXED", "CreateUnit.Owner", "invoker");
	ini.WriteString("D3AFIXED", "CreateUnit.RandomFacing", "no");
	ini.WriteString("D3AFIXED", "CreateUnit.Facing", "96");
	ini.WriteString("D3AFIXED", "CreateUnit.Mission", "Hunt");
	ini.WriteString("D3ANOTHING", "CreateUnit", "D3ANOWHERE");
	auto const types = {&burning, &fixed, &nothing};
	auto read = [&](std::initializer_list<Library::Id> ids) {
		Read(ids, ini, types);
		Library::Read_Techno_Type(&tank, &ini);
	};

	HouseClass & victims = *new HouseClass; // kept
	HouseClass & killers = *new HouseClass; // kept
	FakeUnit & killer = *new FakeUnit; // kept
	killer.Owner = &killers;
	FakeUnit & dead = *new FakeUnit; // kept
	dead.Type = &tank;
	dead.Owner = &victims;
	dead.PrimaryFacing.SetCurrent(Dir(0x4000));
	dead.SecondaryFacing.SetCurrent(Dir(0x8000));

	read({Library::Id::Delta2});
	Check("Delta2: DestroyAnim picked at random", Library::Delta3::Destroy_Anim_Pick(&dead, 5) == 5);
	AnimClass * const old = new AnimClass(&burning, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Library::Delta3::Anim_Ended(old);
	Check("Delta2: no vehicle", made.empty());

	read({Library::Id::Delta3});
	Check("DestroyAnim.Random=no: east is the third", Library::Delta3::Destroy_Anim_Pick(&dead, 5) == 2);
	dead.PrimaryFacing.SetCurrent(Dir(0xF000));
	Check("just west of north: the first", Library::Delta3::Destroy_Anim_Pick(&dead, 5) == 0);
	dead.PrimaryFacing.SetCurrent(Dir(0x4000));

	// The vehicle dies to `killer`; its DestroyAnim makes a vehicle for the
	// killer's house, facing as it did, to guard the area.
	Library::Delta3::Note_Killer(&dead, &killer, nullptr);
	AnimClass * const wreckage = new AnimClass(&burning, Centre(6, 6), 0, 1, 0x600u, 0, false); // kept
	wreckage->Location = Centre(6, 6);
	Library::Delta3::Destroy_Anim_Made(&dead, wreckage);
	Check("the DestroyAnim is the vehicle's house's", wreckage->Owner == &victims);
	Library::Delta3::Forget_Invoker(&dead);
	Library::Delta3::Anim_Ended(wreckage);
	Check("a vehicle made", made.size() == 1);
	if (made.size() == 1) {
		FakeUnit const & unit = *made[0];
		Check("for the killer's house", unit.Owner == &killers);
		Check("where the animation was", unit.LastUnlimboCoords.X == Centre(6, 6).X
			&& unit.LastUnlimboCoords.Y == Centre(6, 6).Y);
		Check("facing as the dead one did", unit.LastUnlimboFacing == static_cast<DirType>(0x40)
			&& unit.PrimaryFacing.Current().Raw == 0x4000);
		Check("its turret as the dead one's", unit.SecondaryFacing.Current().Raw == 0x8000);
		Check("CreateUnit.Mission=Area_Guard", unit.QueuedMission == Mission::Area_Guard);
	}
	made.clear();

	// An invoker's house; a fixed facing.
	AnimClass * const placed = new AnimClass(&fixed, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Library::Delta3::Anim_Invoker(placed, nullptr, &killers);
	Library::Delta3::Anim_Ended(placed);
	Check("CreateUnit.Owner=Invoker", made.size() == 1 && made[0]->Owner == &killers);
	Check("CreateUnit.Facing=96", made.size() == 1 && made[0]->LastUnlimboFacing == static_cast<DirType>(96));
	Check("CreateUnit.Mission=Hunt", made.size() == 1 && made[0]->QueuedMission == Mission::Hunt);
	made.clear();
	AnimClass * const lost = new AnimClass(&nothing, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	lost->Owner = &victims;
	Library::Delta3::Anim_Ended(lost);
	Check("an unknown vehicle: none", made.empty());

	// A defeated house's vehicle: Delta 3 its own; Delta 4 the civilians'.
	killers.Defeated = true;
	AnimClass * const beaten = new AnimClass(&fixed, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Library::Delta3::Anim_Invoker(beaten, nullptr, &killers);
	Library::Delta3::Anim_Ended(beaten);
	Check("Delta3: a defeated invoker's own", made.size() == 1 && made[0]->Owner == &killers);
	made.clear();
	read({Library::Id::Delta4});
	AnimClass * const civil = new AnimClass(&fixed, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Library::Delta3::Anim_Invoker(civil, nullptr, &killers);
	Library::Delta3::Anim_Ended(civil);
	Check("Delta4: not the defeated invoker's", made.empty() || made[0]->Owner != &killers);
	made.clear();
	killers.Defeated = false;
	AnimClass * const alive = new AnimClass(&fixed, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Library::Delta3::Anim_Invoker(alive, nullptr, &killers);
	Library::Delta3::Anim_Ended(alive);
	Check("Delta4: a living invoker's own", made.size() == 1 && made[0]->Owner == &killers);
	made.clear();

	for (AnimClass * anim : {wreckage, placed, lost, old, beaten, civil, alive}) {
		Library::Delta3::Forget_Anim(anim);
	}
	Library::Clear();
}

// Delta 4 (Phobos 0.4): CreateUnit= of any vehicle, infantry or aircraft
// type, at the animation's height (falling, parachuted, flying, a jumpjet
// taking off), CreateUnit.AlwaysSpawnOnGround=, .SpawnHeight=,
// .SpawnParachutedInAir=, .AIMission=, .SpawnAnim=.
std::vector<TechnoClass *> made4;

template<class Fake>
struct Dropper : Fake
{
	bool SpawnParachuted(CoordStruct const & coords) override
	{
		++Drops;
		LastDrop = coords;
		this->IsFallingDown = true;
		return true;
	}
	int Drops = 0;
	CoordStruct LastDrop{};
};

template<class TypeBase, class Made>
class Maker4 : public TypeBase
{
public:
	using TypeBase::TypeBase;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Made * const made = new Made; // kept
		made->Type = this;
		made->Owner = owner;
		made->UnlimboResult = true;
		made->Locomotor = Locomotor;
		made4.push_back(made);
		return made;
	}
	ILocomotion * Locomotor = nullptr;
};

using Vehicle4 = Dropper<FakeUnit>;
using Trooper4 = Dropper<FakeInfantry>;
using Plane4 = Dropper<FakeAircraft>;

void TestCreateUnit4()
{
	auto & vehicle = *new Maker4<UnitTypeClass, Vehicle4>("D4AVEH");       // kept
	auto & jumper = *new Maker4<UnitTypeClass, Vehicle4>("D4AJUMP");       // kept
	auto & trooper = *new Maker4<InfantryTypeClass, Trooper4>("D4AINF");   // kept
	auto & plane = *new Maker4<AircraftTypeClass, Plane4>("D4APLANE");     // kept
	static FakeJumpjet jets;
	jumper.Locomotor = &jets;
	AnimTypeClass & spawn = *new AnimTypeClass("D4ASPAWN"); // kept
	struct Kind
	{
		char const * Id;
		char const * Unit;
	};
	CCINIClass ini;
	for (Kind const & kind : {Kind{"D4AVEHA", "D4AVEH"}, Kind{"D4AGROUND", "D4AVEH"}, Kind{"D4ACHUTE", "D4AVEH"},
			 Kind{"D4ARAISED", "D4AVEH"}, Kind{"D4AJJ", "D4AJUMP"}, Kind{"D4AJJDOWN", "D4AJUMP"}, Kind{"D4AINFA", "D4AINF"},
			 Kind{"D4APLANEA", "D4APLANE"}}) {
		ini.WriteString(kind.Id, "CreateUnit", kind.Unit);
		ini.WriteString(kind.Id, "CreateUnit.Owner", "Victim");
		ini.WriteString(kind.Id, "CreateUnit.RandomFacing", "no");
		ini.WriteString(kind.Id, "CreateUnit.Facing", "64");
	}
	ini.WriteString("D4AGROUND", "CreateUnit.AlwaysSpawnOnGround", "yes");
	ini.WriteString("D4ACHUTE", "CreateUnit.SpawnParachutedInAir", "yes");
	ini.WriteString("D4ARAISED", "CreateUnit.SpawnHeight", "300");
	ini.WriteString("D4AJJDOWN", "CreateUnit.AlwaysSpawnOnGround", "yes");
	ini.WriteString("D4AINFA", "CreateUnit.AIMission", "Hunt");
	ini.WriteString("D4AINFA", "CreateUnit.SpawnAnim", "D4ASPAWN");
	std::vector<AnimTypeClass *> kinds;
	for (char const * id : {"D4AVEHA", "D4AGROUND", "D4ACHUTE", "D4ARAISED", "D4AJJ", "D4AJJDOWN", "D4AINFA", "D4APLANEA"}) {
		kinds.push_back(&Anim_Type(id, 0.0));
	}
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (AnimTypeClass * type : kinds) {
			Library::Read_Anim_Type(type, &ini);
		}
	};
	HouseClass & owners = *new HouseClass; // kept
	HouseClass & invokers = *new HouseClass; // kept
	std::vector<AnimClass *> anims;
	auto end = [&](int kind, int height) {
		made4.clear();
		AnimClass * const anim = new AnimClass(kinds[kind], Centre(7, 7), 0, 1, 0x600u, 0, false); // kept
		anim->Location = CoordStruct{Centre(7, 7).X, Centre(7, 7).Y, height};
		anim->Owner = &owners;
		Library::Delta3::Anim_Invoker(anim, nullptr, &invokers);
		anims.push_back(anim);
		Library::Delta3::Anim_Ended(anim);
		return made4.size() == 1 ? made4[0] : nullptr;
	};
	auto unlimboed = [](TechnoClass * made, int z) {
		if (auto * const v = dynamic_cast<Vehicle4 *>(made)) {
			return v->Unlimbos == 1 && v->LastUnlimboCoords.Z == z && v->Drops == 0;
		}
		if (auto * const i = dynamic_cast<Trooper4 *>(made)) {
			return i->Unlimbos == 1 && i->LastUnlimboCoords.Z == z && i->Drops == 0;
		}
		if (auto * const a = dynamic_cast<Plane4 *>(made)) {
			return a->Unlimbos == 1 && a->LastUnlimboCoords.Z == z && a->Drops == 0;
		}
		return false;
	};
	int const air = Unsorted::LevelHeight * 2;

	// Delta 3: vehicles only, on the ground.
	read(Library::Id::Delta3);
	Check("delta3: no infantry", end(6, 0) == nullptr);
	TechnoClass * made = end(0, 600);
	Check("delta3: a vehicle from the air on the ground", made != nullptr && unlimboed(made, 0) && !made->IsFallingDown);

	read(Library::Id::Delta4);
	made = end(0, 600);
	Check("delta4: at the animation's height, falling", made != nullptr && unlimboed(made, 600) && made->IsFallingDown);
	made = end(0, air - 1);
	Check("delta4: below two levels, on the floor", made != nullptr && unlimboed(made, 0) && !made->IsFallingDown);
	made = end(1, 600);
	Check("delta4 AlwaysSpawnOnGround=yes: on the ground", made != nullptr && unlimboed(made, 0) && !made->IsFallingDown);
	made = end(2, 600);
	auto * const dropped = dynamic_cast<Vehicle4 *>(made);
	Check("delta4 SpawnParachutedInAir=yes: by parachute there", dropped != nullptr && dropped->Drops == 1
		&& dropped->Unlimbos == 0 && dropped->LastDrop.Z == 600 && dropped->PrimaryFacing.Current().Raw == 0x4000);
	made = end(2, 0);
	Check("delta4 SpawnParachutedInAir=yes on the ground: placed", made != nullptr && unlimboed(made, 0));
	made = end(3, 0);
	Check("delta4 SpawnHeight=300: 300 up, falling", made != nullptr && unlimboed(made, 300) && made->IsFallingDown);
	jets.Moves = 0;
	made = end(4, 0);
	Check("delta4: a jumpjet takes off", made != nullptr && unlimboed(made, 0) && jets.Moves == 1
		&& jets.MovedTo.X == Centre(7, 7).X && !made->IsFallingDown);
	made = end(4, 600);
	Check("delta4: a jumpjet in the air does not fall", made != nullptr && unlimboed(made, 600) && jets.Moves == 2
		&& !made->IsFallingDown);
	made = end(5, 600);
	Check("delta4 AlwaysSpawnOnGround=yes: a jumpjet stays down", made != nullptr && unlimboed(made, 0) && jets.Moves == 2);
	made = end(7, 600);
	Check("delta4: an aircraft flies", made != nullptr && unlimboed(made, 600) && !made->IsFallingDown);
	int const before = AnimClass::Array.Count;
	made = end(6, 0);
	Check("delta4: infantry", made != nullptr && unlimboed(made, 0) && made->Owner == &owners);
	Check("delta4 AIMission=Hunt for a computer's", made != nullptr
		&& static_cast<Trooper4 *>(made)->QueuedMission == Mission::Hunt);
	AnimClass * const shown = AnimClass::Array.Count == before + 2 ? AnimClass::Array.Items[before + 1] : nullptr;
	Check("delta4 SpawnAnim=: the animation's house and invoker", shown != nullptr && shown->Type == &spawn
		&& shown->Owner == &owners && Library::Delta3::Invoker_House(shown) == &invokers);
	owners.IsHumanPlayer = true;
	made = end(6, 0);
	Check("delta4: Mission= for a human's", made != nullptr
		&& static_cast<Trooper4 *>(made)->QueuedMission == Mission::Guard);
	owners.IsHumanPlayer = false;

	for (AnimClass * anim : anims) {
		Library::Delta3::Forget_Anim(anim);
	}
	if (shown != nullptr) {
		Library::Delta3::Forget_Anim(shown);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestDamage();
	TestPlacement();
	TestCreateUnit();
	TestCreateUnit4();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
