// VERIFIES 0x41D300
// VERIFIES 0x41D7E0
// VERIFIES 0x41D830
// VERIFIES 0x41D860
// VERIFIES 0x41D540
// VERIFIES 0x41DC80
// VERIFIES 0x41D6F0
// VERIFIES 0x41D780
// AirstrikeClass's launch, its pointer clean-up and its saved-game image
// (wave 14b, lower range), on the wave 10a world.
//
// Expected values by hand from the disassembly: the recharge comparison is
// a signed `jg` (ready at TeamDissolveFrame + recharge exactly), the target
// cell is each coordinate / 256 toward zero, the walk in RemoveMember looks
// 101 aircraft down the list. The aircraft are made by the pending
// reinforcement function (0x65E850), whose handler checks the arguments and
// threads the flight as the executable does.
#include "w12n_common.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/pending.h"
#include "trigger/triggerimage.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// What the reinforcement function was asked for.
struct Made
{
	HouseClass * House = nullptr;
	int Type = -1;
	int Count = -1;
	Mission Order = Mission::None;
	AbstractClass * Target = nullptr;
	AbstractClass * Destination = reinterpret_cast<AbstractClass *>(1);
	int Passenger = -1;
	int Passengers = -1;
	AirstrikeClass * Strike = nullptr;
};

bool InArray(AirstrikeClass const * strike)
{
	for (int i = 0; i < AirstrikeClass::Array.Count; ++i) {
		if (AirstrikeClass::Array.Items[i] == strike) {
			return true;
		}
	}
	return false;
}

void TestConstructorAndCanStrike()
{
	int const before = AirstrikeClass::Array.Count;
	AirstrikeClass * const strike = new AirstrikeClass();
	Check("default constructor: appended to the array", AirstrikeClass::Array.Count == before + 1
		&& AirstrikeClass::Array.Items[before] == strike);
	Check("default constructor: nothing set", strike->Owner == nullptr && strike->Target == nullptr
		&& strike->FirstObject == nullptr && !strike->IsOnMission && strike->AirstrikeTeam == 0);

	FakeTechno caller(AbstractType::Infantry);
	FakeTechno victim(AbstractType::Unit);
	FakeTechno other(AbstractType::Unit);
	strike->Owner = &caller;
	strike->AirstrikeRechargeTime = 450;
	strike->EliteAirstrikeRechargeTime = 300;
	strike->TeamDissolveFrame = 100;
	strike->Target = &victim;

	// Not on its way: ready when 100 + 450 <= now; before that only a new
	// target is accepted.
	Unsorted::CurrentFrame = 549;
	Check("can strike: recharging, the same target, no", !strike->CanStrike(&victim));
	Check("can strike: recharging, another target, yes", strike->CanStrike(&other));
	Unsorted::CurrentFrame = 550;
	Check("can strike: recharged at 550 exactly", strike->CanStrike(&victim));
	// An elite owner waits EliteAirstrikeRechargeTime: 100 + 300.
	caller.Veterancy.Veterancy = 2.0f;
	Unsorted::CurrentFrame = 399;
	Check("can strike: elite, 399 too early", !strike->CanStrike(&victim));
	Unsorted::CurrentFrame = 400;
	Check("can strike: elite, recharged at 400", strike->CanStrike(&victim));
	// On its way: only a new target, however long ago.
	strike->IsOnMission = true;
	Unsorted::CurrentFrame = 100000;
	Check("can strike: on its way, the same target, no", !strike->CanStrike(&victim));
	Check("can strike: on its way, another target, yes", strike->CanStrike(&other));
	// The sum is a 32-bit signed one: a dissolve frame near the top wraps
	// below the frame and counts as recharged.
	strike->IsOnMission = false;
	strike->TeamDissolveFrame = 0x7FFFFF00;
	Unsorted::CurrentFrame = 5;
	Check("can strike: the wrapped sum is below the frame", strike->CanStrike(&victim));

	delete strike;
	Check("destructor: out of the array", !InArray(strike) && AirstrikeClass::Array.Count == before);
	Unsorted::CurrentFrame = 100;
}

