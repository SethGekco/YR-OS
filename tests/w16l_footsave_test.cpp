// The saved-game, sync CRC and expiring-pointer slots of FootClass,
// AircraftClass, InfantryClass, BuildingClass and LightSourceClass (wave
// 16b, lower range), on the wave 10a ground. Each class's Save is read
// back by its Load through the in-memory stream of tests/w15u_memstorage.h.
// Expected values by hand from the disassembly: the saved words at their
// image offsets (4 bytes of id in front), the swizzle requests in the
// order the Loads hand pointers over, and the CRCs from a CRCEngine fed the
// same values in the disassembly's order (the distances worked out by hand:
// (3, 4) is 5 long, (2, 3, 6) 7, (1, 2, 2) 3).
// VERIFIES 0x4DB3C0
// VERIFIES 0x4DB690
// VERIFIES 0x4D9960
// VERIFIES 0x4DBAD0
// VERIFIES 0x4D3540
// VERIFIES 0x41B430
// VERIFIES 0x41B5C0
// VERIFIES 0x41B660
// VERIFIES 0x41B610
// VERIFIES 0x521960
// VERIFIES 0x521B00
// VERIFIES 0x51AA10
// VERIFIES 0x521C90
// VERIFIES 0x43B680
// VERIFIES 0x453E20
// VERIFIES 0x454190
// VERIFIES 0x44E8F0
// VERIFIES 0x454260
// VERIFIES 0x451B40
// VERIFIES 0x5550C0
// VERIFIES 0x555110
// VERIFIES 0x44D5D0
// VERIFIES 0x4D82B0
// VERIFIES 0x51CBA0
// VERIFIES 0x51F6E0
// VERIFIES 0x4DA2B0
// VERIFIES 0x4DE580
// VERIFIES 0x4DE620
// VERIFIES 0x5216C0
#include "w10a_world.h"
#include "w15u_memstorage.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/walklocomotionclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W10a::Check;

W10a::World * world = nullptr;

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

// A stream of the in-memory compound file over `Bytes`, read from the
// start.
struct Tape
{
	std::vector<unsigned char> Bytes;
	int Live = 0;
	int Commits = 0;
	W15uStorage::MemoryStream * Open() { return new W15uStorage::MemoryStream(Bytes, Live, Commits); }
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
};

// A stream whose reads and writes fail once `Left` bytes have moved.
struct Failing : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (count > Left) {
			return static_cast<long>(0x80030003u);
		}
		Left -= count;
		std::size_t const take = count < Source.size() - Position ? count : Source.size() - Position;
		std::memcpy(buffer, Source.data() + Position, take);
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		if (count > Left) {
			return static_cast<long>(0x80004005u);
		}
		Left -= count;
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned long Left = 0;
	std::vector<unsigned char> Source;
	std::size_t Position = 0;
};

std::vector<unsigned> Requests(int from)
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = from; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

unsigned Low(double value)
{
	return static_cast<unsigned>(std::bit_cast<std::uint64_t>(value));
}

unsigned High(double value)
{
	return static_cast<unsigned>(std::bit_cast<std::uint64_t>(value) >> 32);
}

// The pointers a test foot held are dropped before it goes (the
// destructors would reach through them).
void Forget(FootClass & foot)
{
	foot.Team = nullptr;
	foot.NextTeamMember = nullptr;
	foot.ParasiteEatingMe = nullptr;
	foot.ParasiteImUsing = nullptr;
	foot.Destination = nullptr;
	foot.LastDestination = nullptr;
	foot.MegaDestination = nullptr;
	foot.MegaTarget = nullptr;
	foot.unknown_5A0 = nullptr;
	foot.unknown_5DC = nullptr;
	foot.NavQueue.Clear();
	foot.unknown_abstract_array_588.Clear();
}

// The foot state both save tests start from.
void Fill(FootClass & foot)
{
	foot.PlanningPathIdx = 3;
	foot.WaypointCell = CellStruct{5, 6};
	foot.ThreatAvoidanceCoefficient = 0.75;
	foot.WalkedFramesSoFar = 9;
	foot.IsMoveSoundPlaying = true;
	foot.MoveSoundDelay = 4;
	foot.CurrentMapCoords = CellStruct{7, -8};
	foot.CurrentTunnelCoords = CoordStruct{1, 2, 3};
	foot.SpeedPercentage = 0.5;
	foot.SpeedMultiplier = 1.25;
	foot.unknown_5A0 = Fake<AbstractClass>(0x5A0);
	foot.Destination = Fake<AbstractClass>(0x111);
	foot.LastDestination = Fake<AbstractClass>(0x222);
	foot.MegaMission = Mission::AttackMove;
	foot.MegaDestination = Fake<AbstractClass>(0x333);
	foot.MegaTarget = Fake<AbstractClass>(0x344);
	foot.Team = Fake<TeamClass>(0x444);
	foot.NextTeamMember = Fake<FootClass>(0x555);
	foot.unknown_5DC = Fake<void>(0x5DC);
	foot.PathDirections[5] = 3;
	foot.PathDelayTimer.StartTime = 10;
	foot.PathDelayTimer.TimeLeft = 20;
	foot.ParasiteEatingMe = Fake<FootClass>(0x666);
	foot.ParasiteImUsing = Fake<ParasiteClass>(0x777);
	foot.TubeIndex = 2;
	foot.IsFiring = true;
	foot.FrozenStill = false;
	foot.unknown_bool_6B8 = true;
	foot.NavQueue.AddItem(Fake<AbstractClass>(0x900));
	foot.NavQueue.AddItem(Fake<AbstractClass>(0x901));
	foot.unknown_abstract_array_588.AddItem(Fake<AbstractClass>(0x880));
}

int walksMade = 0;

long MakeWalk(ClassID const & interfaceId, void ** out)
{
	WalkLocomotionClass * const walk = new WalkLocomotionClass;
	++walksMade;
	long const result = walk->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete walk;
	}
	return result;
}

