// The host's key repeat made Windows' (Platform::CollapseHostKeyRepeat in
// Platform::Peek_Window_Message): under Wine in a nested X server a held
// key reaches the game as a release and a press with the same time, 25 a
// second; the pump hands the press on as a repeat (bit 30) and drops the
// release, so InputManagerClass::Message_Handler (0x54F790) sees one press
// and one release, as on Windows. The planning mode key (Z) acts on both:
// without this, holding it left the mode and entered it again each time.
#include "platform/window.h"
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <deque>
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

// The thread's queue: the first message in [first, last] (both 0: any),
// taken off when `remove` says so, as PeekMessageA does.
std::deque<Platform::Message> queue;
int peeks = 0;

int Peek(Platform::Message * message, void *, unsigned first, unsigned last, unsigned remove)
{
	++peeks;
	for (auto at = queue.begin(); at != queue.end(); ++at) {
		if ((first == 0 && last == 0) || (at->Id >= first && at->Id <= last)) {
			*message = *at;
			if ((remove & 1) != 0) {
				queue.erase(at);
			}
			return 1;
		}
	}
	return 0;
}

void * const window = reinterpret_cast<void *>(0xFFF0);

Platform::Message Key(unsigned id, unsigned key, unsigned time)
{
	Platform::Message message;
	message.Window = window;
	message.Id = id;
	message.WParam = key;
	message.LParam = id == 0x101 || id == 0x105 ? static_cast<std::intptr_t>(0xC0000001u) : 1;
	message.Time = time;
	return message;
}

std::vector<Platform::Message> Drain()
{
	std::vector<Platform::Message> got;
	Platform::Message message;
	while (Platform::Peek_Window_Message(&message, nullptr, 0, 0, 1) != 0) {
		got.push_back(message);
	}
	return got;
}

bool Repeat(Platform::Message const & message)
{
	return (static_cast<unsigned>(message.LParam) & 0x40000000u) != 0;
}

// Z held from 100 to 900 under Xephyr: the first press, two of the outer
// server's repeats, the release.
void Held_Z()
{
	queue = {Key(0x100, 0x5A, 100), Key(0x101, 0x5A, 760), Key(0x100, 0x5A, 760), Key(0x101, 0x5A, 800),
		Key(0x100, 0x5A, 800), Key(0x101, 0x5A, 900)};
}

// What the game's input queue holds after the messages, as the main loop
// reads it (Get: 0x5A pressed, 0x85A released).
std::vector<unsigned> Keys(std::vector<Platform::Message> const & messages)
{
	InputManagerClass input;
	for (auto const & message : messages) {
		input.Message_Handler(message.Window, message.Id, static_cast<unsigned>(message.WParam),
			static_cast<long>(message.LParam));
	}
	std::vector<unsigned> keys;
	for (int at = input.field_314; at != input.field_318; at = (at + 1) % 256) {
		keys.push_back(input.Keycodes_w[at]);
	}
	return keys;
}

void TestHeld()
{
	Held_Z();
	std::vector<Platform::Message> const got = Drain();
	Check("held: press, two repeats, release", got.size() == 4 && got[0].Id == 0x100 && got[1].Id == 0x100
		&& got[2].Id == 0x100 && got[3].Id == 0x101);
	Check("held: the first press is no repeat, the others are", got.size() == 4 && !Repeat(got[0]) && Repeat(got[1])
		&& Repeat(got[2]) && got[1].Time == 760 && got[2].Time == 800);
	Check("held: the rest of lParam kept", got.size() == 4 && (static_cast<unsigned>(got[1].LParam) & 0xFFFF) == 1);
	Check("held: the release at the end", got.size() == 4 && got[3].Time == 900);
	Check("held: the game sees one press and one release", Keys(got) == std::vector<unsigned>{0x5A, 0x85A});
}

void TestOff()
{
	// Without it (a test's choice): the pairs reach the game, which
	// leaves and enters the planning mode at each.
	Platform::CollapseHostKeyRepeat = false;
	Held_Z();
	std::vector<Platform::Message> const got = Drain();
	Check("off: all six handed on", got.size() == 6);
	Check("off: the game flickers", Keys(got) == std::vector<unsigned>{0x5A, 0x85A, 0x5A, 0x85A, 0x5A, 0x85A});
	Platform::CollapseHostKeyRepeat = true;
}

