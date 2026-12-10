// VERIFIES 0x710000
//
// Wave 14b, upper: TechnoClass::ImbueLocomotor, the magnetron's hold on a
// foot (the locomotor warhead's effect). Expected values by hand from the
// disassembly: the order of the calls on the victim and on its old
// locomotor, the fields set on both sides, the missions queued, the
// reference counts of the new locomotor (made with one reference, one more
// for IPiggyback and its copy, one taken by the victim, the copies given
// back) and of the old one (one taken by the piggy-back, the victim's
// dropped). The new locomotor is the converted TeleportLocomotionClass
// (separately verified), registered under its id in the platform's class
// registry; the map is the wave 10a world's. The IPiggyback pointer
// assignment (0x5233A0, LocomotionClass::AssignPiggyback) is converted:
// its AddRef and Release show in the reference counts.
#include "w10a_world.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "locomotion/locomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "platform/com.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> events;
TechnoClass const * magnetronSeen = nullptr;

void Log(char const * format, int a = 0, int b = 0, int c = 0, int d = 0)
{
	char line[96];
	std::snprintf(line, sizeof line, format, a, b, c, d);
	events.emplace_back(line);
}

bool Events(std::vector<std::string> const & expected) { return events == expected; }

std::string Queue(Mission mission, bool start)
{
	char line[48];
	std::snprintf(line, sizeof line, "queue %d %d", static_cast<int>(mission), start ? 1 : 0);
	return line;
}

std::string Force(Mission mission)
{
	char line[48];
	std::snprintf(line, sizeof line, "force %d", static_cast<int>(mission));
	return line;
}

// The locomotor the victim had: records the calls made on it.
struct Old : FakeLocomotion
{
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override { Log("mark %d", static_cast<int>(mark)); }
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override { Log("track %d %d %d %d", track, coord.X, coord.Y, coord.Z); }
};

// Records the victim's own calls in the same list.
struct Victim : FakeFoot
{
	Victim() : FakeFoot(AbstractType::Unit) {}
	void UnmarkAllOccupationBits(CoordStruct const & coords) override
	{
		Log("unmark %d %d %d", coords.X, coords.Y, coords.Z);
		FakeFoot::UnmarkAllOccupationBits(coords);
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		if (destination == nullptr) {
			Log("dest null");
		} else if (destination == magnetronSeen) {
			Log("dest magnetron %d", unknown ? 1 : 0);
		} else {
			Log("dest other");
		}
		FakeFoot::SetDestination(destination, unknown);
	}
	void ForceMission(Mission mission) override
	{
		events.push_back(Force(mission));
		FakeFoot::ForceMission(mission);
	}
	void QueueMission(Mission mission, bool start) override
	{
		events.push_back(Queue(mission, start));
		FakeFoot::QueueMission(mission, start);
	}
};

// The teleport locomotor as the registry makes it; counts how many were
// made and how many are gone, and records a stop.
int made = 0;
int gone = 0;

struct Tele : TeleportLocomotionClass
{
	~Tele() override { ++gone; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override { Log("stop"); }
};

long MakeTele(ClassID const & interfaceId, void ** out)
{
	Tele * const tele = new Tele;
	++made;
	long const result = tele->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete tele;
	}
	return result;
}

// A locomotor without IPiggyback registered under the same id.
struct Plain : FakeLocomotion
{
	~Plain() override { ++gone; }
};

long MakePlain(ClassID const & interfaceId, void ** out)
{
	Plain * const plain = new Plain;
	++made;
	long const result = plain->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete plain;
	}
	return result;
}

ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

void Register(Platform_ComCreator creator)
{
	Platform_ClearComClasses();
	if (creator != nullptr) {
		Platform_RegisterComClass(TeleportID, creator);
	}
	made = 0;
	gone = 0;
	events.clear();
}

Old * OldOf(FootClass & foot)
{
	Old * const old = new Old;
	old->RefCount = 1; // the object's reference
	foot.Locomotor = old;
	return old;
}

HouseTypeClass country;
HouseClass owner;
UnitTypeClass tankType;
UnitTypeClass harvesterType;

void Setup(Victim & victim, FakeFoot & magnetron)
{
	owner.Type = &country;
	owner.IsHumanPlayer = false;
	country.MultiplayPassive = false;
	harvesterType.ResourceGatherer = true;
	victim.TypePtr = &tankType;
	victim.Owner = &owner;
	victim.Location = CoordStruct{300, 400, 5};
	victim.FrozenStill = false;
	magnetron.TypePtr = &tankType;
	magnetron.Owner = &owner;
	magnetronSeen = &magnetron;
}

