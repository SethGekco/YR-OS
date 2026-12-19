// FootClass::Mission_Enter (wave 20b, lower range), run by its qualified
// name on a vehicle of the wave 10a world. Expected values by hand from
// the disassembly of 0x4D9290: the delay is Rate x 900 (Rate 0.5: 450,
// exact) plus the scenario's draw of 0 to 2, read from a copy of the
// generator. The radio traffic, idle mode, the next mission and the
// destinations set are recorded by the vehicle; the loading answer is
// scripted. The piggy-back locomotor answers IPiggyback to QueryInterface
// and counts its end; its deletion is seen through its destructor.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

struct Mover : FakeUnit
{
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Log += "ask " + std::to_string(static_cast<int>(command)) + ";";
		AskedTarget = target;
		return Answer;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Log += "first " + std::to_string(static_cast<int>(command)) + ";";
		return RadioCommand::AnswerInvalid;
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Log += std::string("idle ") + (initial ? "1" : "0") + (unused ? "1" : "0") + ";";
		return false;
	}
	bool NextMission() override
	{
		Log += "next;";
		return true;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Log += std::string("dest ") + (unknown ? "1" : "0") + ";";
		SetTo = destination;
	}
	std::string Log;
	TechnoClass * AskedTarget = nullptr;
	AbstractClass * SetTo = nullptr;
	RadioCommand Answer = RadioCommand::AnswerNegative;
};

int ridesGone = 0;

// A piggy-back locomotor over `Under`: QueryInterface answers it for
// IPiggyback with one more reference; whether the ride may end is the
// test's.
struct Ride : FakeLocomotion, IPiggyback
{
	~Ride() override { ++ridesGone; }
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (out != nullptr && Platform_SameId(interfaceId, LocomotionClass::IID_IPiggyback)) {
			*out = static_cast<IPiggyback *>(this);
			AddRef();
			return 0;
		}
		return FakeLocomotion::QueryInterface(interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return LocomotionClass::AddRef(); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return LocomotionClass::Release(); }
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) override
	{
		Under = pointer;
		return 0;
	}
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion ** pointer) override
	{
		++Ends;
		*pointer = Under;
		Under = nullptr;
		return 0;
	}
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override
	{
		++OkAsked;
		return OkToEnd;
	}
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override
	{
		(void)classId;
		return 0;
	}
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return Under != nullptr; }
	ILocomotion * Under = nullptr;
	bool OkToEnd = false;
	int OkAsked = 0;
	int Ends = 0;
};

bool Same(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

int Delay()
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return 450 + twin.RandomRanged(0, 2);
}

Mover * Fresh()
{
	world->Reset();
	MissionControlClass::Array[static_cast<int>(Mission::Enter)].Rate = 0.5;
	ScenarioClass::Instance->Random = Randomizer(77u);
	Mover * const mover = new Mover; // never deleted
	mover->Type = new UnitTypeClass; // never deleted
	mover->CurrentMission = Mission::Enter;
	mover->Locomotor = nullptr;
	mover->RadioLinks.Items[0] = nullptr;
	return mover;
}

void TestNoPartner()
{
	// Nobody to enter, no destination: idle mode, then the next mission.
	{
		Mover * const mover = Fresh();
		int const expected = Delay();
		// VERIFIES 0x4D9290
		CheckIs("no partner: Rate x 900 plus 0 to 2", mover->FootClass::Mission_Enter(), expected);
		Check("no partner: idle, then the next mission", mover->Log == "idle 01;next;");
		Randomizer twin(77u);
		twin.RandomRanged(0, 2);
		Check("no partner: one draw", Same(twin, ScenarioClass::Instance->Random));
	}
	// An archive target that is no techno is no partner.
	{
		Mover * const mover = Fresh();
		mover->ArchiveTarget = &world->At(3, 3);
		mover->FootClass::Mission_Enter();
		Check("archive cell: no partner", mover->Log == "idle 01;next;");
	}
	// Heading for a unit or an aircraft: not idle.
	{
		Mover * const mover = Fresh();
		FakeUnit * const other = new FakeUnit; // never deleted
		mover->Destination = other;
		mover->FootClass::Mission_Enter();
		Check("heading for a unit: no idle mode", mover->Log == "next;");
		FakeAircraft * const plane = new FakeAircraft; // never deleted
		mover->Destination = plane;
		mover->Log.clear();
		mover->FootClass::Mission_Enter();
		Check("heading for an aircraft: no idle mode", mover->Log == "next;");
		FakeBuilding * const building = new FakeBuilding; // never deleted
		mover->Destination = building;
		mover->Log.clear();
		mover->FootClass::Mission_Enter();
		Check("heading for a building: idle", mover->Log == "idle 01;next;");
	}
}