void TestLaunch()
{
	world->Reset();
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	AircraftTypeClass fighter;
	AircraftTypeClass eliteFighter;
	fighter.ArrayIndex = 3;
	eliteFighter.ArrayIndex = 5;
	InfantryTypeClass para;
	para.ArrayIndex = 7;
	world->Rules.SovParaDropInf.AddItem(&para);
	world->Rules.LaserTargetColor = 2;
	world->Rules.ColorAdd[2] = ColorStruct{10, 20, 30};

	FakeTechno caller(AbstractType::Infantry);
	caller.Owner = &house;
	AirstrikeClass strike;
	strike.Owner = &caller;
	strike.AirstrikeTeam = 3;
	strike.EliteAirstrikeTeam = 5;
	strike.AirstrikeTeamType = &fighter;
	strike.EliteAirstrikeTeamType = &eliteFighter;
	strike.unknown_34 = 9;

	// A unit target at (-100, 300): the cell is (0, 1), toward zero.
	FakeTechno tank(AbstractType::Unit);
	tank.Location = CoordStruct{-100, 300, 0};

	std::vector<Made> calls;
	int answer = 0;
	FakeFoot jetA(AbstractType::Aircraft);
	FakeFoot jetB(AbstractType::Aircraft);
	Place(jetA, Centre(2, 2));
	Place(jetB, Centre(2, 3));
	jetA.Ammo = 1;
	jetB.Ammo = 1;
	Pending::Handler make(0x65E850, [&](HouseClass * owner, int type, int count, Mission order, AbstractClass * target,
		AbstractClass * destination, int passenger, int passengers, AirstrikeClass * airstrike) {
		calls.push_back(Made{owner, type, count, order, target, destination, passenger, passengers, airstrike});
		// The aircraft made are threaded into the flight and marked.
		if (answer > 0) {
			airstrike->FirstObject = &jetA;
			jetA.NextTeamMember = answer > 1 ? &jetB : nullptr;
			jetA.Airstrike = airstrike;
			jetB.Airstrike = answer > 1 ? airstrike : nullptr;
		}
		return answer;
	});

	// Nothing made: the counts are 0, the target is not taken.
	strike.StartMission(&tank);
	Check("launch: asked once", calls.size() == 1);
	Made const & first = calls[0];
	Check("launch: the owner's house, the plain type and team", first.House == &house && first.Type == 3
		&& first.Count == 3);
	Check("launch: attack the target's cell, toward zero, no destination", first.Order == Mission::Attack
		&& first.Target == &world->At(0, 1) && first.Destination == nullptr);
	Check("launch: the first SovParaDropInf type, no passengers, this air strike", first.Passenger == 7
		&& first.Passengers == 0 && first.Strike == &strike);
	Check("launch: none made, on its way all the same", strike.IsOnMission && strike.unknown_bool_3D
		&& strike.unknown_34 == 0 && strike.AirstrikeTeamTypeIndex == 0 && strike.EliteAirstrikeTeamTypeIndex == 0
		&& strike.Target == nullptr);

	// An elite owner, two made, a building target: the elite type and
	// team; the building is marked, timed, tinted and redrawn.
	strike.IsOnMission = false;
	caller.Veterancy.Veterancy = 2.0f;
	answer = 2;
	BuildingTypeClass worksType;
	worksType.Shape = Foundation::_2x2;
	FakeBuilding works;
	works.Type = &worksType;
	works.Location = CoordStruct{1600, 1700, 0};
	strike.StartMission(&works);
	Check("launch: asked again", calls.size() == 2);
	Made const & second = calls[1];
	Check("launch: elite type and team", second.Type == 5 && second.Count == 5 && second.Passenger == 7);
	// The building's centre: (1600 + 128, 1700 + 128) is cell (6, 7).
	Check("launch: the cell under the foundation's centre", second.Target == &world->At(6, 7));
	Check("launch: two made", strike.AirstrikeTeamTypeIndex == 2 && strike.EliteAirstrikeTeamTypeIndex == 2
		&& strike.FirstObject == &jetA);
	Check("launch: the target taken", strike.Target == &works);
	Check("launch: the building marked and redrawn", works.Airstrike == &strike && works.Marks == 1
		&& works.LastMark == MarkType::Change);
	Check("launch: the laser target colour added", works.ColorAdd.R == 10 && works.ColorAdd.G == 20
		&& works.ColorAdd.B == 30 && works.unknown_int_6FC == 1);
	Check("launch: the airstrike timer started", works.AirstrikeTimer.TimeLeft == 100000
		&& works.AirstrikeTimer.StartTime == Unsorted::CurrentFrame);

	// On its way: StartMission retargets (ResetTarget), the same target
	// does nothing.
	works.Marks = 0;
	strike.StartMission(&works);
	Check("start: on its way, the same target, nothing", calls.size() == 2 && works.Marks == 0
		&& strike.Target == &works);
	strike.StartMission(&tank);
	Check("start: on its way, a new target: retargeted, not launched", calls.size() == 2 && strike.Target == &tank
		&& works.Airstrike == nullptr && works.Marks == 1);
	Check("start: the flight given the new target", jetA.LastTargetSet == &tank && jetA.QueuedMission == Mission::Attack
		&& jetB.LastTargetSet == &tank && jetB.QueuedMission == Mission::Attack);

	world->Rules.SovParaDropInf.Clear();
	strike.FirstObject = nullptr;
	jetA.NextTeamMember = nullptr;
	jetA.Airstrike = nullptr;
	jetB.Airstrike = nullptr;
	Retire(works);
	caller.Owner = nullptr;
}

