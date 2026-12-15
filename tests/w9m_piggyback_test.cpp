// The three piggy-back locomotors of wave 9b: DropPodLocomotionClass,
// TeleportLocomotionClass and WalkLocomotionClass. Expected values worked
// out by hand from the pseudocode and the disassembly.
//
// DropPod:
// VERIFIES 0x4B5AB0 (constructor)
// VERIFIES 0x4B5B00 (destructor)
// VERIFIES 0x4B66F0 (deleting destructor)
// VERIFIES 0x4B6470 (QueryInterface)
// VERIFIES 0x4B6740 (the same, entered on ILocomotion)
// VERIFIES 0x4B6770 (the same, entered on IPiggyback)
// VERIFIES 0x4B66A0 (AddRef)
// VERIFIES 0x4B6750 (the same, entered on ILocomotion)
// VERIFIES 0x4B6780 (the same, entered on IPiggyback)
// VERIFIES 0x4B66B0 (Release)
// VERIFIES 0x4B6760 (the same, entered on ILocomotion)
// VERIFIES 0x4B6790 (the same, entered on IPiggyback)
// VERIFIES 0x4B6200 (GetClassID)
// VERIFIES 0x4B6240 (Load)
// VERIFIES 0x4B62C0 (Save)
// VERIFIES 0x4B66E0 (Size)
// VERIFIES 0x4B5B30 (Is_Moving)
// VERIFIES 0x4B5B40 (Destination)
// VERIFIES 0x4B63A0 (Stop_Moving)
// VERIFIES 0x4B64D0 (In_Which_Layer)
// VERIFIES 0x4B65F0 (Drawing_Code)
// VERIFIES 0x4B63B0 (Begin_Piggyback)
// VERIFIES 0x4B6400 (End_Piggyback)
// VERIFIES 0x4B6440 (Is_Ok_To_End)
// VERIFIES 0x4B64E0 (Piggyback_CLSID)
// VERIFIES 0x4B66C0 (Is_Piggybacking)
// Teleport:
// VERIFIES 0x718000 (constructor)
// VERIFIES 0x71A130 (deleting destructor)
// VERIFIES 0x719E30 (QueryInterface)
// VERIFIES 0x71A160 (the same, entered on ILocomotion)
// VERIFIES 0x71A190 (the same, entered on IPiggyback)
// VERIFIES 0x71A0E0 (AddRef)
// VERIFIES 0x71A170 (the same, entered on ILocomotion)
// VERIFIES 0x71A1A0 (the same, entered on IPiggyback)
// VERIFIES 0x71A0F0 (Release)
// VERIFIES 0x71A180 (the same, entered on ILocomotion)
// VERIFIES 0x71A1B0 (the same, entered on IPiggyback)
// VERIFIES 0x719C60 (GetClassID)
// VERIFIES 0x719CA0 (Load)
// VERIFIES 0x719D40 (Save)
// VERIFIES 0x71A120 (Size)
// VERIFIES 0x718090 (IsStill)
// VERIFIES 0x718080 (Is_Moving)
// VERIFIES 0x7180A0 (Destination)
// VERIFIES 0x718230 (Stop_Moving)
// VERIFIES 0x7192C0 (Do_Turn)
// VERIFIES 0x719E20 (In_Which_Layer)
// VERIFIES 0x71A090 (Mark_All_Occupation_Bits)
// VERIFIES 0x719E90 (Begin_Piggyback)
// VERIFIES 0x719EE0 (End_Piggyback)
// VERIFIES 0x719F30 (Is_Ok_To_End)
// VERIFIES 0x719F80 (Piggyback_CLSID)
// VERIFIES 0x71A100 (Is_Piggybacking)
// Walk:
// VERIFIES 0x75AA90 (constructor)
// VERIFIES 0x75AB00 (destructor)
// VERIFIES 0x75CBE0 (deleting destructor)
// VERIFIES 0x75C7F0 (QueryInterface)
// VERIFIES 0x75CC30 (the same, entered on ILocomotion)
// VERIFIES 0x75CC60 (the same, entered on IPiggyback)
// VERIFIES 0x75CB80 (AddRef)
// VERIFIES 0x75CC40 (the same, entered on ILocomotion)
// VERIFIES 0x75CC70 (the same, entered on IPiggyback)
// VERIFIES 0x75CB90 (Release)
// VERIFIES 0x75CC50 (the same, entered on ILocomotion)
// VERIFIES 0x75CC80 (the same, entered on IPiggyback)
// VERIFIES 0x75C640 (GetClassID)
// VERIFIES 0x75C680 (Load)
// VERIFIES 0x75C700 (Save)
// VERIFIES 0x75CBD0 (Size)
// VERIFIES 0x75AB30 (Is_Moving)
// VERIFIES 0x75ABA0 (Destination)
// VERIFIES 0x75AC00 (Head_To_Coord)
// VERIFIES 0x75ADA0 (Stop_Moving)
// VERIFIES 0x75AE00 (Do_Turn)
// VERIFIES 0x75C7E0 (In_Which_Layer)
// VERIFIES 0x75AB40 (Is_Moving_Now)
// VERIFIES 0x75CA30 (Mark_All_Occupation_Bits)
// VERIFIES 0x75CB20 (Is_Really_Moving_Now)
// VERIFIES 0x75CBC0 (Stop_Movement_Animation)
// VERIFIES 0x75CB30 (Limbo)
// VERIFIES 0x75C850 (Begin_Piggyback)
// VERIFIES 0x75C8A0 (End_Piggyback)
// VERIFIES 0x75C8E0 (Is_Ok_To_End)
// VERIFIES 0x75C920 (Piggyback_CLSID)
// VERIFIES 0x75CBA0 (Is_Piggybacking)
#include "fakes.h"