void TestRefused()
{
	// A radio contact refuses: NotifyUnlink to the first link, idle mode.
	Mover * const mover = Fresh();
	FakeUnit * const partner = new FakeUnit; // never deleted
	FakeUnit * const archive = new FakeUnit; // never deleted
	mover->RadioLinks.Items[0] = partner;
	mover->ArchiveTarget = archive;
	int const expected = Delay();
	CheckIs("refused: the delay", mover->FootClass::Mission_Enter(), expected);
	Check("refused: loading asked of the link, then unlinked and idle",
		mover->Log == "ask 14;first 3;idle 01;" && mover->AskedTarget == partner);

	// The archive target when there is no link.
	mover->RadioLinks.Items[0] = nullptr;
	mover->Log.clear();
	mover->FootClass::Mission_Enter();
	Check("refused: the archive techno asked", mover->Log == "ask 14;first 3;idle 01;" && mover->AskedTarget == archive);

	// LIBRARY Delta4 (Phobos 0.4): the transport answers loading (it sets
	// out for the passenger). gamemd: unlinked and idle, as any refusal.
	// From Delta 4: nothing more, still linked.
	mover->RadioLinks.Items[0] = partner;
	mover->Answer = RadioCommand::AnswerLoading;
	mover->Log.clear();
	Library::Clear();
	mover->FootClass::Mission_Enter();
	Check("loading: gamemd, unlinked and idle", mover->Log == "ask 14;first 3;idle 01;");
	Library::Select(Library::Id::Delta4);
	mover->Log.clear();
	int const later = Delay();
	CheckIs("loading: Delta4, the delay", mover->FootClass::Mission_Enter(), later);
	Check("loading: Delta4, waits linked", mover->Log == "ask 14;" && mover->RadioLinks.Items[0] == partner);
	mover->Answer = RadioCommand::AnswerNegative;
	mover->Log.clear();
	mover->FootClass::Mission_Enter();
	Check("refused: Delta4, still unlinked and idle", mover->Log == "ask 14;first 3;idle 01;");
	Library::Clear();
}

void TestGranted()
{
	FakeUnit * const partner = new FakeUnit; // never deleted
	// Granted, nothing to head for, two queued: the first is the
	// destination (false) and leaves the list.
	{
		Mover * const mover = Fresh();
		mover->RadioLinks.Items[0] = partner;
		mover->Answer = RadioCommand::AnswerPositive;
		AbstractClass * first = &world->At(4, 4);
		AbstractClass * second = &world->At(5, 5);
		mover->unknown_abstract_array_588.AddItem(first);
		mover->unknown_abstract_array_588.AddItem(second);
		int const expected = Delay();
		CheckIs("granted: the delay", mover->FootClass::Mission_Enter(), expected);
		Check("granted: heads for the first queued", mover->Log == "ask 14;dest 0;" && mover->SetTo == first);
		Check("granted: the first left the list", mover->unknown_abstract_array_588.Count == 1
			&& mover->unknown_abstract_array_588.Items[0] == second);
		mover->unknown_abstract_array_588.Clear();
	}
	// Tethered counts as granted; a piggy-back that may end ends: the
	// holder's reference dropped, the locomotor beneath back, the last
	// reference (the query's) deletes the ride.
	{
		Mover * const mover = Fresh();
		mover->RadioLinks.Items[0] = partner;
		mover->IsTether = true;
		FakeLocomotion * const under = new FakeLocomotion; // never deleted
		Ride * const ride = new Ride;
		ride->Under = under;
		ride->OkToEnd = true;
		ride->RefCount = 1; // the foot's holder
		mover->Locomotor = ride;
		AbstractClass * first = &world->At(4, 4);
		mover->unknown_abstract_array_588.AddItem(first);
		ridesGone = 0;
		mover->FootClass::Mission_Enter();
		Check("tethered: heads for the queued one", mover->Log == "ask 14;dest 0;" && mover->SetTo == first
			&& mover->unknown_abstract_array_588.Count == 0);
		Check("tethered: the piggy-back ended", mover->Locomotor == under && ridesGone == 1);
		mover->unknown_abstract_array_588.Clear();
		mover->Locomotor = nullptr;
	}
	// A ride that may not end stays, its references as before.
	{
		Mover * const mover = Fresh();
		mover->RadioLinks.Items[0] = partner;
		mover->Answer = RadioCommand::AnswerPositive;
		Ride * const stays = new Ride; // never deleted
		stays->RefCount = 1;
		mover->Locomotor = stays;
		mover->unknown_abstract_array_588.AddItem(&world->At(4, 4));
		ridesGone = 0;
		mover->FootClass::Mission_Enter();
		Check("ride may not end: kept", mover->Locomotor == stays && stays->RefCount == 1 && stays->Ends == 0
			&& stays->OkAsked == 1 && ridesGone == 0);
		mover->unknown_abstract_array_588.Clear();
		mover->Locomotor = nullptr;
	}
	// With a destination: a Teleporter heads for it afresh (cleared first,
	// unknown_5A0 too); any other type does nothing more.
	{
		Mover * const mover = Fresh();
		mover->RadioLinks.Items[0] = partner;
		mover->Answer = RadioCommand::AnswerPositive;
		AbstractClass * const target = &world->At(6, 6);
		mover->Destination = target;
		mover->unknown_5A0 = &world->At(7, 7);
		mover->FootClass::Mission_Enter();
		Check("granted, a destination, no Teleporter: nothing", mover->Log == "ask 14;"
			&& mover->Destination == target && mover->unknown_5A0 == &world->At(7, 7));
		mover->Type->Teleporter = true;
		mover->Log.clear();
		mover->FootClass::Mission_Enter();
		Check("Teleporter: heads for its destination afresh", mover->Log == "ask 14;dest 1;" && mover->SetTo == target
			&& mover->Destination == nullptr && mover->unknown_5A0 == nullptr);
	}
	// Nothing queued and no destination: a Teleporter is told null.
	{
		Mover * const mover = Fresh();
		mover->RadioLinks.Items[0] = partner;
		mover->Answer = RadioCommand::AnswerPositive;
		mover->Type->Teleporter = true;
		mover->SetTo = partner;
		mover->FootClass::Mission_Enter();
		Check("Teleporter, nothing queued: told null", mover->Log == "ask 14;dest 1;" && mover->SetTo == nullptr);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	TestNoPartner();
	TestRefused();
	TestGranted();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