void TestAircraftSaveLoad()
{
	FakeAircraft source;
	source.UniqueID = 88;
	Fill(source);
	source.Type = Fake<AircraftTypeClass>(0xA0);
	source.DockNowHeadingTo = Fake<BuildingClass>(0xB0);
	source.HasPassengers = true;
	source.IsLocked = true;
	source.NumParadropsLeft = -2;
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("aircraft save: 0", source.Save(out, 0) == 0);
	out->Release();
	int const radio = source.RadioLinks.Capacity;
	std::size_t const image = 4 + 0x6D8;
	std::size_t const lists = image + 4 + 4 * static_cast<std::size_t>(radio);
	Check("aircraft save: the id, the image, the links, the two lists, no locomotor",
		tape.Bytes.size() == lists + 8 + 12
		&& tape.Word(0) == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&source)));
	Check("aircraft save: FootClass's words", tape.Word(4 + 0x520) == 3 && tape.Word(4 + 0x528) == 0x00060005u
		&& tape.Word(4 + 0x530) == Low(0.75) && tape.Word(4 + 0x534) == High(0.75) && tape.Word(4 + 0x538) == 9
		&& tape.Bytes[4 + 0x53C] == 1 && tape.Word(4 + 0x540) == 4 && tape.Word(4 + 0x558) == 0xFFF80007u
		&& tape.Word(4 + 0x56C) == 2 && tape.Word(4 + 0x5A0) == 0x5A0 && tape.Word(4 + 0x5A4) == 0x111
		&& tape.Word(4 + 0x5C4) == 29 && tape.Word(4 + 0x5D4) == 0x444 && tape.Word(4 + 0x5DC) == 0x5DC
		&& tape.Word(4 + 0x5E0 + 20) == 3 && tape.Word(4 + 0x640) == 10 && tape.Word(4 + 0x648) == 20
		&& tape.Word(4 + 0x674) == 0 && tape.Bytes[4 + 0x684] == 2 && tape.Bytes[4 + 0x68D] == 1
		&& tape.Word(4 + 0x694) == 0x666 && tape.Bytes[4 + 0x6B6] == 0 && tape.Bytes[4 + 0x6B8] == 1);
	bool apart = true;
	for (std::size_t at = 0x544; at < 0x558; ++at) {
		apart = apart && tape.Bytes[4 + at] == 0;
	}
	for (std::size_t at = 0x588; at < 0x5A0; ++at) {
		apart = apart && tape.Bytes[4 + at] == 0;
	}
	for (std::size_t at = 0x5AC; at < 0x5C4; ++at) {
		apart = apart && tape.Bytes[4 + at] == 0;
	}
	Check("aircraft save: the sound handle and the lists stay zero in the image", apart);
	Check("aircraft save: AircraftClass's words", tape.Word(4 + 0x6C0) == 0 && tape.Word(4 + 0x6C4) == 0xA0
		&& tape.Bytes[4 + 0x6C9] == 1 && tape.Word(4 + 0x6CC) == 0xB0 && tape.Bytes[4 + 0x6D2] == 1
		&& tape.Bytes[4 + 0x6D3] == 0xFE);
	Check("aircraft save: the lists after the image", tape.Word(lists) == 1 && tape.Word(lists + 4) == 0x880
		&& tape.Word(lists + 8) == 2 && tape.Word(lists + 12) == 0x900 && tape.Word(lists + 16) == 0x901);

	FakeAircraft loaded;
	loaded.UniqueID = 77;
	TargetIndex.Add_Index(77, &loaded);
	FakeLocomotion stale;
	stale.RefCount = 3;
	loaded.Locomotor = &stale;
	loaded.MoveSoundAudioController.Unused = 41;
	// Not in the image: TechnoClass's loading constructor (0x6F4300) makes
	// the list anew (increment 10).
	loaded.CurrentTargets.CapacityIncrement = 4;
	// The executable releases a null loaded locomotor through null (FIX
	// AircraftLoadNoLocomotor leaves it null): the default build loads the
	// image with a walker saved after it, as a game's aircraft has.
	std::vector<unsigned char> const bare = tape.Bytes;
	Platform_ClearComClasses();
	if constexpr (!Fixes::Enabled) {
		WalkLocomotionClass * const walker = new WalkLocomotionClass;
		walker->AddRef();
		ClassID walkId{};
		walker->GetClassID(&walkId);
		Platform_RegisterComClass(walkId, MakeWalk);
		Tape after;
		W15uStorage::MemoryStream * more = after.Open();
		void * persist = nullptr;
		walker->QueryInterface(LocomotionClass::IID_IPersistStream, &persist);
		Platform_OleSaveToStream(static_cast<COM::IPersistStream *>(persist), more);
		static_cast<COM::IPersistStream *>(persist)->Release();
		more->Release();
		walker->Release();
		tape.Bytes.insert(tape.Bytes.end(), after.Bytes.begin(), after.Bytes.end());
	}
	walksMade = 0;
	ClearSwizzles();
	W15uStorage::MemoryStream * in = tape.Open();
	Check("aircraft load: 0", loaded.Load(in) == 0);
	in->Release();
	tape.Bytes = bare;
	if constexpr (Fixes::Enabled) {
		Check("aircraft load: the held locomotor released, none saved", stale.RefCount == 2 && loaded.Locomotor == nullptr);
	} else {
		ILocomotion * const made = loaded.Locomotor;
		Check("aircraft load: the held locomotor released, the saved one held once", stale.RefCount == 2
			&& walksMade == 1 && made != nullptr && made->AddRef() == 2);
		if (made != nullptr) {
			made->Release();
		}
	}
	Platform_ClearComClasses();
	Check("aircraft load: TechnoClass's loading constructor", loaded.CurrentTargets.CapacityIncrement == 10);
	Check("aircraft load: TargetIndex under the loaded id", !TargetIndex.Is_Present(77) && TargetIndex[88] == &loaded);
	Check("aircraft load: the swizzles in order", Requests(0) == std::vector<unsigned>{0x444, 0x555, 0x111, 0x222,
		0x333, 0x344, 0x5DC, 0x666, 0x777, 0x900, 0x901, 0x880, 0xA0, 0xB0});
	Check("aircraft load: the fields back", loaded.UniqueID == 88 && loaded.PlanningPathIdx == 3
		&& loaded.WaypointCell.X == 5 && loaded.WaypointCell.Y == 6 && loaded.ThreatAvoidanceCoefficient == 0.75
		&& loaded.WalkedFramesSoFar == 9 && loaded.CurrentMapCoords.Y == -8 && loaded.CurrentTunnelCoords.Z == 3
		&& loaded.SpeedPercentage == 0.5 && loaded.SpeedMultiplier == 1.25 && loaded.MegaMission == Mission::AttackMove
		&& loaded.PathDirections[5] == 3 && loaded.PathDelayTimer.StartTime == 10 && loaded.PathDelayTimer.TimeLeft == 20
		&& loaded.TubeIndex == 2 && loaded.IsFiring && !loaded.FrozenStill && loaded.unknown_bool_6B8
		&& loaded.HasPassengers && loaded.IsLocked && loaded.NumParadropsLeft == -2);
	Check("aircraft load: the pointers taken, unknown_5A0 cleared", loaded.Team == nullptr && loaded.Destination == nullptr
		&& loaded.Type == nullptr && loaded.DockNowHeadingTo == nullptr && loaded.unknown_5A0 == nullptr);
	Check("aircraft load: the lists read back", loaded.NavQueue.Count == 2 && loaded.unknown_abstract_array_588.Count == 1
		&& loaded.NavQueue.CapacityIncrement == 10);
	Check("aircraft load: the move sound made again", !loaded.IsMoveSoundPlaying && loaded.MoveSoundDelay == 0
		&& loaded.MoveSoundAudioController.Unused == 41);
	TargetIndex.Remove_Index(88);
	ClearSwizzles();

	// A failed read: answered at once, the aircraft out of the index.
	FakeAircraft broken;
	broken.UniqueID = 66;
	broken.CurrentTargets.CapacityIncrement = 4;
	TargetIndex.Add_Index(66, &broken);
	Failing reader;
	reader.Source = tape.Bytes;
	reader.Left = static_cast<unsigned long>(lists + 4);
	Check("aircraft load: a failed read answers its HRESULT", broken.Load(&reader) == static_cast<long>(0x80030003u)
		&& !TargetIndex.Is_Present(66) && !TargetIndex.Is_Present(88) && broken.CurrentTargets.CapacityIncrement == 4);
	ClearSwizzles();

	// A failing stream: TechnoClass's part drops its answer, FootClass's
	// first count does not.
	Failing writer;
	Check("foot save: a failed write answers its HRESULT", source.FootClass::Save(&writer, 0) == static_cast<long>(0x80004005u));
	Forget(source);
	source.Type = nullptr;
	source.DockNowHeadingTo = nullptr;
	Forget(loaded);
	Forget(broken);
}


void TestLocomotorRoundTrip()
{
	Platform_ClearComClasses();
	WalkLocomotionClass * const walker = new WalkLocomotionClass;
	walker->AddRef(); // the foot's reference
	walker->HeadToCoord = CoordStruct{7, 8, 9};
	ClassID walkId{};
	walker->GetClassID(&walkId);
	Platform_RegisterComClass(walkId, MakeWalk);
	FakeInfantry source;
	source.Locomotor = walker;
	unsigned long const references = walker->AddRef() - 1;
	walker->Release();
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("infantry save with a walker: 0", source.Save(out, 0) == 0);
	out->Release();
	Check("infantry save with a walker: its references as they were", walker->AddRef() - 1 == references);
	walker->Release();
	FakeInfantry loaded;
	walksMade = 0;
	ClearSwizzles();
	W15uStorage::MemoryStream * in = tape.Open();
	Check("infantry load with a walker: 0", loaded.Load(in) == 0);
	in->Release();
	WalkLocomotionClass * const made = static_cast<WalkLocomotionClass *>(loaded.Locomotor);
	Check("infantry load with a walker: one made and loaded, held once", walksMade == 1 && made != nullptr
		&& made != walker && made->HeadToCoord.X == 7 && made->HeadToCoord.Z == 9 && made->AddRef() == 2);
	if (made != nullptr) {
		made->Release();
		made->Owner = nullptr;
		made->LinkedTo = nullptr;
	}
	walker->Owner = nullptr;
	walker->LinkedTo = nullptr;
	ClearSwizzles();
	Platform_ClearComClasses();
	TargetIndex.Remove_Index(source.UniqueID);
	TargetIndex.Remove_Index(loaded.UniqueID);
	// Each foot releases the locomotor it holds when it goes.
}

