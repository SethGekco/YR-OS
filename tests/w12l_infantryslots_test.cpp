// VERIFIES 0x523300
// VERIFIES 0x51F2C0
// VERIFIES 0x521B60
// VERIFIES 0x523250
// VERIFIES 0x5227F0
// VERIFIES 0x522640
// VERIFIES 0x5226C0
// VERIFIES 0x5217C0
// VERIFIES 0x522600
// VERIFIES 0x5218E0
// VERIFIES 0x522BC0
// VERIFIES 0x522C00
// VERIFIES 0x5216D0
// VERIFIES 0x5228B0
// VERIFIES 0x5228C0
// VERIFIES 0x521DD0
// VERIFIES 0x521D80
// Expected values by hand from the disassembly: InfantryClass's small
// vtable slots, each called by its qualified name on a soldier of the wave
// 10a world (the soldier's own slots stay the fakes' recorders: PlayAnim,
// ReceiveDamage, SetTarget, SetDestination). The converted bodies they
// reach (TechnoClass's FLH, weapon choice and idle timer, FootClass's
// speed and slot 317, HouseClass::IsAlliedWith, CellClass's bits) are
// separately verified; where a case passes one through, the test compares
// with that body's own answer.
#include "library/library.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "text/stringtable.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * world = nullptr;

struct Legs : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return MovingNow; }
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		++ClassIdsAsked;
		return FakeLocomotion::GetClassID(id);
	}
	bool Moving = false;
	bool MovingNow = false;
	mutable int ClassIdsAsked = 0;
};

// A transport whose FLH records what it was asked.
struct Carrier : FakeUnit
{
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		LastIndex = weaponIndex;
		LastBase = base;
		*result = CoordStruct{11, 22, 33};
		return result;
	}
	mutable int LastIndex = 99;
	mutable CoordStruct LastBase{9, 9, 9};
};

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

struct Things
{
	HouseClass Mine;
	HouseClass Theirs;
	HouseClass Friend;
	InfantryTypeClass Type;
	InfantryTypeClass Other;
	WeaponTypeClass Gun;
	FakeInfantry Soldier;
};

void Arm(Things & t)
{
	static HouseTypeClass country;
	t.Mine.Type = &country;
	t.Theirs.Type = &country;
	t.Friend.Type = &country;
	t.Mine.ArrayIndex = 0;
	t.Theirs.ArrayIndex = 1;
	t.Friend.ArrayIndex = 2;
	t.Mine.Allies = 0;
	t.Theirs.Allies = 1u << 2; // allied with Friend
	t.Friend.Allies = 1u << 1;
	t.Type.Strength = 100;
	t.Type.Weapon[0].WeaponType = &t.Gun;
	t.Type.Weapon[1].WeaponType = nullptr;
	t.Soldier.Type = &t.Type;
	t.Soldier.Owner = &t.Mine;
	t.Soldier.Location = Centre(5, 5);
	t.Soldier.InLimbo = false;
	t.Soldier.AbstractFlags |= 0x1 | 0x2 | 0x4;
}