void TestNotRepeats()
{
	// Another key pressed at the release's time.
	queue = {Key(0x101, 0x41, 50), Key(0x100, 0x42, 50)};
	std::vector<Platform::Message> got = Drain();
	Check("another key: both handed on", got.size() == 2 && got[0].Id == 0x101 && got[1].Id == 0x100 && !Repeat(got[1]));
	// The same key pressed again a millisecond later: a real press.
	queue = {Key(0x101, 0x41, 50), Key(0x100, 0x41, 51)};
	got = Drain();
	Check("later press: both handed on", got.size() == 2 && got[0].Id == 0x101 && !Repeat(got[1]));
	// A press before the release, then the release: kept as they are.
	queue = {Key(0x100, 0x41, 60), Key(0x101, 0x41, 60)};
	got = Drain();
	Check("press then release: both handed on", got.size() == 2 && got[0].Id == 0x100 && got[1].Id == 0x101
		&& !Repeat(got[0]));
	// A release alone.
	queue = {Key(0x101, 0x41, 70)};
	got = Drain();
	Check("release alone", got.size() == 1 && got[0].Id == 0x101);
	// A system key release before a plain press of the same key.
	queue = {Key(0x105, 0x41, 80), Key(0x100, 0x41, 80)};
	got = Drain();
	Check("syskeyup before keydown: both", got.size() == 2 && got[0].Id == 0x105 && !Repeat(got[1]));
}

void TestSystemKeys()
{
	// Alt held with a key: WM_SYSKEYUP, WM_SYSKEYDOWN pairs.
	queue = {Key(0x104, 0x5A, 10), Key(0x105, 0x5A, 20), Key(0x104, 0x5A, 20), Key(0x105, 0x5A, 30)};
	std::vector<Platform::Message> const got = Drain();
	Check("system keys: press, repeat, release", got.size() == 3 && got[0].Id == 0x104 && !Repeat(got[0])
		&& got[1].Id == 0x104 && Repeat(got[1]) && got[2].Id == 0x105);
}

void TestBetween()
{
	// A mouse move between the release and the press: still the repeat;
	// the move keeps its place.
	Platform::Message move;
	move.Window = window;
	move.Id = 0x200;
	move.Time = 40;
	queue = {Key(0x100, 0x5A, 10), Key(0x101, 0x5A, 40), move, Key(0x100, 0x5A, 40)};
	std::vector<Platform::Message> const got = Drain();
	Check("between: press, move, repeat", got.size() == 3 && got[0].Id == 0x100 && got[1].Id == 0x200
		&& got[2].Id == 0x100 && Repeat(got[2]));
}

void TestLook()
{
	// Looking (no PM_REMOVE) at a collapsed release: the release is taken
	// off, the press shown as a repeat and still queued; taking it keeps
	// the mark.
	queue = {Key(0x101, 0x5A, 40), Key(0x100, 0x5A, 40)};
	Platform::Message message;
	Check("look: the press", Platform::Peek_Window_Message(&message, nullptr, 0, 0, 0) == 1 && message.Id == 0x100
		&& Repeat(message));
	Check("look: the press stays", queue.size() == 1 && queue[0].Id == 0x100);
	Check("take: the press, a repeat", Platform::Peek_Window_Message(&message, nullptr, 0, 0, 1) == 1
		&& message.Id == 0x100 && Repeat(message) && queue.empty());
	// The mark goes with the press it was for: the key pressed again at
	// the same time stamp later (no release before it) is not marked.
	queue = {Key(0x100, 0x5A, 40)};
	Check("take: marked once", Platform::Peek_Window_Message(&message, nullptr, 0, 0, 1) == 1 && !Repeat(message));
	// A range without key messages never looks for a press.
	queue = {Key(0x101, 0x5A, 50), Key(0x100, 0x5A, 50)};
	int const before = peeks;
	Check("range: none", Platform::Peek_Window_Message(&message, nullptr, 0x200, 0x20E, 1) == 0 && peeks == before + 1);
	queue.clear();
}

} // namespace

int main()
{
	Platform::PeekWindowMessageHandler = Peek;
	TestHeld();
	TestOff();
	TestNotRepeats();
	TestSystemKeys();
	TestBetween();
	TestLook();
	Platform::PeekWindowMessageHandler = nullptr;
	if (failures == 0) {
		std::printf("hostkeyrepeat: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