void TestInfantrySaveLoad()
{
	FakeInfantry source;
	source.UniqueID = 501;
	source.Type = Fake<InfantryTypeClass>(0xC0);
	source.Disguise = Fake<ObjectTypeClass>(0xD0);
	source.DisguisedAsHouse = Fake<HouseClass>(0xE0);
	source.SequenceAnim = Sequence::Prone;
	source.unknown_Timer_6C8.StartTime = 4;
	source.unknown_Timer_6C8.TimeLeft = 30;
	source.PanicDurationLeft = 12;
	source.Crawling = true;
	source.unknown_6E0 = 6;
	source.unknown_int_6E8 = 1;
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("infantry save: 0", source.Save(out, 0) == 0);
	out->Release();
	Check("infantry save: InfantryClass's words", tape.Word(4 + 0x6C0) == 0xC0
		&& tape.Word(4 + 0x6C4) == static_cast<unsigned>(Sequence::Prone) && tape.Word(4 + 0x6C8) == 4
		&& tape.Word(4 + 0x6D0) == 30 && tape.Word(4 + 0x6D4) == 12 && tape.Bytes[4 + 0x6DB] == 1
		&& tape.Word(4 + 0x6E0) == 6 && tape.Word(4 + 0x6E8) == 1);
	FakeInfantry loaded;
	// The executable releases a null loaded locomotor through null (FIX
	// InfantryLoadNullLocomotor leaves it null): the default build loads
	// the image with a walker saved after it, as a game's soldier has.
	std::vector<unsigned char> const bare = tape.Bytes;
	Platform_ClearComClasses();
	if constexpr (!Fixes::Enabled) {
		WalkLocomotionClass * const walker = new WalkLocomotionClass;
		walker->AddRef();
		ClassID walkId{};
		walker->GetClassID(&walkId);
		Platform_RegisterComClass(walkId, MakeWalk);
		Tape after;
		W15uStorage::MemoryStream * more = after.Open();
		void * persist = nullptr;
		walker->QueryInterface(LocomotionClass::IID_IPersistStream, &persist);
		Platform_OleSaveToStream(static_cast<COM::IPersistStream *>(persist), more);
		static_cast<COM::IPersistStream *>(persist)->Release();
		more->Release();
		walker->Release();
		tape.Bytes.insert(tape.Bytes.end(), after.Bytes.begin(), after.Bytes.end());
	}
	walksMade = 0;
	ClearSwizzles();
	W15uStorage::MemoryStream * in = tape.Open();
	Check("infantry load: 0", loaded.Load(in) == 0);
	in->Release();
	tape.Bytes = bare;
	if constexpr (Fixes::Enabled) {
		Check("infantry load: none saved, none held (fix)", loaded.Locomotor == nullptr);
	} else {
		ILocomotion * const made = loaded.Locomotor;
		Check("infantry load: the saved locomotor held once", walksMade == 1 && made != nullptr && made->AddRef() == 2);
		if (made != nullptr) {
			made->Release();
		}
	}
	Platform_ClearComClasses();
	// TechnoClass's fields are in the image (TechnoClass::Pack_Image):
	// TechnoClass::Load hands over Disguise (+0x518) and DisguisedAsHouse
	// (+0x51C), then InfantryClass Type; its second hand-over of the two
	// finds them null (the swizzle manager clears what it takes) and asks
	// for nothing.
	Check("infantry load: the swizzles", Requests(0) == std::vector<unsigned>{0xD0, 0xE0, 0xC0});
	Check("infantry load: the fields back", loaded.SequenceAnim == Sequence::Prone
		&& loaded.unknown_Timer_6C8.StartTime == 4 && loaded.unknown_Timer_6C8.TimeLeft == 30
		&& loaded.PanicDurationLeft == 12 && loaded.Crawling && loaded.unknown_6E0 == 6 && loaded.unknown_int_6E8 == 1
		&& TargetIndex[501] == &loaded);
	TargetIndex.Remove_Index(501);
	ClearSwizzles();
	source.Type = nullptr;
	source.Disguise = nullptr;
	source.DisguisedAsHouse = nullptr;
}

// A parasite half that records what it was told (slot 10).
class Told : public ParasiteClass
{
public:
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Calls;
		Last = object;
		LastRemoved = removed;
	}
	int Calls = 0;
	AbstractClass * Last = nullptr;
	bool LastRemoved = false;
};

void TestFootPointerExpired()
{
	HouseClass house;
	house.ArrayIndex = 0;
	FakeAircraft foot;
	foot.Owner = &house;
	FakeAircraft gone;
	FakeAircraft after;
	gone.NextTeamMember = &after;

	// Team, the next team member (only when removed), the archive
	// target and LastDestination.
	foot.Team = reinterpret_cast<TeamClass *>(&gone);
	foot.NextTeamMember = &gone;
	foot.ArchiveTarget = &gone;
	foot.LastDestination = &gone;
	foot.FootClass::PointerExpired(&gone, false);
	Check("foot expiry: the team and the others; the next member kept when not removed", foot.Team == nullptr
		&& foot.NextTeamMember == &gone && foot.ArchiveTarget == nullptr && foot.LastDestination == nullptr);
	foot.FootClass::PointerExpired(&gone, true);
	Check("foot expiry: the next member replaced by its next", foot.NextTeamMember == &after);
	foot.NextTeamMember = nullptr;

	// The parasite inside: kept while it lives in a started scenario, its
	// half told (as removed); dropped with no health left.
	bool const started = Game::ScenarioStarted;
	Game::ScenarioStarted = true;
	FakeAircraft eater;
	Told half;
	eater.ParasiteImUsing = &half;
	eater.Health = 5;
	foot.ParasiteEatingMe = &eater;
	foot.FootClass::PointerExpired(&eater, false);
	Check("foot expiry: a living parasite kept, its half told", foot.ParasiteEatingMe == &eater && half.Calls == 1
		&& half.Last == &eater && half.LastRemoved);
	eater.Health = 0;
	foot.FootClass::PointerExpired(&eater, false);
	Check("foot expiry: a dead parasite dropped", foot.ParasiteEatingMe == nullptr && half.Calls == 1);
	eater.Health = 5;
	foot.ParasiteEatingMe = &eater;
	Game::ScenarioStarted = false;
	foot.FootClass::PointerExpired(&eater, false);
	Check("foot expiry: outside a scenario the parasite dropped", foot.ParasiteEatingMe == nullptr);
	foot.ParasiteEatingMe = &eater;
	Game::ScenarioStarted = true;
	foot.FootClass::PointerExpired(&foot, false);
	Check("foot expiry: itself expiring drops the parasite after its half is told", foot.ParasiteEatingMe == nullptr
		&& half.Calls == 2 && half.Last == &foot);
	Game::ScenarioStarted = started;
	eater.ParasiteImUsing = nullptr;

	// Destination: a techno not removed stays while its cell is sensed by
	// the owner; removed, or unsensed, it goes with unknown_5A0.
	FakeAircraft target;
	target.Location = CoordStruct{2 * 256 + 10, 3 * 256 + 20, 0};
	CellClass & cell = world->At(2, 3);
	cell.SensorsOfHouses[0] = 1;
	foot.Destination = &target;
	foot.unknown_5A0 = &target;
	foot.FootClass::PointerExpired(&target, false);
	Check("foot expiry: a sensed destination kept", foot.Destination == &target);
	foot.FootClass::PointerExpired(&target, true);
	Check("foot expiry: a removed destination dropped", foot.Destination == nullptr && foot.unknown_5A0 == nullptr);
	cell.SensorsOfHouses[0] = 0;
	foot.Destination = &target;
	foot.FootClass::PointerExpired(&target, false);
	Check("foot expiry: an unsensed destination dropped", foot.Destination == nullptr);

	// The attack-move target becomes its cell.
	foot.MegaTarget = &target;
	foot.FootClass::PointerExpired(&target, true);
	Check("foot expiry: the mega target's cell", foot.MegaTarget == nullptr
		&& foot.MegaDestination == static_cast<AbstractClass *>(&world->At(2, 3)));
	foot.FootClass::PointerExpired(&world->At(2, 3), true);
	Check("foot expiry: the mega destination", foot.MegaDestination == nullptr);

	// Both lists lose every entry of the object.
	FakeAircraft other;
	foot.NavQueue.AddItem(&target);
	foot.NavQueue.AddItem(&other);
	foot.NavQueue.AddItem(&target);
	foot.unknown_abstract_array_588.AddItem(&target);
	foot.FootClass::PointerExpired(&target, true);
	Check("foot expiry: the lists", foot.NavQueue.Count == 1 && foot.NavQueue.Items[0] == &other
		&& foot.unknown_abstract_array_588.Count == 0);

	// AircraftClass: also the dock and the type.
	foot.DockNowHeadingTo = reinterpret_cast<BuildingClass *>(&other);
	foot.Type = reinterpret_cast<AircraftTypeClass *>(&other);
	foot.PointerExpired(&other, true);
	Check("aircraft expiry: the dock and the type", foot.DockNowHeadingTo == nullptr && foot.Type == nullptr
		&& foot.NavQueue.Count == 0);
	Forget(foot);
	foot.Owner = nullptr;
	gone.NextTeamMember = nullptr;
}

void TestOccupierKeepsDestination()
{
	LentRules lent;
	HouseClass house;
	house.ArrayIndex = 0;
	InfantryTypeClass type("W16LOCC");
	type.Occupier = true;
	FakeInfantry soldier;
	soldier.Owner = &house;
	soldier.Type = &type;
	soldier.CurrentMission = Mission::Capture;
	FakeBuilding building;
	building.IsAlive = true;
	building.Health = 10;
	building.Location = CoordStruct{4 * 256, 4 * 256, 0};
	soldier.Destination = &building;
	soldier.FootClass::PointerExpired(&building, true);
	Check("foot expiry: an Occupier capturing keeps the building", soldier.Destination == &building);
	building.CurrentMission = Mission::Selling;
	soldier.FootClass::PointerExpired(&building, true);
	Check("foot expiry: not one being sold", soldier.Destination == nullptr);
	soldier.Type = &type;
	soldier.PointerExpired(&type, true);
	Check("infantry expiry: the type", soldier.Type == nullptr);
	soldier.Owner = nullptr;
	Retire(building);
}