void TestRemoveMember()
{
	AirstrikeClass strike;
	FakeFoot a(AbstractType::Aircraft);
	FakeFoot b(AbstractType::Aircraft);
	FakeFoot c(AbstractType::Aircraft);
	a.NextTeamMember = &b;
	b.NextTeamMember = &c;
	for (FakeFoot * each : {&a, &b, &c}) {
		each->Airstrike = &strike;
	}
	strike.FirstObject = &a;
	strike.EliteAirstrikeTeamTypeIndex = 3;
	strike.IsOnMission = true;
	strike.unknown_bool_3D = true;
	strike.TeamDissolveFrame = 7;
	Unsorted::CurrentFrame = 900;

	strike.RemoveMember(&b);
	Check("remove: the middle one unlinked", a.NextTeamMember == &c && b.NextTeamMember == nullptr
		&& b.Airstrike == nullptr && strike.EliteAirstrikeTeamTypeIndex == 2 && strike.FirstObject == &a);
	Check("remove: still on its way", strike.IsOnMission && strike.TeamDissolveFrame == 7);
	strike.RemoveMember(&b);
	Check("remove: not in the flight, nothing", strike.EliteAirstrikeTeamTypeIndex == 2 && a.NextTeamMember == &c);
	strike.RemoveMember(&a);
	Check("remove: the head, the next one leads", strike.FirstObject == &c && a.NextTeamMember == nullptr
		&& a.Airstrike == nullptr && strike.EliteAirstrikeTeamTypeIndex == 1);
	strike.RemoveMember(&c);
	Check("remove: the last one, the air strike is over", strike.FirstObject == nullptr
		&& strike.EliteAirstrikeTeamTypeIndex == 0 && !strike.IsOnMission && !strike.unknown_bool_3D
		&& strike.TeamDissolveFrame == 900);

	// A flight of 103: the 102nd is found, the 103rd is past the walk.
	static FakeFoot many[103];
	for (int i = 0; i < 103; ++i) {
		many[i].Kind = AbstractType::Aircraft;
		many[i].NextTeamMember = i + 1 < 103 ? &many[i + 1] : nullptr;
		many[i].Airstrike = &strike;
	}
	strike.FirstObject = &many[0];
	strike.EliteAirstrikeTeamTypeIndex = 103;
	strike.RemoveMember(&many[102]);
	Check("remove: the 103rd is not reached", many[101].NextTeamMember == &many[102]
		&& many[102].Airstrike == &strike && strike.EliteAirstrikeTeamTypeIndex == 103);
	strike.RemoveMember(&many[101]);
	Check("remove: the 102nd is", many[100].NextTeamMember == &many[102] && many[101].Airstrike == nullptr
		&& strike.EliteAirstrikeTeamTypeIndex == 102);
	for (FakeFoot & each : many) {
		each.NextTeamMember = nullptr;
		each.Airstrike = nullptr;
	}
	strike.FirstObject = nullptr;
	Unsorted::CurrentFrame = 100;
}

