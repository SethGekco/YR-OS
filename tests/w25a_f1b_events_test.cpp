// Two event functions without a caller (wave 25a, fork 1 second batch):
// EventClass::Redirect_MegaMission, the first MegaMission order of a range
// of MegaMissionList given by an object sent elsewhere, and
// EventClass::Print_Late, the late event's report to the compiled-out log
// (which leaves everything as it was). Expected values by hand from the
// disassembly: the range is counted from the Head, both ends included,
// the slots wrap at the ring's end, the queue's Count is not read; RTTI then ID must
// match; the first match only gets the destination's five bytes.
// VERIFIES 0x64CD30
// VERIFIES 0x652070
#include "event/eventclass.h"
#include "game/globals.h"
#include "target/targetclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// MegaMissionList's ring: 256 slots as in the executable, 8,192 in YR OS's
// own build (library Performance UnitLimit=); the orders start 6 short of
// its end so that they wrap.
constexpr int Ring = static_cast<int>(sizeof(EventClass::MegaMissionList.Timings) / sizeof(unsigned));
constexpr int Start = Ring - 6;

decltype(EventClass::MegaMissionList) & List()
{
	return EventClass::MegaMissionList;
}

EventClass & Slot(int slot)
{
	return *reinterpret_cast<EventClass *>(List().List[slot & (Ring - 1)]);
}

// The order `index` places behind the Head (Start).
EventClass & Order(int index)
{
	return Slot(Start + index);
}

// Ten orders from slot Start (so 6 .. 9 wrap to 0 .. 3), each to the cell
// target {1000 + index, 11}; whoms 100 + index of kind 52, but 7 and 8 the
// same object (200) and 9 an ID of another kind (300 of kind 11).
void Fill()
{
	std::memset(List().List, 0, sizeof(List().List));
	List().Head = Start;
	List().Count = 10;
	List().Tail = 4;
	for (int i = 0; i < 10; ++i) {
		EventClass & order = Order(i);
		order.Type = EventType::MegaMission;
		order.MegaMission.Whom = EventTarget{100 + i, 52};
		order.MegaMission.Mission = 2;
		order.MegaMission.Destination = EventTarget{1000 + i, 11};
	}
	Order(7).MegaMission.Whom = EventTarget{200, 52};
	Order(8).MegaMission.Whom = EventTarget{200, 52};
	Order(9).MegaMission.Whom = EventTarget{300, 11};
}

TargetClass Target(int id, unsigned char kind)
{
	TargetClass target(static_cast<AbstractClass *>(nullptr));
	target.m_ID = id;
	target.m_RTTI = kind;
	return target;
}

bool GoesTo(int index, int id, unsigned char kind)
{
	EventTarget const & destination = Order(index).MegaMission.Destination;
	return destination.ID == id && destination.RTTI == kind;
}

// Every order but `except` still to its own cell.
bool OthersKept(int except)
{
	for (int i = 0; i < 10; ++i) {
		if (i != except && !GoesTo(i, 1000 + i, 11)) {
			return false;
		}
	}
	return true;
}

void TestRedirect()
{
	TargetClass const to = Target(777, 52);
	Fill();
	EventClass::Redirect_MegaMission(0, 5, Target(103, 52), &to);
	Check("redirect: the match", GoesTo(3, 777, 52) && OthersKept(3));
	// The end is counted: 0 .. 5 leaves order 6 alone, 1 .. 6 reaches it
	// (slot 0, past the wrap).
	Fill();
	EventClass::Redirect_MegaMission(0, 5, Target(106, 52), &to);
	Check("redirect: past the range", OthersKept(-1));
	EventClass::Redirect_MegaMission(1, 5, Target(106, 52), &to);
	Check("redirect: the last of the range, wrapped", GoesTo(6, 777, 52) && OthersKept(6)
		&& reinterpret_cast<EventClass *>(List().List[0])->MegaMission.Destination.ID == 777);
	// The start is counted too, and one order is a range of span 0.
	Fill();
	EventClass::Redirect_MegaMission(4, 0, Target(104, 52), &to);
	Check("redirect: span 0", GoesTo(4, 777, 52) && OthersKept(4));
	// A negative span: nothing.
	Fill();
	EventClass::Redirect_MegaMission(4, -1, Target(104, 52), &to);
	Check("redirect: negative span", OthersKept(-1));
	// The first match only.
	Fill();
	EventClass::Redirect_MegaMission(0, 9, Target(200, 52), &to);
	Check("redirect: the first match only", GoesTo(7, 777, 52) && GoesTo(8, 1008, 11));
	// The kind must match as well as the ID.
	Fill();
	EventClass::Redirect_MegaMission(0, 9, Target(300, 52), &to);
	Check("redirect: another kind", OthersKept(-1));
	EventClass::Redirect_MegaMission(0, 9, Target(300, 11), &to);
	Check("redirect: the kind and the ID", GoesTo(9, 777, 52) && OthersKept(9));
	// The queue's Count is not read: an order past it is found.
	Fill();
	List().Count = 1;
	EventClass::Redirect_MegaMission(0, 9, Target(105, 52), &to);
	Check("redirect: Count not read", GoesTo(5, 777, 52) && OthersKept(5));
	// The destination's five bytes as they are.
	Fill();
	TargetClass const odd = Target(-1, 0);
	EventClass::Redirect_MegaMission(2, 2, Target(102, 52), &odd);
	Check("redirect: the bytes copied", GoesTo(2, -1, 0) && OthersKept(2));
	// The rest of the order is not touched.
	Check("redirect: mission and whom kept", Order(2).MegaMission.Mission == 2 && Order(2).MegaMission.Whom.ID == 102
		&& Order(2).Type == EventType::MegaMission);
	// The start counted from the Head: another Head moves the range.
	Fill();
	List().Head = Start + 1;
	EventClass::Redirect_MegaMission(0, 0, Target(100, 52), &to);
	Check("redirect: from the Head", OthersKept(-1));
	EventClass::Redirect_MegaMission(0, 0, Target(101, 52), &to);
	Check("redirect: the Head's order", GoesTo(1, 777, 52) && OthersKept(1));
	std::memset(List().List, 0, sizeof(List().List));
	List().Head = 0;
	List().Tail = 0;
	List().Count = 0;
}

void TestPrintLate()
{
	alignas(EventClass) unsigned char bytes[sizeof(EventClass)];
	std::memset(bytes, 0x5A, sizeof bytes);
	EventClass & event = *reinterpret_cast<EventClass *>(bytes);
	event.Type = static_cast<EventType>(200); // past the 47 names
	unsigned char copy[sizeof bytes];
	std::memcpy(copy, bytes, sizeof bytes);
	int const maxAhead = Game::Network::MaxAhead;
	int const frame = Unsorted::CurrentFrame;
	int const sendRate = Game::Network::FrameSendRate;
	event.Print_Late();
	Check("late: the event untouched", std::memcmp(copy, bytes, sizeof bytes) == 0);
	Check("late: the globals untouched", Game::Network::MaxAhead == maxAhead && Unsorted::CurrentFrame == frame
		&& Game::Network::FrameSendRate == sendRate);
}

} // namespace

int main()
{
	TestRedirect();
	TestPrintLate();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