void TestFootCrc()
{
	unsigned const frame = static_cast<unsigned>(Unsorted::CurrentFrame);
	Unsorted::CurrentFrame = 100;
	FakeAircraft foot;
	FakeAircraft target;
	target.UniqueID = 4321;
	foot.ThreatAvoidanceCoefficient = 0.25;
	foot.CurrentMapCoords = CellStruct{3, 4};
	foot.CurrentTunnelCoords = CoordStruct{2, 3, 6};
	foot.SpeedPercentage = 0.5;
	foot.SpeedMultiplier = 2.0;
	foot.Destination = &target;
	foot.PathDelayTimer.StartTime = 90;
	foot.PathDelayTimer.TimeLeft = 25;
	foot.PathWaitTimes = 7;
	foot.unknown_timer_650.StartTime = 50;
	foot.unknown_timer_650.TimeLeft = 25;
	foot.unknown_point3d_678 = CoordStruct{1, 2, 2};
	foot.TubeIndex = -1;
	foot.TubeFaceIndex = 3;
	foot.IsInitiated = true;
	foot.NavQueueLoops = true;
	foot.IonRippleBump = true;
	foot.HasPassengers = true;
	foot.NumParadropsLeft = -3;
	CRCEngine got;
	foot.FootClass::ComputeCRC(got);
	CRCEngine expected;
	foot.TechnoClass::ComputeCRC(expected);
	expected(0.25);
	expected(static_cast<short>(5));
	expected(7);
	expected(0.5);
	expected(2.0);
	expected(4321);
	expected(15); // 25 left less the 10 frames since 90
	expected(7);
	expected(0); // run out
	expected(3);
	expected(static_cast<char>(-1));
	expected(static_cast<char>(3));
	bool const flags[11] = {false, true, false, false, false, false, false, false, true, false, false};
	for (bool const flag : flags) {
		expected(flag);
	}
	expected(static_cast<char>(1));
	Check("foot CRC: the movement state in order", got() == expected());
	CRCEngine aircraft;
	foot.ComputeCRC(aircraft);
	expected(true);
	expected(false);
	expected(false);
	expected(-3);
	Check("aircraft CRC: FootClass's, then the four", aircraft() == expected());

	FakeInfantry soldier;
	soldier.SequenceAnim = Sequence::Walk;
	soldier.unknown_Timer_6C8.StartTime = 95;
	soldier.unknown_Timer_6C8.TimeLeft = 8;
	soldier.PanicDurationLeft = 33;
	soldier.Technician = true;
	soldier.unknown_bool_6DD = true;
	CRCEngine infantry;
	soldier.ComputeCRC(infantry);
	CRCEngine sum;
	soldier.FootClass::ComputeCRC(sum);
	sum(static_cast<int>(Sequence::Walk));
	sum(3);
	sum(33);
	sum(true);
	sum(false);
	sum(false);
	sum(false);
	sum(true);
	Check("infantry CRC: FootClass's, then its own", infantry() == sum());
	foot.Destination = nullptr;
	Unsorted::CurrentFrame = static_cast<int>(frame);
}

void TestBuildingSaveLoad()
{
	unsigned const frame = static_cast<unsigned>(Unsorted::CurrentFrame);
	Unsorted::CurrentFrame = 300;
	FakeBuilding source;
	source.UniqueID = 9001;
	source.Type = Fake<BuildingTypeClass>(0x10);
	source.Factory = Fake<FactoryClass>(0x20);
	source.C4Timer.StartTime = 5;
	source.C4Timer.TimeLeft = 6;
	source.BState = 2;
	source.Anims[3] = Fake<AnimClass>(0x53);
	source.AnimStates[4] = true;
	source.DamageFireAnims[2] = Fake<AnimClass>(0x72);
	source.Upgrades[1] = Fake<BuildingTypeClass>(0x62);
	source.Spotlight = Fake<BuildingLightClass>(0x30);
	source.LightSource = Fake<LightSourceClass>(0x80);
	source.RepairProgress.Value = 5;
	source.RepairProgress.Rate = 7;
	source.HasPower = true;
	source.SecretProduction = Fake<TechnoTypeClass>(0x40);
	source.LightDrawn = -2;
	source.UpgradeLevel = 2;
	source.PrismTargetCoords = CoordStruct{1, 2, 3};
	source.TankBunkerState = 4;
	source.Overpowerers.AddItem(Fake<InfantryClass>(0x31));
	source.Overpowerers.AddItem(Fake<InfantryClass>(0x32));
	source.Occupants.AddItem(Fake<InfantryClass>(0x41));
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("building save: 0", source.Save(out, 0) == 0);
	out->Release();
	std::size_t const lists = 4 + 0x720 + 4 + 4 * static_cast<std::size_t>(source.RadioLinks.Capacity);
	Check("building save: the words", tape.Word(4 + 0x520) == 0x10 && tape.Word(4 + 0x528) == 5
		&& tape.Word(4 + 0x530) == 6 && tape.Word(4 + 0x534) == 2 && tape.Word(4 + 0x55C + 12) == 0x53
		&& tape.Bytes[4 + 0x5B4] == 1 && tape.Word(4 + 0x5C8 + 8) == 0x72 && tape.Word(4 + 0x5F0) == 0x62
		&& tape.Word(4 + 0x614) == 0x80 && tape.Word(4 + 0x620) == 5 && tape.Word(4 + 0x634) == 7
		&& tape.Bytes[4 + 0x660] == 1 && tape.Word(4 + 0x6F4) == 0x40 && (tape.Word(4 + 0x700) & 0xFFFFFFu) == 0x02FFFEu
		&& tape.Word(4 + 0x70C) == 2 && tape.Word(4 + 0x718) == 4 && tape.Word(4 + 0x670) == 0);
	Check("building save: the lists", tape.Bytes.size() == lists + 12 + 8 && tape.Word(lists) == 2
		&& tape.Word(lists + 4) == 0x31 && tape.Word(lists + 8) == 0x32 && tape.Word(lists + 12) == 1
		&& tape.Word(lists + 16) == 0x41);

	FakeBuilding loaded;
	loaded.UniqueID = 9002;
	loaded.CurrentTargets.CapacityIncrement = 4; // TechnoClass's loading constructor (0x6F4300) makes it 10
	TargetIndex.Add_Index(9002, &loaded);
	ClearSwizzles();
	W15uStorage::MemoryStream * in = tape.Open();
	Check("building load: 0", loaded.Load(in) == 0);
	in->Release();
	Check("building load: the swizzles in order", Requests(0) == std::vector<unsigned>{0x10, 0x20, 0x30, 0x40, 0x31,
		0x32, 0x41, 0x53, 0x62, 0x72});
	Check("building load: the loading constructor; the index", loaded.CurrentTargets.CapacityIncrement == 10
		&& loaded.AirstrikeTimer.StartTime == 300 && !TargetIndex.Is_Present(9002)
		&& TargetIndex[9001] == &loaded);
	Check("building load: RepairProgress made again over the image", loaded.RepairProgress.Value == 0
		&& loaded.RepairProgress.Rate == 0 && loaded.RepairProgress.Step == 1
		&& loaded.RepairProgress.Timer.StartTime == 300 && loaded.RepairProgress.Timer.TimeLeft == 0);
	Check("building load: the rest back, the light forgotten", loaded.C4Timer.TimeLeft == 6 && loaded.BState == 2
		&& loaded.AnimStates[4] && loaded.HasPower && loaded.LightDrawn == -2 && loaded.UpgradeLevel == 2
		&& loaded.PrismTargetCoords.Y == 2 && loaded.TankBunkerState == 4 && loaded.LightSource == nullptr
		&& loaded.Overpowerers.Count == 2 && loaded.Occupants.Count == 1);
	TargetIndex.Remove_Index(9001);
	ClearSwizzles();

	// The CRC.
	source.C4Timer.StartTime = 296; // 6 - 4 = 2 left
	source.CashProductionTimer.TimeLeft = 11; // stopped
	source.QueueBState = 3;
	source.OwnerCountryIndex = 4;
	source.C4AppliedBy = nullptr;
	source.unknown_544 = 9;
	source.WallTowerTurret = 1;
	source.LaserFenceFrame = 12;
	source.ShouldRebuild = true;
	source.HasEngineer = true;
	CRCEngine got;
	source.ComputeCRC(got);
	CRCEngine expected;
	source.TechnoClass::ComputeCRC(expected);
	expected(2);
	expected(11);
	expected(2);
	expected(3);
	expected(4);
	expected(9);
	expected(0); // FactoryRetryTimer stopped with nothing
	expected(1);
	expected(12);
	expected(0);
	bool const flags[17] = {true, false, false, true, false, false, false, false, false, false, false, false, false,
		false, true, false, false};
	for (bool const flag : flags) {
		expected(flag);
	}
	expected(0xFFFE);
	expected(static_cast<char>(2));
	Check("building CRC: the building's state in order", got() == expected());
	Unsorted::CurrentFrame = static_cast<int>(frame);

	// A failing stream: the first list count.
	Failing writer;
	Check("building save: a failed write answers its HRESULT", source.Save(&writer, 0) == static_cast<long>(0x80004005u));
	for (AnimClass *& anim : source.Anims) {
		anim = nullptr;
	}
	for (AnimClass *& fire : source.DamageFireAnims) {
		fire = nullptr;
	}
	for (BuildingTypeClass *& upgrade : source.Upgrades) {
		upgrade = nullptr;
	}
	source.Factory = nullptr;
	source.LightSource = nullptr;
	source.Spotlight = nullptr;
	source.SecretProduction = nullptr;
	source.Overpowerers.Clear();
	source.Occupants.Clear();
	Retire(source);
	Retire(loaded);

	// Library Delta 4 (Phobos 0.4): the saved RepairProgress kept (a
	// hospital or armory at work goes on after a load).
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	{
		FakeBuilding again;
		again.UniqueID = 9003;
		TargetIndex.Add_Index(9003, &again);
		W15uStorage::MemoryStream * replay = tape.Open();
		Check("delta4 building load: 0", again.Load(replay) == 0);
		replay->Release();
		Check("delta4 building load: RepairProgress kept", again.RepairProgress.Value == 5 && again.RepairProgress.Rate == 7
			&& again.RepairProgress.Step == source.RepairProgress.Step);
		TargetIndex.Remove_Index(9001);
		ClearSwizzles();
		Retire(again);
	}
	Library::Clear();
}