void Test_Hold()
{
	Register(MakeTele);
	Victim victim;
	FakeFoot magnetron;
	Setup(victim, magnetron);
	Old * const old = OldOf(victim);
	magnetron.ImbueLocomotor(&victim, TeleportID);
	// The old locomotor lets go and is put on no track at the origin; the
	// cells let go at the victim's position; Guard (destination cleared,
	// mission forced); the destination the magnetron; Guard queued, then
	// Hunt for a computer's victim.
	Check("hold: the order of the calls", Events({"mark 0", "track -1 0 0 0", "unmark 300 400 5", "dest null",
		Force(Mission::Guard), "dest magnetron 1", Queue(Mission::Guard, true), Queue(Mission::Hunt, false)}));
	Tele * const tele = static_cast<Tele *>(static_cast<TeleportLocomotionClass *>(victim.Locomotor));
	Check("hold: one new locomotor, the victim's, linked to it", made == 1 && gone == 0 && tele != nullptr
		&& tele->LinkedTo == &victim && tele->RefCount == 1);
	Check("hold: the old locomotor underneath, one reference (the piggy-back's)", tele->Piggybackee == old
		&& old->RefCount == 1);
	Check("hold: the two ends linked", magnetron.LocomotorTarget == &victim && victim.LocomotorSource == &magnetron);
	Check("hold: frozen, attacked by a locomotor, the target cleared", victim.FrozenStill && victim.IsAttackedByLocomotor
		&& victim.TargetsSet == 1 && victim.LastTargetSet == nullptr);
	victim.LocomotorSource = nullptr;
	magnetron.LocomotorTarget = nullptr;
}

void Test_HumanAndPassive()
{
	auto held = [](char const * what, bool human, bool passive, bool gatherer) {
		Register(MakeTele);
		Victim victim;
		FakeFoot magnetron;
		Setup(victim, magnetron);
		owner.IsHumanPlayer = human;
		country.MultiplayPassive = passive;
		// A harvester not riding a piggy-back takes the ordinary path.
		victim.TypePtr = gatherer ? &harvesterType : &tankType;
		OldOf(victim);
		magnetron.ImbueLocomotor(&victim, TeleportID);
		Check(what, events.size() == 7 && events.back() == Queue(Mission::Guard, true) && victim.IsAttackedByLocomotor);
		victim.LocomotorSource = nullptr;
		magnetron.LocomotorTarget = nullptr;
	};
	held("a human's victim: no Hunt", true, false, false);
	held("a passive country's victim: no Hunt", false, true, false);
	held("a harvester without a ride: held, no Hunt", false, false, true);
	owner.IsHumanPlayer = false;
	country.MultiplayPassive = false;
}

void Test_Release()
{
	// The magnetron lets go of the foot it held before the new one; the
	// victim's own hold (a magnetron that is itself held) is let go too.
	Register(MakeTele);
	Victim victim;
	FakeFoot magnetron;
	Setup(victim, magnetron);
	FakeFoot before;
	before.TypePtr = &tankType;
	magnetron.LocomotorTarget = &before;
	before.LocomotorSource = &magnetron;
	FakeFoot heldByVictim;
	heldByVictim.TypePtr = &tankType;
	victim.LocomotorTarget = &heldByVictim;
	heldByVictim.LocomotorSource = &victim;
	OldOf(victim);
	magnetron.ImbueLocomotor(&victim, TeleportID);
	Check("release: the earlier foot let go (on the ground: two clears, let go)", before.LocomotorSource == nullptr
		&& before.IsLetGoByLocomotor && before.DestinationsSet == 2 && before.LastDestinationSet == nullptr
		&& magnetron.TargetsSet == 0);
	Check("release: the victim's own hold let go, its target cleared", victim.LocomotorTarget == nullptr
		&& heldByVictim.LocomotorSource == nullptr && heldByVictim.IsLetGoByLocomotor);
	Check("release: the new hold", magnetron.LocomotorTarget == &victim && victim.LocomotorSource == &magnetron);
	victim.LocomotorSource = nullptr;
	magnetron.LocomotorTarget = nullptr;
}

void Test_BuildingLink()
{
	// A victim in radio contact with a building tells its links it is gone.
	Register(MakeTele);
	Victim victim;
	FakeFoot magnetron;
	Setup(victim, magnetron);
	FakeFoot pad(AbstractType::Building);
	pad.TypePtr = &tankType;
	victim.RadioLinks.Items[0] = &pad;
	OldOf(victim);
	magnetron.ImbueLocomotor(&victim, TeleportID);
	Check("building link: NotifyUnlink sent", pad.RadioCommandsReceived == 1
		&& pad.LastRadioCommandReceived == RadioCommand::NotifyUnlink);
	victim.RadioLinks.Items[0] = nullptr;
	pad.RadioLinks.Items[0] = nullptr;

	// A unit link is not told.
	Register(MakeTele);
	Victim other;
	FakeFoot magnetron2;
	Setup(other, magnetron2);
	FakeFoot tank(AbstractType::Unit);
	tank.TypePtr = &tankType;
	other.RadioLinks.Items[0] = &tank;
	OldOf(other);
	magnetron2.ImbueLocomotor(&other, TeleportID);
	Check("unit link: nothing sent", tank.RadioCommandsReceived == 0 && other.RadioLinks.Items[0] == &tank);
	other.RadioLinks.Items[0] = nullptr;
	other.LocomotorSource = nullptr;
	magnetron2.LocomotorTarget = nullptr;
	victim.LocomotorSource = nullptr;
	magnetron.LocomotorTarget = nullptr;
}