void TestIdentity(Things & t)
{
	ClassID id{};
	Check("class id", t.Soldier.InfantryClass::GetClassID(&id) == 0 && id.Data1 == 0x0E272DC4u && id.Data2 == 0x9C0F
		&& id.Data3 == 0x11D1 && id.Data4[0] == 0xB7 && id.Data4[7] == 0xD1);
	Check("class id: no buffer is E_POINTER", t.Soldier.InfantryClass::GetClassID(nullptr) == static_cast<long>(0x80004003u));

	// The UI name: a one-label string table for the technician.
	static WideChar const technician[] = u"Technician";
	static WideChar const typeName[] = u"Rifle";
	static WideChar const otherName[] = u"Spy";
	CSFLabel label{};
	std::strcpy(label.Name, "TXT_TECHNICIAN");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	WideChar * values[1] = {const_cast<WideChar *>(technician)};
	char * extras[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	t.Type.UIName = typeName;
	t.Other.UIName = otherName;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &t.Theirs;
	Check("name: the type's", t.Soldier.InfantryClass::GetUIName() == typeName);
	t.Soldier.Technician = true;
	Check("name: a technician's from the table", t.Soldier.InfantryClass::GetUIName() == technician);
	t.Soldier.Technician = false;
	t.Soldier.Disguised = true;
	t.Soldier.Disguise = &t.Other;
	Check("name: disguised before another house: the disguise's", t.Soldier.InfantryClass::GetUIName() == otherName);
	HouseClass::CurrentPlayer = &t.Mine;
	Check("name: disguised before its own house: the type's", t.Soldier.InfantryClass::GetUIName() == typeName);
	t.Soldier.Disguised = false;
	t.Soldier.Disguise = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	StringTable::Labels = nullptr;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
}

void TestReady(Things & t)
{
	Legs * const legs = new Legs;
	legs->AddRef();
	t.Soldier.Locomotor = legs;
	auto const ready = [&] { return t.Soldier.InfantryClass::ReadyToNextMission(); };
	t.Soldier.CurrentMission = Mission::Guard;
	t.Soldier.SequenceAnim = Sequence::Ready;
	Check("ready: standing, an interruptible sequence", ready());
	t.Soldier.SequenceAnim = Sequence::Down;
	Check("ready: not while going down (not interruptible)", !ready());
	t.Soldier.SequenceAnim = Sequence::Nothing;
	Check("ready: no sequence", ready());
	t.Soldier.SequenceAnim = Sequence::Ready;
	t.Soldier.CurrentMission = Mission::Sticky;
	Check("ready: not in Sticky", !ready());
	t.Soldier.CurrentMission = Mission::Rescue;
	Check("ready: not in Rescue", !ready());
	t.Soldier.CurrentMission = Mission::Guard;
	t.Soldier.IsFiring = true;
	Check("ready: not while firing", !ready());
	t.Soldier.IsFiring = false;
	t.Soldier.IsFallingDown = true;
	Check("ready: not while falling", !ready());
	t.Soldier.IsFallingDown = false;
	// Moving: Guard and Hunt pass, an Attack only without a target.
	legs->MovingNow = true;
	Check("ready: moving in Guard", ready());
	t.Soldier.CurrentMission = Mission::Hunt;
	Check("ready: moving in Hunt", ready());
	t.Soldier.CurrentMission = Mission::Move;
	Check("ready: not moving in Move", !ready());
	t.Soldier.CurrentMission = Mission::Attack;
	Check("ready: moving in an Attack without a target", ready());
	t.Soldier.Target = &world->At(6, 5);
	Check("ready: not moving in an Attack with a target", !ready());
	t.Soldier.Target = nullptr;
	legs->MovingNow = false;
	t.Soldier.CurrentMission = Mission::Move;
	Check("ready: standing in Move", ready());
	t.Soldier.CurrentMission = Mission::Guard;

	// Idle actions: the timer run out, the locomotor still, not crawling
	// or firing, in Guard, Ready or Tread.
	auto const idle = [&] { return t.Soldier.InfantryClass::IsItTimeForIdleActionYet(); };
	Check("idle: TechnoClass's timer is out", t.Soldier.TechnoClass::IsItTimeForIdleActionYet() && idle());
	t.Soldier.SequenceAnim = Sequence::Guard;
	Check("idle: in Guard", idle());
	t.Soldier.SequenceAnim = Sequence::Tread;
	Check("idle: in Tread", idle());
	t.Soldier.SequenceAnim = Sequence::Walk;
	Check("idle: not walking", !idle());
	t.Soldier.SequenceAnim = Sequence::Deployed;
	Check("idle: not deployed", !idle());
	t.Soldier.SequenceAnim = Sequence::Ready;
	legs->Moving = true;
	Check("idle: not while the locomotor moves", !idle());
	legs->Moving = false;
	t.Soldier.Crawling = true;
	Check("idle: not crawling", !idle());
	t.Soldier.Crawling = false;
	t.Soldier.IsFiring = true;
	Check("idle: not firing", !idle());
	t.Soldier.IsFiring = false;
	t.Soldier.IdleActionTimer.Start(50);
	Check("idle: not before the timer", !idle());
	t.Soldier.IdleActionTimer = CDTimerClass{};

	// Slot 317: FootClass's body (a hunter forgets target and
	// destination), then a jumpjet near its destination asks the
	// locomotor's class id.
	FakeTechno spot(AbstractType::Unit);
	spot.Location = Centre(6, 5);
	t.Soldier.Destination = &spot;
	t.Soldier.CurrentMission = Mission::Hunt;
	int const targets = t.Soldier.TargetsSet;
	int const destinations = t.Soldier.DestinationsSet;
	t.Soldier.InfantryClass::vt_entry_4F4();
	Check("slot 317: FootClass's body", t.Soldier.TargetsSet == targets + 1 && t.Soldier.DestinationsSet == destinations + 1);
	Check("slot 317: not a jumpjet: no class id", legs->ClassIdsAsked == 0);
	t.Soldier.CurrentMission = Mission::Guard;
	t.Soldier.Destination = &spot; // SetDestination (TechnoClass's body behind the recorder) cleared it
	t.Type.JumpJet = true;
	t.Soldier.InfantryClass::vt_entry_4F4();
	Check("slot 317: a jumpjet 256 leptons away: the class id asked", legs->ClassIdsAsked == 1 && legs->RefCount == 1);
	spot.Location = Centre(10, 5);
	t.Soldier.InfantryClass::vt_entry_4F4();
	Check("slot 317: 1024 leptons away: not asked", legs->ClassIdsAsked == 1);
	t.Type.JumpJet = false;
	t.Soldier.Destination = nullptr;

	t.Soldier.Locomotor = nullptr;
	legs->Release();
}

void TestFLH(Things & t)
{
	CoordStruct got{0, 0, 0};
	CoordStruct plain{0, 0, 0};
	CoordStruct based{0, 0, 0};
	t.Soldier.InfantryClass::GetFLH(&got, 0, CoordStruct{100, 0, 0});
	t.Soldier.TechnoClass::GetFLH(&plain, 0, CoordStruct{0, 0, 0});
	t.Soldier.TechnoClass::GetFLH(&based, 0, CoordStruct{100, 0, 0});
	Check("FLH: TechnoClass's over (0, 0, 0), not over the base", Same(got, plain) && !Same(got, based));

	Carrier carrier;
	FakeInfantry first;
	carrier.Passengers.FirstPassenger = &first;
	first.NextObject = &t.Soldier;
	t.Soldier.Transporter = &carrier;
	t.Soldier.InfantryClass::GetFLH(&got, 0, CoordStruct{100, 0, 0});
	Check("FLH: in a closed transport: TechnoClass's", Same(got, plain) && carrier.LastIndex == 99);
	t.Soldier.InOpenToppedTransport = true;
	t.Soldier.InfantryClass::GetFLH(&got, 0, CoordStruct{100, 0, 0});
	Check("FLH: second in an open-topped transport: its FLH -2 over (0, 0, 0)", Same(got, CoordStruct{11, 22, 33})
		&& carrier.LastIndex == -2 && Same(carrier.LastBase, CoordStruct{0, 0, 0}));
	carrier.Passengers.FirstPassenger = nullptr;
	carrier.LastIndex = 99;
	t.Soldier.InfantryClass::GetFLH(&got, 0, CoordStruct{100, 0, 0});
	Check("FLH: a transport that lists nobody: TechnoClass's", Same(got, plain) && carrier.LastIndex == 99);
	first.NextObject = nullptr;
	t.Soldier.Transporter = nullptr;
	t.Soldier.InOpenToppedTransport = false;
}

void TestDisguise(Things & t)
{
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	CellClass & cell = world->At(5, 5);
	auto const as = [&](HouseClass * house) { return t.Soldier.InfantryClass::IsDisguisedAs(house); };
	Check("disguised as: not disguised", !as(&t.Theirs));
	t.Soldier.Disguised = true;
	Check("disguised as: shown as nobody's: yes", as(&t.Theirs));
	Check("disguised as: not to its own house", !as(&t.Mine));
	t.Soldier.DisguisedAsHouse = &t.Theirs;
	Check("disguised as: shown as the viewer's own", as(&t.Theirs));
	t.Soldier.DisguisedAsHouse = &t.Friend;
	Check("disguised as: shown as the viewer's ally", as(&t.Theirs));
	t.Soldier.DisguisedAsHouse = &t.Mine;
	Check("disguised as: shown as a house the viewer is not allied with: no", !as(&t.Theirs));
	t.Soldier.DisguisedAsHouse = &t.Theirs;
	cell.DisguiseSensorsOfHouses[1] = 1;
	Check("disguised as: a disguise sensor of the viewer over the cell", !as(&t.Theirs));
	cell.DisguiseSensorsOfHouses[1] = 0;

	// What the player sees.
	t.Soldier.Disguise = &t.Other;
	HouseClass::CurrentPlayer = &t.Mine;
	Check("disguise: to its own player: its type and owner", t.Soldier.InfantryClass::GetDisguise(false) == &t.Type
		&& t.Soldier.InfantryClass::GetDisguiseHouse(false) == &t.Mine);
	Check("disguise: asked against allies: the disguise", t.Soldier.InfantryClass::GetDisguise(true) == &t.Other
		&& t.Soldier.InfantryClass::GetDisguiseHouse(true) == &t.Theirs);
	HouseClass::CurrentPlayer = &t.Theirs;
	Check("disguise: to another player: the disguise", t.Soldier.InfantryClass::GetDisguise(false) == &t.Other
		&& t.Soldier.InfantryClass::GetDisguiseHouse(false) == &t.Theirs);
	// Library Delta 4 (Phobos 0.4): the observer sees the soldier as it is
	// (the disguise still when asked against allies), and it is not
	// disguised to the observer's house; Delta 3 as before.
	{
		HouseClass * const savedObserver = HouseClass::Observer;
		HouseClass::Observer = &t.Theirs;
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		Check("delta3 disguise: the observer sees the disguise", t.Soldier.InfantryClass::GetDisguise(false) == &t.Other
			&& as(&t.Theirs));
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 disguise: the observer sees its type and owner", t.Soldier.InfantryClass::GetDisguise(false) == &t.Type
			&& t.Soldier.InfantryClass::GetDisguiseHouse(false) == &t.Mine);
		Check("delta4 disguise: asked against allies, the disguise", t.Soldier.InfantryClass::GetDisguise(true) == &t.Other);
		Check("delta4 disguise: not disguised as to the observer", !as(&t.Theirs));
		Library::Clear();
		HouseClass::Observer = savedObserver;
	}
	// Without a disguise: the rules' disguise of the player's side, and
	// the player.
	static InfantryTypeClass allied;
	static InfantryTypeClass soviet;
	static InfantryTypeClass third;
	RulesClass & rules = *RulesClass::Instance;
	InfantryTypeClass * const saved[3] = {rules.AlliedDisguise, rules.SovietDisguise, rules.ThirdDisguise};
	rules.AlliedDisguise = &allied;
	rules.SovietDisguise = &soviet;
	rules.ThirdDisguise = &third;
	t.Soldier.Disguise = nullptr;
	t.Soldier.DisguisedAsHouse = nullptr;
	t.Theirs.SideIndex = 0;
	Check("disguise: an Allied player: AlliedDisguise", t.Soldier.InfantryClass::GetDisguise(false) == &allied
		&& t.Soldier.InfantryClass::GetDisguiseHouse(false) == &t.Theirs);
	t.Theirs.SideIndex = 1;
	Check("disguise: a Soviet player: SovietDisguise", t.Soldier.InfantryClass::GetDisguise(false) == &soviet);
	t.Theirs.SideIndex = 2;
	Check("disguise: a third side: ThirdDisguise", t.Soldier.InfantryClass::GetDisguise(false) == &third);
	HouseClass::CurrentPlayer = nullptr;
	Check("disguise: no player: ThirdDisguise, no house", t.Soldier.InfantryClass::GetDisguise(false) == &third
		&& t.Soldier.InfantryClass::GetDisguiseHouse(false) == nullptr);
	rules.AlliedDisguise = saved[0];
	rules.SovietDisguise = saved[1];
	rules.ThirdDisguise = saved[2];
	t.Soldier.Disguised = false;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestMark(Things & t)
{
	int const savedBridge = Unsorted::BridgeHeight;
	Unsorted::BridgeHeight = 416;
	CellClass & cell = world->At(3, 2);
	cell.OccupationFlags = 0x100;
	cell.AltOccupationFlags = 0;
	cell.InfantryOwnerIndex = -1;
	cell.AltInfantryOwnerIndex = -1;
	t.Mine.ArrayIndex = 0;
	// Centre: bit 0; the south-east corner: bit 4.
	t.Soldier.InfantryClass::MarkAllOccupationBits(CoordStruct{3 * 256 + 128, 2 * 256 + 128, 0});
	Check("mark: the centre's bit 0, the owner's index", cell.OccupationFlags == 0x101 && cell.InfantryOwnerIndex == 0
		&& cell.AltOccupationFlags == 0 && cell.AltInfantryOwnerIndex == -1);
	t.Soldier.InfantryClass::MarkAllOccupationBits(CoordStruct{3 * 256 + 250, 2 * 256 + 250, 416});
	Check("mark: high up but no bridge head: the ground's bit 4", cell.OccupationFlags == 0x111 && cell.AltOccupationFlags == 0);
	cell.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	t.Soldier.InfantryClass::MarkAllOccupationBits(CoordStruct{3 * 256 + 250, 2 * 256 + 10, 416});
	Check("mark: on the bridge: the bridge's bit 2 and owner", cell.AltOccupationFlags == 0x04 && cell.AltInfantryOwnerIndex == 0
		&& cell.OccupationFlags == 0x111);
	t.Soldier.InfantryClass::MarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 250, 415});
	Check("mark: just below the bridge: the ground's bit 3", cell.OccupationFlags == 0x119 && cell.AltOccupationFlags == 0x04);
	cell.Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0;
	cell.InfantryOwnerIndex = -1;
	cell.AltInfantryOwnerIndex = -1;
	Unsorted::BridgeHeight = savedBridge;
}