void TestBuildingPointerExpired()
{
	LentRules lent;
	RulesClass::Instance->ConditionYellow = 0.5;
	BuildingTypeClass type("W16LBLD");
	type.Strength = 100;
	auto name = [&type](BuildingAnimSlot slot, char const * anim, char const * damaged) {
		std::strcpy(type.BuildingAnim[static_cast<int>(slot)].Anim, anim);
		std::strcpy(type.BuildingAnim[static_cast<int>(slot)].Damaged, damaged);
	};
	name(BuildingAnimSlot::Idle, "IDLE", "IDLED");
	name(BuildingAnimSlot::SuperThree, "S3", "S3D");
	FakeBuilding building;
	building.Type = &type;
	building.IsAlive = true;
	building.Health = 10; // 0.1 of the strength: at or below yellow

	// The plain pointers.
	FakeInfantry planter;
	building.C4AppliedBy = &planter;
	building.Factory = reinterpret_cast<FactoryClass *>(&planter);
	building.Spotlight = reinterpret_cast<BuildingLightClass *>(&planter);
	building.LightSource = reinterpret_cast<LightSourceClass *>(&planter);
	building.Overpowerers.AddItem(&planter);
	building.Overpowerers.AddItem(&planter);
	building.Occupants.AddItem(&planter);
	building.Upgrades[2] = reinterpret_cast<BuildingTypeClass *>(&planter);
	int const before = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	building.PointerExpired(&planter, true);
	Check("building expiry: the plain pointers; the first overpowerer only; occupants kept outside setup",
		building.C4AppliedBy == nullptr && building.Factory == nullptr && building.Spotlight == nullptr
		&& building.LightSource == nullptr && building.Upgrades[2] == nullptr && building.Overpowerers.Count == 1
		&& building.Occupants.Count == 1 && building.Type == &type && !building.IsDamaged);
	Unsorted::ScenarioInit = 1;
	building.PointerExpired(&planter, true);
	Check("building expiry: occupants during setup", building.Overpowerers.Count == 0 && building.Occupants.Count == 0);
	Unsorted::ScenarioInit = before;

	// The production animation ending starts Idle: the damaged name, and
	// PlayAnim takes the damaged state (IsDamaged) first.
	FakeAnim production;
	building.Anims[static_cast<int>(BuildingAnimSlot::Production)] = &production;
	building.PointerExpired(&production, true);
	Check("building expiry: production ended, Idle (damaged) played", building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Production)] == &production);
	building.Health = 90;
	building.PointerExpired(&production, true);
	Check("building expiry: production ended, Idle played", !building.IsDamaged);
	building.Anims[static_cast<int>(BuildingAnimSlot::Production)] = nullptr;

	// A damage fire is cleared and nothing more is done (the upgrade
	// naming the same object stays).
	FakeAnim fire;
	building.DamageFireAnims[3] = &fire;
	building.Upgrades[0] = reinterpret_cast<BuildingTypeClass *>(&fire);
	building.PointerExpired(&fire, true);
	Check("building expiry: a damage fire, then nothing more", building.DamageFireAnims[3] == nullptr
		&& building.Upgrades[0] == reinterpret_cast<BuildingTypeClass *>(&fire));

	// A building animation goes to AnimationExpired, and nothing more:
	// SuperTwo run out plays SuperThree.
	FakeAnim super;
	super.IsBuildingAnim = true;
	super.TimeToDie = true;
	building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] = &super;
	building.Upgrades[0] = reinterpret_cast<BuildingTypeClass *>(&super);
	building.Health = 10;
	building.PointerExpired(&super, true);
	Check("building expiry: a building animation ended, SuperThree (damaged) played",
		building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] == nullptr && building.IsDamaged
		&& building.Upgrades[0] == reinterpret_cast<BuildingTypeClass *>(&super));
	building.Upgrades[0] = nullptr;

	// AnimationExpired: SuperFour plays Super, whose names are empty:
	// nothing played (IsDamaged stays).
	building.Health = 90;
	building.Anims[static_cast<int>(BuildingAnimSlot::SuperFour)] = &super;
	building.AnimationExpired(&super);
	Check("anim expired: SuperFour, Super has no name", building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::SuperFour)] == nullptr);
	// SuperTwo not run out: the slot cleared, nothing played.
	super.TimeToDie = false;
	building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] = &super;
	building.AnimationExpired(&super);
	Check("anim expired: not run out, nothing played", building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] == nullptr);
	// Special on a UnitRepair building without a radio link: Idle.
	type.UnitRepair = true;
	building.Anims[static_cast<int>(BuildingAnimSlot::Special)] = &super;
	building.AnimationExpired(&super);
	Check("anim expired: Special on a repair bay, Idle played", !building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Special)] == nullptr);
	// Special on another type: only an IsAnimDelayedFire type whose
	// animation ran out goes on (Active, whose names are empty here).
	type.UnitRepair = false;
	building.Health = 10;
	building.Anims[static_cast<int>(BuildingAnimSlot::Special)] = &super;
	building.AnimationExpired(&super);
	Check("anim expired: Special, not delayed fire: nothing", !building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Special)] == nullptr);
	// An animation in no slot, or a dead building: nothing.
	building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] = &super;
	building.IsAlive = false;
	building.AnimationExpired(&super);
	Check("anim expired: a dead building keeps its slot", building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] == &super);
	building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] = nullptr;

	building.PointerExpired(&type, true);
	Check("building expiry: the type", building.Type == nullptr);
	if constexpr (Fixes::Enabled) {
		// Fixed (PointerExpiredNoType, AnimationExpiredNoType): without a
		// type nothing is played; the slot still clears.
		building.IsAlive = true;
		building.Health = 10;
		building.IsDamaged = false;
		building.Anims[static_cast<int>(BuildingAnimSlot::Production)] = &production;
		building.BuildingClass::PointerExpired(&production, true);
		Check("building expiry, no type (fixed): nothing played", !building.IsDamaged);
		building.Anims[static_cast<int>(BuildingAnimSlot::Production)] = nullptr;
		super.TimeToDie = true;
		building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] = &super;
		building.AnimationExpired(&super);
		Check("anim expired, no type (fixed): the slot cleared, nothing played", !building.IsDamaged
			&& building.Anims[static_cast<int>(BuildingAnimSlot::SuperTwo)] == nullptr);
	}
	Retire(building);
}