void TestInvalidatePointer()
{
	world->Reset();
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	FakeTechno caller(AbstractType::Infantry);
	caller.Owner = &house;
	AirstrikeClass strike;
	strike.Owner = &caller;
	FakeFoot a(AbstractType::Aircraft);
	FakeFoot b(AbstractType::Aircraft);
	FakeFoot stranger(AbstractType::Aircraft);
	auto fly = [&]() {
		a.NextTeamMember = &b;
		b.NextTeamMember = nullptr;
		a.Airstrike = &strike;
		b.Airstrike = &strike;
		strike.FirstObject = &a;
		strike.EliteAirstrikeTeamTypeIndex = 2;
		strike.IsOnMission = true;
	};

	// Not in a game: the owner going unmarks the flight, which stays.
	Game::IsActive = false;
	fly();
	strike.InvalidatePointer(&caller);
	Check("no game, owner: the flight unmarked, kept", a.Airstrike == nullptr && b.Airstrike == nullptr
		&& strike.FirstObject == &a && a.NextTeamMember == &b && strike.EliteAirstrikeTeamTypeIndex == 2);
	// An aircraft of the flight leaves it; a stranger does nothing.
	fly();
	strike.InvalidatePointer(&b);
	Check("no game, member: out of the flight", a.NextTeamMember == nullptr && b.Airstrike == nullptr
		&& strike.EliteAirstrikeTeamTypeIndex == 1);
	stranger.Airstrike = nullptr;
	strike.InvalidatePointer(&stranger);
	strike.InvalidatePointer(nullptr);
	Check("no game, stranger or none: nothing", strike.FirstObject == &a && strike.EliteAirstrikeTeamTypeIndex == 1);

	// In a game, the owner goes: called off (retreat), emptied, over.
	Game::IsActive = true;
	fly();
	FakeTechno tank(AbstractType::Unit);
	tank.Airstrike = &strike;
	strike.Target = &tank;
	Unsorted::CurrentFrame = 640;
	strike.InvalidatePointer(&caller);
	Check("game, owner: the flight retreats", a.QueuedMission == Mission::Retreat && b.QueuedMission == Mission::Retreat);
	Check("game, owner: the flight emptied", strike.FirstObject == nullptr && a.NextTeamMember == nullptr
		&& a.Airstrike == nullptr && b.Airstrike == nullptr && strike.EliteAirstrikeTeamTypeIndex == 0);
	Check("game, owner: over, target forgotten", !strike.IsOnMission && strike.TeamDissolveFrame == 640
		&& strike.Target == nullptr);
	// Quirk kept: ClearTarget forgot the target first, so a unit target
	// keeps its marker.
	Check("game, owner: a unit target keeps its marker", tank.Airstrike == &strike);
	tank.Airstrike = nullptr;

	// An aircraft of the flight goes: out of it.
	fly();
	strike.InvalidatePointer(&a);
	Check("game, member: out, the next leads", strike.FirstObject == &b && a.Airstrike == nullptr
		&& strike.EliteAirstrikeTeamTypeIndex == 1);

	// A building marked by this air strike: alive, nothing; dead, called
	// off.
	fly();
	BuildingTypeClass worksType;
	FakeBuilding works;
	works.Type = &worksType;
	works.Health = 100;
	works.IsAlive = true;
	works.Airstrike = &strike;
	strike.Target = &works;
	a.QueuedMission = Mission::None;
	strike.InvalidatePointer(&works);
	Check("game, live building: nothing", strike.Target == &works && works.Airstrike == &strike
		&& a.QueuedMission == Mission::None);
	works.Health = 0;
	strike.InvalidatePointer(&works);
	Check("game, dead building: called off", strike.Target == nullptr && works.Airstrike == nullptr
		&& a.QueuedMission == Mission::Retreat && strike.FirstObject == &a);
	works.Health = 100;
	works.IsAlive = false;
	works.Airstrike = &strike;
	strike.Target = &works;
	strike.InvalidatePointer(&works);
	Check("game, building no longer alive: called off", strike.Target == nullptr);

	Game::IsActive = false;
	a.NextTeamMember = nullptr;
	strike.FirstObject = nullptr;
	a.Airstrike = nullptr;
	b.Airstrike = nullptr;
	works.Airstrike = nullptr;
	Retire(works);
	caller.Owner = nullptr;
	Unsorted::CurrentFrame = 100;
}