#include "game/globals.h"
#include "library/library.h"
#include "locomotion/droppodlocomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(long result, unsigned expected)
{
	return static_cast<unsigned>(static_cast<int>(result)) == expected;
}

bool SameCoord(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

// A stream over a byte vector.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		Sizes.push_back(count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::vector<unsigned long> Sizes;
	std::size_t Position = 0;
};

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

// What the three classes share: the interfaces, the class id, the
// piggy-back holder, Save and Load.
template<class Loco>
void Shared(char const * name, unsigned firstWord, int size)
{
	char what[160];
	auto const check = [&](char const * part, bool ok) {
		std::snprintf(what, sizeof what, "%s: %s", name, part);
		Check(what, ok);
	};
	ClearSwizzles();

	Loco loco;
	check("a new locomotor: no owner, powered, nothing underneath", loco.Owner == nullptr && loco.LinkedTo == nullptr
		&& loco.Powered && loco.RefCount == 0 && loco.Piggybackee == nullptr && !loco.Is_Piggybacking());
	check("its size", loco.Size() == size);
	loco.RefCount = 10;

	// The interfaces.
	void * out = &loco;
	check("IPiggyback is answered with a reference", Is(loco.QueryInterface(LocomotionClass::IID_IPiggyback, &out), 0)
		&& out == static_cast<IPiggyback *>(&loco) && loco.RefCount == 11);
	out = &loco;
	check("ILocomotion is the base's answer", Is(loco.QueryInterface(LocomotionClass::IID_ILocomotion, &out), 0)
		&& out == static_cast<ILocomotion *>(&loco) && loco.RefCount == 12);
	ClassID const unknown{0x12345678u, 1, 2, {1, 2, 3, 4, 5, 6, 7, 8}};
	out = &loco;
	check("an unknown interface", Is(loco.QueryInterface(unknown, &out), 0x80004002u) && out == nullptr && loco.RefCount == 12);
	check("AddRef and Release count on the base", loco.AddRef() == 13 && loco.Release() == 12 && loco.RefCount == 12);
	loco.RefCount = 10;

	// The class id.
	ClassID own{};
	check("the class id needs somewhere to go", Is(loco.GetClassID(nullptr), 0x80004003u));
	ClassID const expected{firstWord, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	check("the class id", Is(loco.GetClassID(&own), 0) && Platform_SameId(own, expected));

	// The holder.
	FakeLocomotion under;
	under.RefCount = 5;
	FakeLocomotion other;
	other.RefCount = 5;
	check("nothing to ride on", Is(loco.Begin_Piggyback(nullptr), 0x80004003u) && loco.Piggybackee == nullptr);
	check("riding: kept with a reference", Is(loco.Begin_Piggyback(&under), 0) && loco.Piggybackee == &under
		&& under.RefCount == 6 && loco.Is_Piggybacking());
	check("a second one is refused", Is(loco.Begin_Piggyback(&other), 0x80004005u) && loco.Piggybackee == &under
		&& other.RefCount == 5);
	ClassID answer{};
	ClassID below{};
	under.GetClassID(&below);
	check("the id underneath", Is(loco.Piggyback_CLSID(&answer), 0) && Platform_SameId(answer, below) && under.RefCount == 6);
	check("the id needs somewhere to go", Is(loco.Piggyback_CLSID(nullptr), 0x80004003u));
	ILocomotion * handed = nullptr;
	check("ending needs somewhere to go", Is(loco.End_Piggyback(nullptr), 0x80004003u) && loco.Piggybackee == &under);
	check("ending hands the locomotor over with its reference", Is(loco.End_Piggyback(&handed), 0) && handed == &under
		&& loco.Piggybackee == nullptr && under.RefCount == 6 && !loco.Is_Piggybacking());
	handed = nullptr;
	check("ending with nothing underneath", Is(loco.End_Piggyback(&handed), 1) && handed == nullptr);
	answer = ClassID{};
	check("its own id without one", Is(loco.Piggyback_CLSID(&answer), 0) && Platform_SameId(answer, expected)
		&& loco.RefCount == 10);

	// Save: the base's part (four bytes of id, Size() bytes of image), then
	// one byte, then the locomotor underneath (its class id and its Save).
	MemStream alone;
	check("saved alone", Is(loco.Save(&alone, 1), 0) && alone.Sizes.size() == 3 && alone.Sizes[0] == 4
		&& alone.Sizes[1] == static_cast<unsigned long>(size) && alone.Sizes[2] == 1 && alone.Bytes.back() == 0);
	check("no stream", Is(loco.Save(nullptr, 1), 0x80004003u));
	loco.Piggybackee = &under;
	MemStream riding;
	check("saved riding: a one, the id underneath, its own save", Is(loco.Save(&riding, 0), 0) && riding.Sizes.size() == 4
		&& riding.Sizes[3] == 16 && riding.Bytes[riding.Bytes.size() - 17] == 1 && under.Saves == 1);
	loco.Piggybackee = nullptr;

	// Load: what was saved alone comes back, the saved holder dropped.
	Loco loaded;
	loaded.RefCount = 2;
	FakeLocomotion stale;
	stale.RefCount = 3;
	loaded.Piggybackee = &stale;
	alone.Position = 0;
	check("loaded: nothing underneath, the stale holder dropped without a release", Is(loaded.Load(&alone), 0)
		&& loaded.Piggybackee == nullptr && stale.RefCount == 3 && loaded.RefCount == 2
		&& alone.Position == static_cast<std::size_t>(4 + size + 1));
	loaded.Owner = nullptr;
	loaded.LinkedTo = nullptr;
	ClearSwizzles();

	// Load with a walker saved underneath: made through the class
	// registry and loaded after the byte.
	Platform_ClearComClasses();
	WalkLocomotionClass walker;
	walker.RefCount = 10;
	walker.IsMoving = true;
	walker.HeadToCoord = CoordStruct{7, 8, 9};
	ClassID walkId{};
	walker.GetClassID(&walkId);
	Platform_RegisterComClass(walkId, MakeWalk);
	loco.Piggybackee = &walker;
	MemStream both;
	check("saved on a walker", Is(loco.Save(&both, 0), 0));
	loco.Piggybackee = nullptr;
	Loco top;
	top.RefCount = 2;
	walksMade = 0;
	both.Position = 0;
	long const result = top.Load(&both);
	WalkLocomotionClass * const made = static_cast<WalkLocomotionClass *>(top.Piggybackee);
	check("loaded on a walker: one made and loaded", Is(result, 0) && walksMade == 1 && made != nullptr && made != &walker
		&& made->IsMoving && SameCoord(made->HeadToCoord, CoordStruct{7, 8, 9}) && made->Piggybackee == nullptr
		&& both.Position == both.Bytes.size());
	top.Owner = nullptr;
	top.LinkedTo = nullptr;
	if (made != nullptr) {
		made->Owner = nullptr;
		made->LinkedTo = nullptr;
	}
	ClearSwizzles();
	Platform_ClearComClasses();
	// `top` releases the walker it holds when it goes.

	// The deleting destructor releases what is underneath.
	FakeLocomotion ridden;
	ridden.RefCount = 4;
	Loco * const heap = new Loco;
	heap->Piggybackee = &ridden;
	delete heap;
	check("destroyed: the locomotor underneath is released", ridden.RefCount == 3);
}

void DropPod()
{
	DropPodLocomotionClass pod;
	pod.RefCount = 10;
	Check("drop pod: inside the map, no destination", !pod.OutOfMap && SameCoord(pod.DestinationCoords, CoordStruct{0, 0, 0}));
	Check("drop pod: always moving", pod.Is_Moving());
	pod.DestinationCoords = CoordStruct{100, 200, 300};
	Check("drop pod: the destination", SameCoord(pod.Destination(), CoordStruct{100, 200, 300}));
	pod.Stop_Moving();
	Check("drop pod: stopping changes nothing", pod.Is_Moving() && SameCoord(pod.DestinationCoords, CoordStruct{100, 200, 300}));
	Check("drop pod: in the air layer", pod.In_Which_Layer() == Layer::Air);
	Check("drop pod: drawn as usual inside the map", pod.Drawing_Code() == 0);
	pod.OutOfMap = true;
	Check("drop pod: drawing code 1 outside it", pod.Drawing_Code() == 1);
	FakeLocomotion under;
	under.RefCount = 5;
	pod.Piggybackee = &under;
	Check("drop pod: never ready to end (it is always moving)", !pod.Is_Ok_To_End());
	pod.Piggybackee = nullptr;
	Check("drop pod: nor without a locomotor underneath", !pod.Is_Ok_To_End());

	// The fields travel through Save and Load.
	ClearSwizzles();
	MemStream stream;
	pod.Save(&stream, 0);
	DropPodLocomotionClass back;
	back.RefCount = 1;
	Check("drop pod: loaded with its fields", Is(back.Load(&stream), 0) && back.OutOfMap
		&& SameCoord(back.DestinationCoords, CoordStruct{100, 200, 300}));
	ClearSwizzles();
}

void Teleport()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	TeleportLocomotionClass loco;
	loco.RefCount = 10;
	Check("teleport: a new one is at rest, its timer stamped now", SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0})
		&& SameCoord(loco.LastCoords, CoordStruct{0, 0, 0}) && !loco.Moving && !loco.unknown_bool_35 && !loco.unknown_bool_36
		&& loco.State == 0 && loco.Timer.StartTime == 500 && loco.Timer.TimeLeft == 0);
	Check("teleport: on the ground", loco.In_Which_Layer() == Layer::Ground);

	FakeFoot foot;
	foot.Location = CoordStruct{1000, 2000, 30};
	loco.LinkedTo = &foot;
	Check("teleport: still, heading nowhere but where it is", !loco.Is_Moving() && loco.IsStill()
		&& SameCoord(loco.Destination(), CoordStruct{1000, 2000, 30}));
	loco.Moving = true;
	loco.MovingDestination = CoordStruct{5, 6, 7};
	Check("teleport: moving, its destination", loco.Is_Moving() && !loco.IsStill() && SameCoord(loco.Destination(), CoordStruct{5, 6, 7}));
	loco.Moving = true;
	loco.unknown_bool_36 = true;
	loco.unknown_bool_35 = true;
	loco.Stop_Moving();
	Check("teleport: stopped", !loco.Moving && !loco.unknown_bool_36 && loco.unknown_bool_35
		&& SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0}));
	loco.unknown_bool_35 = false;

	// Do_Turn sets where the body should turn to, not where it looks.
	// (A turn rate, so that the body does not get there at once.)
	foot.PrimaryFacing.ROT.Raw = 0x100;
	DirStruct const before = foot.PrimaryFacing.Current();
	loco.Do_Turn(DirStruct{0x6000, 0});
	Check("teleport: the body is told to turn", foot.PrimaryFacing.DesiredFacing.Raw == 0x6000
		&& foot.PrimaryFacing.Current().Raw == before.Raw);

	// Marking up clears the occupation bits where it is.
	foot.Unmarks = 0;
	loco.Mark_All_Occupation_Bits(MarkType::Down);
	Check("teleport: marking down does nothing", foot.Unmarks == 0);
	loco.Mark_All_Occupation_Bits(MarkType::Up);
	Check("teleport: marking up gives back the bits where the object is", foot.Unmarks == 1
		&& SameCoord(foot.LastUnmarked, CoordStruct{1000, 2000, 30}));

	// Is_Ok_To_End.
	FakeLocomotion under;
	under.RefCount = 5;
	Check("teleport: not without a locomotor underneath", !loco.Is_Ok_To_End());
	loco.Piggybackee = &under;
	Check("teleport: at rest on a locomotor it may end", loco.Is_Ok_To_End());
	loco.Moving = true;
	Check("teleport: not while moving", !loco.Is_Ok_To_End());
	loco.Moving = false;
	loco.unknown_bool_35 = true;
	Check("teleport: not while the flag at +0x35 is set", !loco.Is_Ok_To_End());
	loco.unknown_bool_35 = false;
	foot.IsImmobilized = true;
	Check("teleport: not while the object is immobilized", !loco.Is_Ok_To_End());
	foot.IsImmobilized = false;
	loco.State = 3;
	Check("teleport: not in another state", !loco.Is_Ok_To_End());
	loco.State = 0;
	foot.IsAttackedByLocomotor = true;
	Check("teleport: not while the object is held", !loco.Is_Ok_To_End());
	foot.IsAttackedByLocomotor = false;

	// End_Piggyback lets the object go.
	FakeTechno holder;
	HouseClass * const house = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1234));
	foot.BeingManipulatedBy = &holder;
	foot.ChronoWarpedByHouse = house;
	ILocomotion * handed = nullptr;
	Check("teleport: ending clears who holds the object", Is(loco.End_Piggyback(&handed), 0) && handed == &under
		&& foot.BeingManipulatedBy == nullptr && foot.ChronoWarpedByHouse == nullptr);
	foot.BeingManipulatedBy = &holder;
	Check("teleport: also with nothing underneath", Is(loco.End_Piggyback(&handed), 1) && foot.BeingManipulatedBy == nullptr);
	loco.LinkedTo = nullptr;
	foot.BeingManipulatedBy = &holder;
	Check("teleport: no object: only the holder is looked at", Is(loco.End_Piggyback(&handed), 1) && foot.BeingManipulatedBy == &holder);
	foot.BeingManipulatedBy = nullptr;

	// LIBRARY Delta4 (Phobos 0.4): the locomotor handed back is powered
	// on, not for a deactivated object.
	loco.LinkedTo = &foot;
	under.Powered = false;
	loco.Piggybackee = &under;
	Check("teleport: handed back as it was", Is(loco.End_Piggyback(&handed), 0) && handed == &under && !under.Powered);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	foot.Deactivated = true;
	loco.Piggybackee = &under;
	Check("delta4: a deactivated object's left off", Is(loco.End_Piggyback(&handed), 0) && !under.Powered);
	foot.Deactivated = false;
	loco.Piggybackee = &under;
	Check("delta4: handed back powered", Is(loco.End_Piggyback(&handed), 0) && under.Powered);
	Library::Clear();
	loco.LinkedTo = nullptr;

	// Load: the fields come back but the timer is made anew.
	ClearSwizzles();
	loco.MovingDestination = CoordStruct{11, 12, 13};
	loco.LastCoords = CoordStruct{21, 22, 23};
	loco.Moving = true;
	loco.unknown_bool_36 = true;
	loco.State = 4;
	loco.Timer.StartTime = 123;
	loco.Timer.TimeLeft = 45;
	MemStream stream;
	loco.Save(&stream, 0);
	Unsorted::CurrentFrame = 900;
	TeleportLocomotionClass back;
	back.RefCount = 1;
	Check("teleport: loaded with its fields", Is(back.Load(&stream), 0) && SameCoord(back.MovingDestination, CoordStruct{11, 12, 13})
		&& SameCoord(back.LastCoords, CoordStruct{21, 22, 23}) && back.Moving && back.unknown_bool_36 && back.State == 4);
	Check("teleport: the saved countdown is lost", back.Timer.StartTime == 900 && back.Timer.TimeLeft == 0);
	ClearSwizzles();

	// LIBRARY Delta4 (Phobos 0.4): the countdown kept.
	MemStream kept;
	loco.Save(&kept, 0);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	TeleportLocomotionClass again;
	again.RefCount = 1;
	Check("delta4: loaded with the saved countdown", Is(again.Load(&kept), 0) && again.State == 4
		&& again.Timer.StartTime == 123 && again.Timer.TimeLeft == 45);
	Library::Clear();
	ClearSwizzles();
	Unsorted::CurrentFrame = savedFrame;
}