void TestLightSourceSaveLoad()
{
	LightSourceClass light(10, 20, 30, 512, 100, 1, 2, 3);
	light.UniqueID = 123;
	light.DetailLevel = 1;
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("light save: 0", light.Save(out, 1) == 0 && !light.Dirty);
	out->Release();
	Check("light save: the id and the image", tape.Bytes.size() == 4 + 0x4C && tape.Word(4 + 0x10) == 123
		&& tape.Word(4 + 0x24) == 100 && tape.Word(4 + 0x2C) == 2 && tape.Word(4 + 0x34) == 1
		&& tape.Word(4 + 0x38) == 10 && tape.Word(4 + 0x40) == 30 && tape.Word(4 + 0x44) == 512
		&& tape.Bytes[4 + 0x48] == 0);
	LightSourceClass loaded(0, 0, 0, 0, 0, 0, 0, 0);
	W15uStorage::MemoryStream * in = tape.Open();
	Check("light load: 0", loaded.Load(in) == 0);
	in->Release();
	Check("light load: the fields back", loaded.UniqueID == 123 && loaded.LightIntensity == 100
		&& loaded.LightTint[2] == 3 && loaded.DetailLevel == 1 && loaded.Location.Y == 20
		&& loaded.LightVisibility == 512 && !loaded.Activated);
	Failing writer;
	Check("light save: a failed write answers its HRESULT", light.Save(&writer, 0) == static_cast<long>(0x80004005u));
	ClearSwizzles();
}

// A building whose slot 311 (Place) is counted.
class PlaceProbe : public FakeBuilding
{
public:
	void Place(bool captured) override
	{
		++Places;
		LastCaptured = captured;
	}
	int Places = 0;
	bool LastCaptured = true;
};

void TestBuildingDiscoveredBy()
{
	BuildingTypeClass type("W16LDSC");
	type.ArrayIndex = 33;
	HouseClass owner;
	HouseClass other;
	owner.IsHumanPlayer = true;
	HouseClass * const player = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr; // every finder is a computer here
	int const scenarioInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	auto make = [&](PlaceProbe & building, Mission current, Mission queued) {
		building.Type = &type;
		building.Owner = &owner;
		building.CurrentMission = current;
		building.QueuedMission = queued;
	};

	// A human player's building found by another house: placed.
	PlaceProbe human;
	make(human, Mission::Guard, Mission::None);
	owner.LastBuiltBuildingType = -1;
	Check("discovered: true", human.DiscoveredBy(&other));
	Check("discovered: the owner's notes", owner.LastBuiltBuildingType == 33 && owner.IsBuiltSomething
		&& owner.RecheckTechTree);
	Check("discovered: a human player's building is placed", human.Places == 1 && !human.LastCaptured);
	// TechnoClass's answer is no the second time (found by a computer).
	Check("discovered: once only", !human.DiscoveredBy(&other) && human.Places == 1);

	// Being built (current or queued): not placed.
	PlaceProbe building;
	make(building, Mission::Construction, Mission::None);
	Check("discovered: under construction", building.DiscoveredBy(&other) && building.Places == 0);
	PlaceProbe queued;
	make(queued, Mission::Guard, Mission::Construction);
	Check("discovered: construction queued", queued.DiscoveredBy(&other) && queued.Places == 0);

	// A computer player's building: placed only when its owner finds it.
	owner.IsHumanPlayer = false;
	owner.IsInPlayerControl = false;
	PlaceProbe foreign;
	make(foreign, Mission::Guard, Mission::None);
	Check("discovered: a computer's building found by another house", foreign.DiscoveredBy(&other)
		&& foreign.Places == 0);
	PlaceProbe own;
	make(own, Mission::Guard, Mission::Construction);
	Check("discovered: a computer's building found by its owner", own.DiscoveredBy(&owner) && own.Places == 1);
	PlaceProbe ownBuilt;
	make(ownBuilt, Mission::Construction, Mission::None);
	Check("discovered: ... while being built", ownBuilt.DiscoveredBy(&owner) && ownBuilt.Places == 0);

	// At the scenario's start the owner notes nothing of it.
	Unsorted::ScenarioInit = 1;
	owner.LastBuiltBuildingType = -1;
	owner.IsBuiltSomething = false;
	owner.RecheckTechTree = false;
	PlaceProbe early;
	make(early, Mission::Guard, Mission::None);
	Check("discovered: at the start", early.DiscoveredBy(&owner) && owner.LastBuiltBuildingType == -1
		&& !owner.IsBuiltSomething && owner.RecheckTechTree && early.Places == 1);

	PlaceProbe * const all[] = {&human, &building, &queued, &foreign, &own, &ownBuilt, &early};
	for (PlaceProbe * probe : all) {
		probe->Owner = nullptr;
		probe->Type = nullptr;
	}
	Unsorted::ScenarioInit = scenarioInit;
	HouseClass::CurrentPlayer = player;
}

// A soldier whose slot 93 (Scatter) is recorded.
class IdleProbe : public FakeInfantry
{
public:
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastCoords = coords;
		LastIgnoreMission = ignoreMission;
		LastIgnoreDestination = ignoreDestination;
	}
	int Scatters = 0;
	CoordStruct LastCoords{1, 1, 1};
	bool LastIgnoreMission = false;
	bool LastIgnoreDestination = true;
};

// The fakes record slot 289; the converted body is called by its
// qualified name.
void TestFootEnterIdleMode()
{
	// Already entering: nothing.
	IdleProbe busy;
	busy.unknown_bool_6B3 = true;
	busy.ShouldScatterInNextIdle = true;
	Check("idle: once entered, nothing", !busy.FootClass::EnterIdleMode(false, true) && busy.ShouldScatterInNextIdle
		&& busy.Scatters == 0);

	// (The fakes record slot 288, SetDestination.)
	// A queued place: the foot heads for the first, which leaves the list;
	// the scatter asked for is made first.
	IdleProbe queued;
	FakeInfantry first;
	FakeInfantry second;
	queued.unknown_abstract_array_588.AddItem(&first);
	queued.unknown_abstract_array_588.AddItem(&second);
	queued.ShouldScatterInNextIdle = true;
	queued.SpeedPercentage = 1.0;
	Check("idle: the queue's first", queued.FootClass::EnterIdleMode(false, false) && queued.unknown_bool_6B3
		&& queued.LastDestinationSet == &first && queued.DestinationsSet == 1 && queued.unknown_abstract_array_588.Count == 1
		&& queued.unknown_abstract_array_588.Items[0] == &second && queued.SpeedPercentage == 1.0);
	Check("idle: the scatter", queued.Scatters == 1 && !queued.ShouldScatterInNextIdle && queued.LastIgnoreMission
		&& !queued.LastIgnoreDestination && queued.LastCoords.X == 0 && queued.LastCoords.Y == 0
		&& queued.LastCoords.Z == 0);
	Check("idle: not again", !queued.FootClass::EnterIdleMode(false, false) && queued.unknown_abstract_array_588.Count == 1);

	// A soldier away from its archive target's cell heads back to it.
	FakeInfantry post;
	post.Location = CoordStruct{0x380, 0x180, 0};
	IdleProbe soldier;
	soldier.Location = CoordStruct{0x180, 0x180, 0};
	soldier.ArchiveTarget = &post;
	soldier.CurrentMission = Mission::Guard;
	soldier.SpeedPercentage = 1.0;
	Check("idle: back to the archive", !soldier.FootClass::EnterIdleMode(false, false) && soldier.LastDestinationSet == &post && soldier.DestinationsSet == 1
		&& soldier.ArchiveTarget == nullptr && soldier.QueuedMission == Mission::Move
		&& soldier.SpeedPercentage == 0.0);
	// Area-guarding: the archive stays, no mission queued.
	IdleProbe guard;
	guard.Location = CoordStruct{0x180, 0x180, 0};
	guard.ArchiveTarget = &post;
	guard.CurrentMission = Mission::Area_Guard;
	Check("idle: area guard keeps the archive", !guard.FootClass::EnterIdleMode(false, false) && guard.LastDestinationSet == &post && guard.DestinationsSet == 1
		&& guard.ArchiveTarget == &post && guard.QueuedMission == Mission::None);
	// In the archive's cell: nowhere to go. The cells round toward zero:
	// -0x80 and 0x80 are both in cell 0.
	IdleProbe home;
	home.Location = CoordStruct{0x3FF, 0x1C0, 0};
	home.ArchiveTarget = &post;
	FakeInfantry origin;
	origin.Location = CoordStruct{0x80, 0x80, 0};
	IdleProbe across;
	across.Location = CoordStruct{-0x80, -0x80, 0};
	across.ArchiveTarget = &origin;
	Check("idle: in the archive's cell", !home.FootClass::EnterIdleMode(false, false) && home.DestinationsSet == 0
		&& home.ArchiveTarget == &post && !across.FootClass::EnterIdleMode(false, false) && across.DestinationsSet == 0);
	// A slave keeps still.
	IdleProbe slave;
	slave.Location = CoordStruct{0x180, 0x180, 0};
	slave.ArchiveTarget = &post;
	slave.SlaveOwner = &first;
	Check("idle: a slave", !slave.FootClass::EnterIdleMode(false, false) && slave.DestinationsSet == 0);
	slave.SlaveOwner = nullptr;

	IdleProbe * const probes[] = {&busy, &queued, &soldier, &guard, &home, &across, &slave};
	for (IdleProbe * probe : probes) {
		probe->ArchiveTarget = nullptr;
		probe->unknown_abstract_array_588.Clear();
	}
}