void Test_NoPiggyback()
{
	// The locomotor made has no IPiggyback: the first half stays done,
	// the made locomotor is given back.
	Register(MakePlain);
	Victim victim;
	FakeFoot magnetron;
	Setup(victim, magnetron);
	Old * const old = OldOf(victim);
	magnetron.ImbueLocomotor(&victim, TeleportID);
	Check("no IPiggyback: the first half only", Events({"mark 0", "track -1 0 0 0", "unmark 300 400 5", "dest null",
		Force(Mission::Guard)}));
	Check("no IPiggyback: the made locomotor released, the old kept", made == 1 && gone == 1 && victim.Locomotor == old
		&& old->RefCount == 1 && victim.FrozenStill && !victim.IsAttackedByLocomotor
		&& magnetron.LocomotorTarget == nullptr && victim.LocomotorSource == nullptr);

	// Deliberate change: no class registered (the original raises a COM
	// error): stops after the first half with nothing else changed.
	Register(nullptr);
	Victim stranded;
	Setup(stranded, magnetron);
	Old * const kept = OldOf(stranded);
	magnetron.ImbueLocomotor(&stranded, TeleportID);
	Check("no class registered: the first half only", Events({"mark 0", "track -1 0 0 0", "unmark 300 400 5",
		"dest null", Force(Mission::Guard)}) && stranded.Locomotor == kept && kept->RefCount == 1);

	// Deliberate change: no locomotor (E_POINTER raised): nothing done.
	Register(MakeTele);
	Victim bare;
	Setup(bare, magnetron);
	magnetron.ImbueLocomotor(&bare, TeleportID);
	Check("no locomotor: nothing done", events.empty() && made == 0 && !bare.FrozenStill);

	// No target: nothing.
	magnetron.ImbueLocomotor(nullptr, TeleportID);
	Check("no target: nothing", events.empty() && made == 0);
}

void Test_HarvesterRide()
{
	// A harvester riding a piggy-back (already held, not by a magnetron):
	// the ride ends when it may, its own locomotor back.
	Register(MakeTele);
	Victim harvester;
	FakeFoot magnetron;
	Setup(harvester, magnetron);
	harvester.TypePtr = &harvesterType;
	Old * const old = new Old;
	old->RefCount = 1; // the ride's
	Tele * const ride = new Tele;
	ride->RefCount = 1; // the harvester's
	ride->Link_To_Object(&harvester);
	ride->Piggybackee = old;
	harvester.Locomotor = ride;
	harvester.BeingManipulatedBy = &magnetron;
	magnetron.ImbueLocomotor(&harvester, TeleportID);
	Check("harvester ride ends: no other call, nothing made", events.empty() && made == 0);
	Check("harvester ride ends: its own locomotor back, the ride gone", harvester.Locomotor == old
		&& old->RefCount == 1 && gone == 1 && harvester.BeingManipulatedBy == nullptr);
	Check("harvester ride ends: no hold", magnetron.LocomotorTarget == nullptr && harvester.LocomotorSource == nullptr
		&& !harvester.IsAttackedByLocomotor);

	// Still moving: stopped, its mission cleared and Stop queued.
	Register(MakeTele);
	Victim busy;
	Setup(busy, magnetron);
	busy.TypePtr = &harvesterType;
	Old * const under = new Old;
	under->RefCount = 1;
	Tele * const moving = new Tele;
	moving->RefCount = 1;
	moving->Link_To_Object(&busy);
	moving->Piggybackee = under;
	moving->Moving = true;
	busy.Locomotor = moving;
	magnetron.ImbueLocomotor(&busy, TeleportID);
	Check("harvester still moving: stopped, no mission, Stop queued", Events({"stop", Force(Mission::None),
		Queue(Mission::Stop, false)}));
	Check("harvester still moving: the ride kept", busy.Locomotor == moving && moving->RefCount == 1
		&& moving->Piggybackee == under && gone == 0 && made == 0);
	moving->Moving = false;
}

} // namespace

int main()
{
	static World theWorld;
	Test_Hold();
	Test_HumanAndPassive();
	Test_Release();
	Test_BuildingLink();
	Test_NoPiggyback();
	Test_HarvesterRide();
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