void TestSaveLoad()
{
	FakeTechno caller(AbstractType::Infantry);
	FakeTechno victim(AbstractType::Unit);
	AircraftTypeClass fighter;
	AircraftTypeClass eliteFighter;
	FakeFoot jet(AbstractType::Aircraft);
	AirstrikeClass strike;
	strike.AirstrikeTeam = 3;
	strike.EliteAirstrikeTeam = 5;
	strike.AirstrikeTeamTypeIndex = 2;
	strike.EliteAirstrikeTeamTypeIndex = 1;
	strike.unknown_34 = 0x34;
	strike.unknown_38 = 0x38;
	strike.IsOnMission = true;
	strike.unknown_bool_3D = false;
	strike.TeamDissolveFrame = 777;
	strike.AirstrikeRechargeTime = 450;
	strike.EliteAirstrikeRechargeTime = 300;
	strike.Owner = &caller;
	strike.Target = &victim;
	strike.AirstrikeTeamType = &fighter;
	strike.EliteAirstrikeTeamType = &eliteFighter;
	strike.FirstObject = &jet;

	ByteStream out;
	Check("save: S_OK passed on", strike.Save(&out, 1) == 0);
	Check("save: the address, then 0x60 bytes", out.Bytes.size() == 4 + 0x60);
	Check("save: the fields at their offsets", out.Word(4 + 0x24) == 3 && out.Word(4 + 0x28) == 5
		&& out.Word(4 + 0x2C) == 2 && out.Word(4 + 0x30) == 1 && out.Word(4 + 0x40) == 777
		&& out.Word(4 + 0x44) == 450 && out.Word(4 + 0x48) == 300 && out.Bytes[4 + 0x3C] == 1
		&& out.Bytes[4 + 0x3D] == 0);
	Check("save: null stream", strike.Save(nullptr, 1) == static_cast<long>(static_cast<int>(0x80004003u)));

	ClearSwizzles();
	AirstrikeClass * const blank = new AirstrikeClass();
	out.Position = 0;
	Check("load: S_OK", blank->Load(&out) == 0);
	Check("load: the numbers", blank->AirstrikeTeam == 3 && blank->EliteAirstrikeTeam == 5
		&& blank->AirstrikeTeamTypeIndex == 2 && blank->EliteAirstrikeTeamTypeIndex == 1 && blank->unknown_34 == 0x34
		&& blank->unknown_38 == 0x38 && blank->IsOnMission && !blank->unknown_bool_3D && blank->TeamDissolveFrame == 777
		&& blank->AirstrikeRechargeTime == 450 && blank->EliteAirstrikeRechargeTime == 300);
	// The five pointers are handed to the swizzle manager (cleared until
	// it resolves them), in field order.
	DynamicVectorClass<SwizzlePointerClass> const & asked = SwizzleManagerClass::Instance.Swizzles_Old;
	Check("load: five swizzles", asked.Count == 5);
	if (asked.Count == 5) {
		Check("load: owner, target, the two types, the flight", asked.Items[0].Pointer == reinterpret_cast<void **>(&blank->Owner)
			&& asked.Items[1].Pointer == reinterpret_cast<void **>(&blank->Target)
			&& asked.Items[2].Pointer == reinterpret_cast<void **>(&blank->AirstrikeTeamType)
			&& asked.Items[3].Pointer == reinterpret_cast<void **>(&blank->EliteAirstrikeTeamType)
			&& asked.Items[4].Pointer == reinterpret_cast<void **>(&blank->FirstObject)
			&& asked.Items[0].ID == static_cast<long>(TriggerImage::IdOf(&caller))
			&& asked.Items[4].ID == static_cast<long>(TriggerImage::IdOf(&jet)));
	}
	ClearSwizzles();
	Check("load: null stream, nothing", blank->Load(nullptr) == static_cast<long>(static_cast<int>(0x80004003u))
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	delete blank;
	strike.Owner = nullptr;
	strike.FirstObject = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestConstructorAndCanStrike();
	TestLaunch();
	TestRemoveMember();
	TestInvalidatePointer();
	TestSaveLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