// A soldier whose slot 171 (IsArmed) answers as told.
class ArmedProbe : public IdleProbe
{
public:
	bool IsArmed() const override { return Armed; }
	// Slot 288 recorded by the fakes; this one also takes the destination,
	// as FootClass's would.
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		IdleProbe::SetDestination(destination, unknown);
		if (TakeDestination) {
			Destination = destination;
		}
	}
	bool Armed = false;
	bool TakeDestination = false;
};

// InfantryClass::EnterIdleMode (0x51CBA0): the mission queued (slot 122,
// MissionClass's QueueMission through the fakes: a mission equal to the
// current one is only queued over another queued one, so those cases
// start with Hunt queued).
void TestInfantryEnterIdleMode()
{
	LentRules lent; // IQGuardArea 4
	HouseClass house;
	InfantryTypeClass type("W16LIDL");
	FakeInfantry target;
	auto const idle = [&](ArmedProbe & soldier, Mission current, Mission queued) {
		soldier.Owner = &house;
		soldier.Type = &type;
		soldier.unknown_bool_6B3 = false;
		soldier.CurrentMission = current;
		soldier.QueuedMission = queued;
		return soldier.InfantryClass::EnterIdleMode(false, false);
	};

	// Waiting, or with a mega mission: FootClass's answer only.
	ArmedProbe waiting;
	waiting.Target = &target;
	Check("infantry idle: waiting, nothing queued", !idle(waiting, Mission::Wait, Mission::None)
		&& waiting.QueuedMission == Mission::None && waiting.unknown_bool_6B3);
	ArmedProbe mega;
	mega.Target = &target;
	mega.MegaMission = Mission::Attack;
	Check("infantry idle: a mega mission, nothing queued", !idle(mega, Mission::Sleep, Mission::None)
		&& mega.QueuedMission == Mission::None);
	mega.MegaMission = Mission::None;

	// FootClass's true is passed on: the queue's first place.
	ArmedProbe queuedPlace;
	queuedPlace.Target = &target;
	queuedPlace.unknown_abstract_array_588.AddItem(&target);
	Check("infantry idle: FootClass's true returned, Attack queued", idle(queuedPlace, Mission::Sleep, Mission::None)
		&& queuedPlace.QueuedMission == Mission::Attack);

	// A target: Attack; Sabotage and Capture kept.
	ArmedProbe attacker;
	attacker.Target = &target;
	Check("infantry idle: a target, Attack", !idle(attacker, Mission::Sleep, Mission::None)
		&& attacker.QueuedMission == Mission::Attack);
	idle(attacker, Mission::Sabotage, Mission::Hunt);
	Check("infantry idle: Sabotage kept", attacker.QueuedMission == Mission::Sabotage);
	idle(attacker, Mission::Capture, Mission::Hunt);
	Check("infantry idle: Capture kept", attacker.QueuedMission == Mission::Capture);
	// Patrolling or area-guarding: nothing queued.
	idle(attacker, Mission::Patrol, Mission::None);
	Check("infantry idle: patrolling, nothing queued", attacker.QueuedMission == Mission::None);
	idle(attacker, Mission::Area_Guard, Mission::None);
	Check("infantry idle: area-guarding, nothing queued", attacker.QueuedMission == Mission::None);

	// A destination: Move; Capture and Sabotage kept.
	ArmedProbe mover;
	mover.Destination = &target;
	idle(mover, Mission::Sleep, Mission::None);
	Check("infantry idle: a destination, Move", mover.QueuedMission == Mission::Move);
	idle(mover, Mission::Capture, Mission::Hunt);
	Check("infantry idle: Capture kept moving", mover.QueuedMission == Mission::Capture);
	idle(mover, Mission::Sabotage, Mission::Hunt);
	Check("infantry idle: Sabotage kept moving", mover.QueuedMission == Mission::Sabotage);

	// The next navigation point becomes the destination first.
	ArmedProbe navigator;
	navigator.TakeDestination = true;
	navigator.NavQueue.AddItem(&target);
	idle(navigator, Mission::Sleep, Mission::None);
	Check("infantry idle: the next navigation point, Move", navigator.LastDestinationSet == &target
		&& navigator.QueuedMission == Mission::Move);

	// Neither: already guarding, false and nothing queued.
	ArmedProbe guard;
	Check("infantry idle: guarding, false", !idle(guard, Mission::Guard, Mission::None)
		&& guard.QueuedMission == Mission::None);
	Check("infantry idle: area-guarding, false", !idle(guard, Mission::Area_Guard, Mission::None)
		&& guard.QueuedMission == Mission::None);
	// A Zombie or Paralyzed mission control: false.
	MissionControlClass & sleep = MissionControlClass::Array[static_cast<int>(Mission::Sleep)];
	sleep.Zombie = true;
	Check("infantry idle: a Zombie mission, false", !idle(guard, Mission::Sleep, Mission::None)
		&& guard.QueuedMission == Mission::None);
	sleep.Zombie = false;
	sleep.Paralyzed = true;
	Check("infantry idle: a Paralyzed mission, false", !idle(guard, Mission::Sleep, Mission::None)
		&& guard.QueuedMission == Mission::None);
	sleep.Paralyzed = false;

	// A computer's soldier without a team: Guard below IQGuardArea (unless
	// area-guarding), with a slave owner, or without weapons, Engineer
	// and VehicleThief; else Area_Guard.
	ArmedProbe soldier;
	house.IQLevel2 = 3;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: low IQ, Guard", soldier.QueuedMission == Mission::Guard);
	house.IQLevel2 = 4;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: unarmed, Guard", soldier.QueuedMission == Mission::Guard);
	soldier.Armed = true;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: armed, Area_Guard", soldier.QueuedMission == Mission::Area_Guard);
	soldier.SlaveOwner = &target;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: a slave, Guard", soldier.QueuedMission == Mission::Guard);
	soldier.SlaveOwner = nullptr;
	soldier.Armed = false;
	type.Engineer = true;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: an Engineer, Area_Guard", soldier.QueuedMission == Mission::Area_Guard);
	type.Engineer = false;
	type.VehicleThief = true;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: a VehicleThief, Area_Guard", soldier.QueuedMission == Mission::Area_Guard);
	type.VehicleThief = false;

	// A human's soldier: Guard, or Area_Guard by DefaultToGuardArea.
	house.IsHumanPlayer = true;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: a human's, Guard", soldier.QueuedMission == Mission::Guard);
	type.DefaultToGuardArea = true;
	idle(soldier, Mission::Sleep, Mission::None);
	Check("infantry idle: DefaultToGuardArea, Area_Guard", soldier.QueuedMission == Mission::Area_Guard);
	type.DefaultToGuardArea = false;
	house.IsHumanPlayer = false;
	soldier.Owner = nullptr;
	soldier.Type = nullptr;
}

// A soldier whose deploy weapon (slot 252) is the test's.
class DeployProbe : public FakeInfantry
{
public:
	WeaponStruct * GetDeployWeapon() const override { return Weapon; }
	WeaponStruct * Weapon = nullptr;
};