// A foot that counts the calls of its slot 339.
class Walker : public FakeFoot
{
public:
	void vt_entry_54C() override { ++Stopped; }
	int Stopped = 0;
};

void Walk()
{
	WalkLocomotionClass loco;
	loco.RefCount = 10;
	Check("walk: a new one is at rest", SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0})
		&& SameCoord(loco.HeadToCoord, CoordStruct{0, 0, 0}) && !loco.IsMoving && !loco.InProcessing && !loco.IsReallyMoving);
	Check("walk: on the ground", loco.In_Which_Layer() == Layer::Ground);

	Walker foot;
	foot.Location = CoordStruct{1000, 2000, 30};
	loco.LinkedTo = &foot;
	Check("walk: at rest: no destination, heading where it is", !loco.Is_Moving()
		&& SameCoord(loco.Destination(), CoordStruct{0, 0, 0}) && SameCoord(loco.Head_To_Coord(), CoordStruct{1000, 2000, 30}));
	loco.IsMoving = true;
	loco.MovingDestination = CoordStruct{5, 6, 7};
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	Check("walk: moving: its destination and the cell headed for", loco.Is_Moving()
		&& SameCoord(loco.Destination(), CoordStruct{5, 6, 7}) && SameCoord(loco.Head_To_Coord(), CoordStruct{1, 2, 3}));

	// Is_Moving_Now: moving, with speed, toward a cell.
	foot.SpeedPercentage = 0.5;
	Check("walk: moving now", loco.Is_Moving_Now());
	foot.SpeedPercentage = 0.0;
	Check("walk: not without speed", !loco.Is_Moving_Now());
	foot.SpeedPercentage = 0.5;
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	Check("walk: not without a cell headed for", !loco.Is_Moving_Now());
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	loco.IsMoving = false;
	Check("walk: not at rest", !loco.Is_Moving_Now());
	loco.IsMoving = true;

	// Stop_Moving: on the way to a cell only the destination goes.
	loco.IsReallyMoving = true;
	loco.Stop_Moving();
	Check("walk: stopping on the way keeps walking to the cell", SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0})
		&& loco.IsMoving && loco.IsReallyMoving && foot.Stopped == 0);
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	loco.MovingDestination = CoordStruct{5, 6, 7};
	loco.Stop_Moving();
	Check("walk: stopping with no cell headed for comes to rest and tells the object", !loco.IsMoving && !loco.IsReallyMoving
		&& foot.Stopped == 1 && SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0}));

	Check("walk: the movement animation flag", !loco.Is_Really_Moving_Now());
	loco.IsReallyMoving = true;
	Check("walk: set", loco.Is_Really_Moving_Now());
	loco.Stop_Movement_Animation();
	Check("walk: stopped", !loco.IsReallyMoving && !loco.Is_Really_Moving_Now());

	// Do_Turn turns the body at once.
	loco.Do_Turn(DirStruct{0x2000, 0});
	Check("walk: the body looks there at once", foot.PrimaryFacing.Current().Raw == 0x2000);

	// Limbo forgets both coordinates and nothing else.
	loco.MovingDestination = CoordStruct{5, 6, 7};
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	loco.IsMoving = true;
	loco.Limbo();
	Check("walk: limbo forgets the destination and the cell", SameCoord(loco.MovingDestination, CoordStruct{0, 0, 0})
		&& SameCoord(loco.HeadToCoord, CoordStruct{0, 0, 0}) && loco.IsMoving);
	loco.IsMoving = false;

	// Marking up clears the occupation bits at the cell headed for.
	loco.HeadToCoord = CoordStruct{300, 400, 0};
	foot.Unmarks = 0;
	loco.Mark_All_Occupation_Bits(MarkType::Change);
	Check("walk: another mark does nothing", foot.Unmarks == 0);
	loco.Mark_All_Occupation_Bits(MarkType::Up);
	Check("walk: marking up gives back the bits at the cell headed for", foot.Unmarks == 1
		&& SameCoord(foot.LastUnmarked, CoordStruct{300, 400, 0}));
	loco.HeadToCoord = CoordStruct{0, 0, 0};

	// Is_Ok_To_End.
	FakeLocomotion under;
	under.RefCount = 5;
	Check("walk: not without a locomotor underneath", !loco.Is_Ok_To_End());
	loco.Piggybackee = &under;
	Check("walk: at rest on a locomotor it may end", loco.Is_Ok_To_End());
	loco.IsMoving = true;
	Check("walk: not while moving", !loco.Is_Ok_To_End());
	loco.IsMoving = false;
	loco.InProcessing = true;
	Check("walk: not in the middle of its step", !loco.Is_Ok_To_End());
	loco.InProcessing = false;
	foot.IsAttackedByLocomotor = true;
	Check("walk: not while the object is held", !loco.Is_Ok_To_End());
	foot.IsAttackedByLocomotor = false;
	loco.Piggybackee = nullptr;

	// The fields travel through Save and Load.
	ClearSwizzles();
	loco.LinkedTo = nullptr;
	loco.MovingDestination = CoordStruct{11, 12, 13};
	loco.HeadToCoord = CoordStruct{21, 22, 23};
	loco.IsMoving = true;
	loco.IsReallyMoving = true;
	MemStream stream;
	loco.Save(&stream, 0);
	WalkLocomotionClass back;
	back.RefCount = 1;
	Check("walk: loaded with its fields", Is(back.Load(&stream), 0) && SameCoord(back.MovingDestination, CoordStruct{11, 12, 13})
		&& SameCoord(back.HeadToCoord, CoordStruct{21, 22, 23}) && back.IsMoving && back.IsReallyMoving && !back.InProcessing);
	ClearSwizzles();
}

} // namespace

int main()
{
	Shared<DropPodLocomotionClass>("drop pod", 0x4A582745u, 0x30);
	Shared<TeleportLocomotionClass>("teleport", 0x4A582747u, 0x4C);
	Shared<WalkLocomotionClass>("walk", 0x4A582744u, 0x3C);
	DropPod();
	Teleport();
	Walk();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