void TestSmall(Things & t)
{
	// No curtain: its Strength in C4 damage, credited to the source.
	static WarheadTypeClass c4;
	WarheadTypeClass * const savedC4 = RulesClass::Instance->C4Warhead;
	RulesClass::Instance->C4Warhead = &c4;
	t.Type.Strength = 125;
	int const damages = t.Soldier.DamagesReceived;
	t.Soldier.InfantryClass::IronCurtain(300, &t.Theirs, true);
	Check("curtain: C4 damage of its strength", t.Soldier.DamagesReceived == damages + 1 && t.Soldier.LastDamage == 125
		&& t.Soldier.LastDamageDistance == 0 && t.Soldier.LastDamageWarhead == &c4 && t.Soldier.LastDamageAttacker == nullptr
		&& t.Soldier.LastDamageIgnoredDefenses && !t.Soldier.LastDamagePreventedEscape && t.Soldier.LastDamageHouse == &t.Theirs);
	Check("curtain: none put up", t.Soldier.IronCurtainTimer.TimeLeft == 0);
	RulesClass::Instance->C4Warhead = savedC4;
	t.Type.Strength = 100;

	// The weapon.
	CellClass * const next = &world->At(6, 5);
	Check("weapon: not DeployFire: TechnoClass's", t.Soldier.InfantryClass::SelectWeapon(next)
		== t.Soldier.TechnoClass::SelectWeapon(next));
	t.Type.DeployFire = true;
	t.Type.DeployFireWeapon = 1;
	t.Type.OpenTransportWeapon = -1;
	Check("weapon: DeployFire, not deployed: 0", t.Soldier.InfantryClass::SelectWeapon(next) == 0);
	t.Soldier.SequenceAnim = Sequence::DeployedFire;
	Check("weapon: deployed: DeployFireWeapon", t.Soldier.InfantryClass::SelectWeapon(next) == 1);
	t.Soldier.SequenceAnim = Sequence::Ready;
	t.Soldier.InOpenToppedTransport = true;
	Check("weapon: open-topped, no transport weapon: 0", t.Soldier.InfantryClass::SelectWeapon(next) == 0);
	t.Type.OpenTransportWeapon = 1;
	Check("weapon: open-topped: OpenTransportWeapon", t.Soldier.InfantryClass::SelectWeapon(next) == 1);
	t.Soldier.InOpenToppedTransport = false;
	// LIBRARY Delta3 (Phobos 0.3): DeployFireWeapon=-1 chooses by the
	// target, deployed or not; Delta 2 answers the -1 when deployed.
	t.Type.DeployFireWeapon = -1;
	int const byTarget = t.Soldier.TechnoClass::SelectWeapon(next);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3 weapon: -1, not deployed: by the target", t.Soldier.InfantryClass::SelectWeapon(next) == byTarget);
	t.Soldier.SequenceAnim = Sequence::DeployedFire;
	Check("delta3 weapon: -1, deployed: by the target", t.Soldier.InfantryClass::SelectWeapon(next) == byTarget);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("delta2 weapon: -1, deployed: the -1", t.Soldier.InfantryClass::SelectWeapon(next) == -1);
	t.Soldier.SequenceAnim = Sequence::Ready;
	Library::Clear();
	t.Type.DeployFireWeapon = 1;
	t.Type.DeployFire = false;

	// Cheering.
	t.Soldier.CurrentMission = Mission::Guard;
	t.Soldier.SequenceAnim = Sequence::Idle2;
	Check("cheer: guarding, idle", t.Soldier.InfantryClass::CanCheer());
	t.Soldier.CurrentMission = Mission::Area_Guard;
	t.Soldier.SequenceAnim = Sequence::Cheer;
	Check("cheer: area guard, cheering", t.Soldier.InfantryClass::CanCheer());
	t.Soldier.SequenceAnim = Sequence::Walk;
	Check("cheer: not walking", !t.Soldier.InfantryClass::CanCheer());
	t.Soldier.SequenceAnim = Sequence::Ready;
	t.Soldier.CurrentMission = Mission::Move;
	Check("cheer: not in Move", !t.Soldier.InfantryClass::CanCheer());
	int const anims = t.Soldier.AnimsPlayed;
	t.Soldier.InfantryClass::Cheer(false);
	Check("cheer: may not: nothing", t.Soldier.AnimsPlayed == anims);
	t.Soldier.InfantryClass::Cheer(true);
	Check("cheer: forced: Cheer, not forced", t.Soldier.AnimsPlayed == anims + 1 && t.Soldier.LastAnimPlayed == Sequence::Cheer
		&& !t.Soldier.LastAnimForced && !t.Soldier.LastAnimRandomStart);
	t.Soldier.CurrentMission = Mission::Guard;
	t.Soldier.InfantryClass::Cheer(false);
	Check("cheer: may: Cheer", t.Soldier.AnimsPlayed == anims + 2);
	// An enslaved slave: gamemd cheers; LIBRARY Delta6 (Phobos 0.5's fix)
	// not, unless forced (the freed slave's cheer).
	t.Soldier.SlaveOwner = &t.Soldier;
	t.Soldier.InfantryClass::Cheer(false);
	Check("cheer: a slave, delta off: Cheer", t.Soldier.AnimsPlayed == anims + 3);
	Library::Select(Library::Id::Delta6);
	t.Soldier.InfantryClass::Cheer(false);
	Check("cheer: a slave, delta6: nothing", t.Soldier.AnimsPlayed == anims + 3);
	t.Soldier.InfantryClass::Cheer(true);
	Check("cheer: a slave, delta6, forced: Cheer", t.Soldier.AnimsPlayed == anims + 4);
	Library::Clear();
	t.Soldier.SlaveOwner = nullptr;

	// The two thunks.
	Check("waypoints: TechnoClass's", t.Soldier.InfantryClass::CanUseWaypoint() == t.Soldier.TechnoClass::CanUseWaypoint());
	Check("attack on the move: TechnoClass's",
		t.Soldier.InfantryClass::CanAttackOnTheMove() == t.Soldier.TechnoClass::CanAttackOnTheMove());

	// Speed: FootClass's 10 (Speed 10 at 100%, the owner's country 1.0).
	int const base = t.Soldier.FootClass::GetCurrentSpeed();
	t.Soldier.Crawling = false;
	Check("speed: standing: FootClass's", t.Soldier.InfantryClass::GetCurrentSpeed() == base);
	t.Soldier.Crawling = true;
	t.Type.Crawls = true;
	Check("speed: crawling, Crawls: a third less", t.Soldier.InfantryClass::GetCurrentSpeed() == base - base / 3);
	t.Type.Crawls = false;
	Check("speed: crawling, not Crawls: half again", t.Soldier.InfantryClass::GetCurrentSpeed() == base + base / 2);
	// LIBRARY Delta6 ProneSpeed= (Phobos 0.5): 0.67 and 1.5 by default,
	// the product cut.
	Library::Select(Library::Id::Delta6);
	t.Type.Crawls = true;
	Check("speed: crawling, Crawls, delta6: 6", t.Soldier.InfantryClass::GetCurrentSpeed() == 6);
	t.Type.Crawls = false;
	Check("speed: crawling, not Crawls, delta6: 15", t.Soldier.InfantryClass::GetCurrentSpeed() == 15);
	Library::Clear();
	t.Soldier.Crawling = false;
	Check("speed: a base that shows the truncation", base == 10);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	world->Reset();
	Things * const t = new Things;
	Arm(*t);
	t->Type.Speed = 10;
	t->Soldier.SpeedPercentage = 1.0;
	t->Soldier.SpeedMultiplier = 1.0;
	TestIdentity(*t);
	TestReady(*t);
	TestFLH(*t);
	TestDisguise(*t);
	TestMark(*t);
	TestSmall(*t);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