// InfantryClass::Mission_Unload (0x51F6E0) and FootClass's thunk
// (0x4DA2B0, MissionClass's 450). The fakes record slot 342 (PlayAnim)
// and slot 288 (SetDestination); slot 124 is MissionClass's ForceMission.
void TestInfantryMissionUnload()
{
	LentRules lent;
	HouseClass house;
	InfantryTypeClass plain("W16LDPL");
	InfantryTypeClass deso("DESO");
	SequenceStruct sequences{};
	sequences.Sequences[static_cast<int>(Sequence::Deploy)].CountFrames = 12;
	deso.Sequence = &sequences;
	WeaponTypeClass areaFire;
	areaFire.AreaFire = true;
	WeaponTypeClass direct;
	WeaponStruct areaSlot{};
	areaSlot.WeaponType = &areaFire;
	WeaponStruct directSlot{};
	directSlot.WeaponType = &direct;
	WeaponStruct emptySlot{};

	auto const unload = [&](DeployProbe & soldier, InfantryTypeClass & type, Sequence playing) {
		soldier.Owner = &house;
		soldier.Type = &type;
		soldier.SequenceAnim = playing;
		soldier.CurrentMission = Mission::Unload;
		soldier.AnimsPlayed = 0;
		soldier.DestinationsSet = 0;
		return soldier.InfantryClass::Mission_Unload();
	};

	DeployProbe thunk;
	Check("unload: FootClass's thunk answers 450", thunk.FootClass::Mission_Unload() == 450);

	// Not a Deployer: FootClass's, nothing else.
	DeployProbe soldier;
	plain.Deployer = false;
	Check("unload: not a Deployer, 450", unload(soldier, plain, Sequence::Ready) == 450 && soldier.AnimsPlayed == 0
		&& soldier.CurrentMission == Mission::Unload && soldier.DestinationsSet == 0);

	// Deployed: Undeploy forced, Guard, no destination.
	plain.Deployer = true;
	plain.UndeployDelay = -1;
	for (Sequence deployed : {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire, Sequence::DeployedIdle}) {
		int const answer = unload(soldier, plain, deployed);
		Check("unload: deployed, Undeploy", answer == 450 && soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::Undeploy && soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		Check("unload: deployed, Guard and no destination", soldier.CurrentMission == Mission::Guard
			&& soldier.DestinationsSet == 1 && soldier.LastDestinationSet == nullptr);
	}
	// Deployed with an UndeployDelay: nothing played, FootClass's answer.
	plain.UndeployDelay = 5;
	Check("unload: deployed with a delay, nothing played", unload(soldier, plain, Sequence::Deployed) == 450
		&& soldier.AnimsPlayed == 0 && soldier.CurrentMission == Mission::Guard);

	// Not deployed: Deploy forced; the UndeployDelay is the answer.
	plain.UndeployDelay = -1;
	Check("unload: deploys, 450 without a delay", unload(soldier, plain, Sequence::Ready) == 450
		&& soldier.AnimsPlayed == 1 && soldier.LastAnimPlayed == Sequence::Deploy && soldier.LastAnimForced
		&& soldier.CurrentMission == Mission::Guard && soldier.DestinationsSet == 1);
	plain.UndeployDelay = 7;
	Check("unload: deploys, the UndeployDelay", unload(soldier, plain, Sequence::Ready) == 7);
	plain.UndeployDelay = 0;
	Check("unload: an UndeployDelay of 0 counts", unload(soldier, plain, Sequence::Ready) == 0);

	// A weapon that is not AreaFire, or none: no target.
	plain.UndeployDelay = -1;
	soldier.Weapon = &directSlot;
	unload(soldier, plain, Sequence::Ready);
	soldier.Weapon = &emptySlot;
	unload(soldier, plain, Sequence::Ready);
	Check("unload: no AreaFire weapon, no target", soldier.TargetsSet == 0);

	// An AreaFire deploy weapon: a "DESO" waits its Deploy frames plus one,
	// any other targets its own cell.
	DeployProbe desolator;
	desolator.Weapon = &areaSlot;
	deso.Deployer = true;
	deso.UndeployDelay = -1;
	Check("unload: DESO waits the Deploy frames plus one", unload(desolator, deso, Sequence::Ready) == 13
		&& desolator.TargetsSet == 0);
	deso.UndeployDelay = 4;
	Check("unload: DESO, the UndeployDelay wins", unload(desolator, deso, Sequence::Ready) == 4);
	// Library Alpha 2 (RockPatch 1.05): IsDesolator= gives another type
	// the Desolator's deploy; without the series it targets its cell.
	{
		InfantryTypeClass rad("W16LRAD");
		rad.Sequence = &sequences;
		rad.Deployer = true;
		rad.UndeployDelay = -1;
		CCINIClass ini;
		ini.WriteString("W16LRAD", "IsDesolator", "yes");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_Infantry_Type(&rad, &ini);
		DeployProbe other;
		other.Weapon = &areaSlot;
		Check("alpha2 IsDesolator: waits the Deploy frames plus one", unload(other, rad, Sequence::Ready) == 13
			&& other.TargetsSet == 0);
		Library::Select(Library::Id::Alpha1);
		DeployProbe older;
		older.Weapon = &areaSlot;
		older.IsAlive = true;
		older.Location = CoordStruct{5 * 256 + 100, 6 * 256 + 20, 0};
		Check("alpha1: no IsDesolator, its own cell targeted", unload(older, rad, Sequence::Ready) == 450
			&& older.TargetsSet == 1);
		Library::Clear();
		for (DeployProbe * probe : {&other, &older}) {
			probe->Owner = nullptr;
			probe->Type = nullptr;
		}
		rad.Sequence = nullptr;
	}
	DeployProbe gunner;
	gunner.Weapon = &areaSlot;
	gunner.IsAlive = true;
	gunner.Location = CoordStruct{5 * 256 + 100, 6 * 256 + 20, 0};
	// (The fakes record slot 242.)
	Check("unload: AreaFire, its own cell targeted", unload(gunner, plain, Sequence::Ready) == 450
		&& gunner.TargetsSet == 1 && gunner.LastTargetSet == static_cast<AbstractClass *>(&world->At(5, 6)));
	for (DeployProbe * probe : {&thunk, &soldier, &desolator, &gunner}) {
		probe->Owner = nullptr;
		probe->Type = nullptr;
	}
	deso.Sequence = nullptr;
}

// FootClass::ProceedToNextPlanningWaypoint (0x4DE580): the waypoint after
// WaypointIndex on the current player's path is clicked (ClickWaypoint,
// 0x4DC8C0, separately verified: a null waypoint forgets the path, the
// index and WaypointCell).
void TestProceedToNextPlanningWaypoint()
{
	HouseClass player;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	WaypointPathClass path(12); // no slot: nobody's
	WaypointClass point;
	point.X = 0x280;
	point.Y = 0x280;
	point.Unknown_08 = 0;
	path.Waypoints.AddItem(point);
	path.CurrentWaypointIndex = -1;

	IdleProbe off;
	off.WaypointCell = CellStruct(4, 4);
	off.ProceedToNextPlanningWaypoint();
	Check("planning: no path, nothing", off.WaypointCell == CellStruct(4, 4) && off.PlanningPathIdx == -1);

	if constexpr (Fixes::Enabled) {
		// FIX FootNextNoPath: the executable reads through the missing path.
		IdleProbe missing;
		missing.WaypointCell = CellStruct(4, 4);
		missing.PlanningPathIdx = 2;
		missing.ProceedToNextPlanningWaypoint();
		Check("planning: a missing path, nothing", missing.WaypointCell == CellStruct(4, 4) && missing.PlanningPathIdx == 2);
	}

	// The last waypoint: none after it, so the click forgets the path.
	player.PlanningPaths[2] = &path;
	IdleProbe follower;
	follower.WaypointCell = CellStruct(4, 4);
	follower.PlanningPathIdx = 2;
	follower.WaypointIndex = 0;
	follower.ProceedToNextPlanningWaypoint();
	Check("planning: past the end, clicked and forgotten", follower.PlanningPathIdx == -1 && follower.WaypointIndex == 0
		&& follower.WaypointCell == CellStruct(0, 0));
	player.PlanningPaths[2] = nullptr;
	HouseClass::CurrentPlayer = oldPlayer;
}

// The jump thunks FootClass::IsInAir (0x4DE620, to ObjectClass's
// 0x5F6B90) and InfantryClass::GetImage (0x5216C0, to FootClass's
// 0x4DED70): each answers as its target does.
void TestThunks()
{
	// (The fakes answer slot 114, GetHeight, with their Height.)
	FakeInfantry soldier;
	soldier.IsOnMap = false;
	soldier.Height = 2000;
	bool const offMap = soldier.FootClass::IsInAir();
	soldier.IsOnMap = true;
	bool const high = soldier.FootClass::IsInAir();
	bool const highBase = soldier.ObjectClass::IsInAir();
	soldier.Height = 0;
	bool const low = soldier.FootClass::IsInAir();
	soldier.IsOnMap = false;
	Check("thunk: IsInAir as ObjectClass's", !offMap && high && highBase && !low);

	// (The current player's own soldier: no disguise is looked at.)
	HouseClass house;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	InfantryTypeClass type("W16LIMG");
	soldier.Type = &type;
	soldier.Owner = &house;
	Check("thunk: GetImage as FootClass's", soldier.InfantryClass::GetImage() == soldier.FootClass::GetImage());
	soldier.Type = nullptr;
	soldier.Owner = nullptr;
	HouseClass::CurrentPlayer = oldPlayer;
}

} // namespace

int main()
{
	world = new W10a::World();
	TestAircraftSaveLoad();
	TestLocomotorRoundTrip();
	TestInfantrySaveLoad();
	TestFootPointerExpired();
	TestOccupierKeepsDestination();
	TestFootCrc();
	TestBuildingSaveLoad();
	TestBuildingPointerExpired();
	TestLightSourceSaveLoad();
	TestBuildingDiscoveredBy();
	TestFootEnterIdleMode();
	TestInfantryEnterIdleMode();
	TestInfantryMissionUnload();
	TestProceedToNextPlanningWaypoint();
	TestThunks();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w16l_footsave: all passed\n");
	return 0;
}
