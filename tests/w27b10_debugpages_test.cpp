// The debug pages' functions no caller reaches and the window's procedure
// (wave 27b, batch 10; game/debugpages.h). Expected values by hand from the
// disassembly; the procedure's key table read from the executable's image
// (the byte table at 0x5BCB10 for the keys 0x2C .. 0x77 into the 17 cases
// at 0x5BCACC) and its three names (0x82D00C "TestEnvelopeFShift",
// 0x82D000 "TestEffect", 0x82CFF4 "intro.wav").
// - Request (0x5BC370): without Parent only Shown set; otherwise, when
//   Enabled, the window made when there is none (0x5BC530), Visible set,
//   ShowWindow (Window, SW_SHOWNORMAL), SetFocus (Parent); Shown is left.
// - Wanted (0x5BC420): Visible or Shown, as 1 or 0.
// - Current (0x5BC440): CurrentPage.
// - Select (0x5BC460, ECX = index): CurrentPage = Pages[index]; every cell
//   a space of colour 0, Changed set, the page repainted (0x5BD490 with 0,
//   0, 80, 25), then repainted again.
// - Dialog_Proc (0x5BC6E0): WM_PAINT InvalidateRect (window, null, 1),
//   BeginPaint, the current page repainted when there is one and the
//   window is Visible, EndPaint, 1; WM_COMMAND Shown cleared and, with a
//   window, Visible cleared and the window hidden (SW_HIDE), 1; WM_CHAR the
//   sound handle made in place on the first key (0x405BE0 on 0xABF198),
//   then the keys: '1' .. '4' the priority 0 .. 3; Q, W, E VoxClass::
//   PlayIndex (NextAnnouncement, 1, 0 or 2, the priority) and O (.., -1,
//   -1), NextAnnouncement first back to 0 above 16 or at the count, then
//   counted on; L the handle's sound ended (0x405FD0) when it has one
//   (0x406130), else VocClass::PlayGlobal (FindIndex "TestEnvelopeFShift",
//   0x2000, 1.0, the handle); T PlayGlobal (FindIndex "TestEffect",
//   0x2000, 1.0, null); '[' below five streams AudioStream::Create (the
//   device, 5000) into the next slot, played (PlayWAV "intro.wav", 1) and
//   counted, or destroyed; ']' with streams the last halted and destroyed
//   (its slot keeps the pointer); N Flag turned over; S Audio::StopAll;
//   A, M, I pages 5, 6, 7; ',' '<' the next page (after 7, 0), '.' '>' the
//   one before (before 0, 7), each made current, cleared and repainted
//   twice; any other key nothing; every key answers 0, as does any other
//   message.
// The Win32 calls go to handlers that log them; GetDC answers null, so a
// repaint is seen as one "getdc" and draws nothing. The announcements are
// seen in VoxClass's queues (VoxClass::Init, a stand-in stream, no audio
// device: nothing is played); the sounds in the handle and the event list
// (the sound system marked started, an event pool).
// VERIFIES 0x5BC370
// VERIFIES 0x5BC420
// VERIFIES 0x5BC440
// VERIFIES 0x5BC460
// VERIFIES 0x5BC6E0
#include "game/debugpages.h"

#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "file/rawfileclass.h"
#include "platform/gdi.h"
#include "platform/gdiwindow.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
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

using V = std::vector<std::string>;
V Log;

char InstanceObject;
char ParentObject;
char WindowObject;

std::string Who(void const * object)
{
	if (object == &ParentObject) {
		return "parent";
	}
	if (object == &WindowObject) {
		return "window";
	}
	return object == nullptr ? "null" : "other";
}

int GetDCs()
{
	int count = 0;
	for (std::string const & line : Log) {
		count += line == "getdc" ? 1 : 0;
	}
	return count;
}

void Install()
{
	Platform::CreateDialogParamHandler = [](void *, char const *, void *, Platform::DialogProc, std::intptr_t) -> void * {
		Log.push_back("dialog");
		return &WindowObject;
	};
	Platform::GetDCHandler = [](void *) -> void * {
		Log.push_back("getdc");
		return nullptr;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back("show " + Who(window) + " " + std::to_string(command));
		return 0;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Log.push_back("focus " + Who(window));
		return nullptr;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		Log.push_back("invalidate " + Who(window) + (rect == nullptr ? " all " : " part ") + std::to_string(erase));
		return 1;
	};
	Platform::BeginPaintHandler = [](void * window, Platform::PaintStruct *) -> void * {
		Log.push_back("begin " + Who(window));
		return nullptr;
	};
	Platform::EndPaintHandler = [](void * window, Platform::PaintStruct const *) {
		Log.push_back("end " + Who(window));
		return 1;
	};
}

// The pages made (not shown), the window as given.
void Reset(void * window, bool visible)
{
	DebugPages::Shown = false;
	DebugPages::Visible = false;
	DebugPages::Window = nullptr;
	DebugPages::Init(&InstanceObject, &ParentObject, true);
	DebugPages::Window = window;
	DebugPages::Visible = visible;
	Log.clear();
}

void Scribble(DebugPage * page)
{
	std::memset(page->Text, 'x', sizeof page->Text);
	for (int & color : page->Colors) {
		color = 1;
	}
	page->Changed = false;
}

bool Blank(DebugPage const * page)
{
	for (int i = 0; i < DebugPage::Cells; ++i) {
		if (page->Text[i] != ' ' || page->Colors[i] != 0) {
			return false;
		}
	}
	return page->Changed;
}

void TestRequest()
{
	Reset(nullptr, false);
	DebugPages::Parent = nullptr;
	DebugPages::Request();
	Check("request: no main window, only asked for", DebugPages::Shown && !DebugPages::Visible && Log.empty()
		&& DebugPages::Window == nullptr);

	Reset(&WindowObject, false);
	DebugPages::Enabled = false;
	DebugPages::Request();
	Check("request: not enabled, nothing", !DebugPages::Shown && !DebugPages::Visible && Log.empty());

	Reset(&WindowObject, false);
	DebugPages::Request();
	Check("request: shown, Shown left", DebugPages::Visible && !DebugPages::Shown
		&& Log == (V{"show window 1", "focus parent"}));

	Reset(nullptr, false);
	DebugPages::Request();
	Check("request: the window made first", Log.size() > 2 && Log.front() == "dialog"
		&& Log[Log.size() - 2] == "show window 1" && Log.back() == "focus parent"
		&& DebugPages::Window == &WindowObject && DebugPages::Visible && !DebugPages::Shown);
}

void TestWantedCurrent()
{
	DebugPages::Visible = false;
	DebugPages::Shown = false;
	Check("wanted: neither", !DebugPages::Wanted());
	DebugPages::Shown = true;
	Check("wanted: asked for", DebugPages::Wanted());
	DebugPages::Visible = true;
	Check("wanted: both", DebugPages::Wanted());
	DebugPages::Shown = false;
	Check("wanted: up", DebugPages::Wanted());
	DebugPage page{};
	DebugPages::CurrentPage = &page;
	Check("current", DebugPages::Current() == &page);
	DebugPages::CurrentPage = nullptr;
	Check("current: none", DebugPages::Current() == nullptr);
}

void TestSelect()
{
	Reset(&WindowObject, true);
	Scribble(DebugPages::Pages[3]);
	DebugPages::Select(3);
	Check("select: current, blank", DebugPages::CurrentPage == DebugPages::Pages[3] && Blank(DebugPages::Pages[3]));
	Check("select: repainted twice", GetDCs() == 2);

	Log.clear();
	DebugPages::Visible = false;
	Scribble(DebugPages::Pages[7]);
	DebugPages::Select(7);
	Check("select: hidden, blank, nothing drawn", DebugPages::CurrentPage == DebugPages::Pages[7]
		&& Blank(DebugPages::Pages[7]) && Log.empty());
	if constexpr (Fixes::Enabled) {
		DebugPages::Select(8);
		DebugPages::Select(-1);
		Check("select: outside the table, nothing (fix)", DebugPages::CurrentPage == DebugPages::Pages[7]);
		DebugPage * const kept = DebugPages::Pages[2];
		DebugPages::Pages[2] = nullptr;
		DebugPages::Select(2);
		Check("select: a page never made, only current (fix)", DebugPages::CurrentPage == nullptr);
		DebugPages::Pages[2] = kept;
	}
}

std::intptr_t Key(int key)
{
	return DebugPages::Dialog_Proc(&WindowObject, 0x102, static_cast<std::uintptr_t>(key), 0);
}

void TestPaintCommand()
{
	Reset(&WindowObject, true);
	DebugPages::CurrentPage = DebugPages::Pages[1];
	Check("paint: 1", DebugPages::Dialog_Proc(&WindowObject, 0x0F, 0, 0) == 1);
	Check("paint: the page between begin and end", Log == (V{"invalidate window all 1", "begin window", "getdc",
		"end window"}));
	Log.clear();
	DebugPages::Visible = false;
	DebugPages::Dialog_Proc(&WindowObject, 0x0F, 0, 0);
	Check("paint: hidden, not drawn", Log == (V{"invalidate window all 1", "begin window", "end window"}));
	Log.clear();
	DebugPages::Visible = true;
	DebugPages::CurrentPage = nullptr;
	DebugPages::Dialog_Proc(&WindowObject, 0x0F, 0, 0);
	Check("paint: no page, not drawn", Log == (V{"invalidate window all 1", "begin window", "end window"}));

	Log.clear();
	DebugPages::Shown = true;
	Check("command: 1", DebugPages::Dialog_Proc(&WindowObject, 0x111, 7, 0) == 1);
	Check("command: hidden", !DebugPages::Shown && !DebugPages::Visible && Log == (V{"show window 0"}));
	Log.clear();
	DebugPages::Shown = true;
	DebugPages::Visible = true;
	DebugPages::Window = nullptr;
	DebugPages::Dialog_Proc(&WindowObject, 0x111, 7, 0);
	Check("command: no window, only Shown cleared", !DebugPages::Shown && DebugPages::Visible && Log.empty());
	DebugPages::Window = &WindowObject;

	Log.clear();
	Check("other message: 0, nothing", DebugPages::Dialog_Proc(&WindowObject, 0x200, 0x41, 0) == 0 && Log.empty()
		&& DebugPages::Sound == nullptr);
}

void TestPageKeys()
{
	Reset(&WindowObject, true);
	struct Case
	{
		int Key;
		int From;
		int To;
	};
	Case const cases[] = {{'A', 0, 5}, {'a', 0, 5}, {'M', 1, 6}, {'m', 1, 6}, {'I', 2, 7}, {'i', 2, 7},
		{',', 3, 4}, {'<', 3, 4}, {',', 7, 0}, {'<', 7, 0}, {'.', 3, 2}, {'>', 3, 2}, {'.', 0, 7}, {'>', 0, 7}};
	for (Case const & c : cases) {
		DebugPages::CurrentPage = DebugPages::Pages[c.From];
		Scribble(DebugPages::Pages[c.To]);
		Log.clear();
		bool const ok = Key(c.Key) == 0 && DebugPages::CurrentPage == DebugPages::Pages[c.To]
			&& Blank(DebugPages::Pages[c.To]) && GetDCs() == 2;
		if (!ok) {
			std::printf("  key %c from %d\n", c.Key, c.From);
		}
		Check("page keys", ok);
	}
	Check("a key: the sound handle made", DebugPages::Sound != nullptr);

	// Keys outside the table, or on its default case, do nothing.
	DebugPages::CurrentPage = DebugPages::Pages[4];
	DebugPages::AnnouncementPriority = 3;
	DebugPages::Flag = 0;
	for (int key : std::initializer_list<int>{'+', '-', '/', '0', '5', ';', '=', '?', '@', 'B', 'P', 'Z', '\\', '^', '`', 'b', 'p', 'x', 'z', 0x7F,
			 0x141}) {
		Log.clear();
		bool const ok = Key(key) == 0 && Log.empty() && DebugPages::CurrentPage == DebugPages::Pages[4]
			&& DebugPages::AnnouncementPriority == 3 && DebugPages::Flag == 0;
		if (!ok) {
			std::printf("  key %#x\n", key);
		}
		Check("other keys: nothing", ok);
	}

	// The priority keys and N.
	for (int key = '1'; key <= '4'; ++key) {
		Key(key);
		Check("priority keys", DebugPages::AnnouncementPriority == key - '1');
	}
	Key('n');
	Check("key n: the flag set", DebugPages::Flag == 1);
	Key('N');
	Check("key N: the flag cleared", DebugPages::Flag == 0);
	DebugPages::Flag = 5;
	Key('N');
	Check("key N: any value to 0", DebugPages::Flag == 0);
}

VoxQueueNode const * Queued(int index)
{
	return VoxClass::FindQueued(VoxClass::Array.Items[index]);
}

void Requeue()
{
	VoxClass::ClearQueues();
}

void TestAnnouncements()
{
	for (int i = 0; i < 20; ++i) {
		char name[16];
		std::snprintf(name, sizeof name, "W27b10Vox%d", i);
		new VoxClass(name); // into VoxClass::Array
	}
	VoxClass::Init(); // the queues; no device, no stream made
	AudioStream * const standIn = new AudioStream{};
	standIn->InitNode();
	VoxClass::Stream = standIn; // PlayNext stops at the missing device

	DebugPages::AnnouncementPriority = 2;
	DebugPages::NextAnnouncement = 3;
	Key('q');
	VoxQueueNode const * node = Queued(3);
	Check("key q: queued as type 1 at the priority", node != nullptr && node->Type == 1 && node->Priority == 2
		&& DebugPages::NextAnnouncement == 4);
	Requeue();
	DebugPages::AnnouncementPriority = 1;
	Key('W');
	node = Queued(4);
	Check("key W: type 0 at the priority (reserved)", node != nullptr && node->Type == 0 && node->Priority == 1
		&& node == VoxClass::Reserved && DebugPages::NextAnnouncement == 5);
	Requeue();
	DebugPages::AnnouncementPriority = 3;
	Key('e');
	node = Queued(5);
	Check("key e: type 2 at the priority (critical)", node != nullptr && node->Type == 2 && node->Priority == 3
		&& DebugPages::NextAnnouncement == 6);
	Requeue();
	// O hands -1 and -1: the announcement's own type and priority.
	VoxClass::Array.Items[6]->Type = VoxType::Queue;
	VoxClass::Array.Items[6]->Priority = VoxPriority::Low;
	DebugPages::AnnouncementPriority = 3;
	Key('O');
	node = Queued(6);
	Check("key O: the announcement's own type and priority", node != nullptr && node->Type == 1 && node->Priority == 0
		&& DebugPages::NextAnnouncement == 7);
	Requeue();

	// 16 is kept, 17 starts again at 0; at the count too.
	DebugPages::AnnouncementPriority = 0;
	DebugPages::NextAnnouncement = 16;
	Key('Q');
	Check("16 kept", Queued(16) != nullptr && DebugPages::NextAnnouncement == 17);
	Requeue();
	Key('Q');
	Check("past 16, from 0", Queued(0) != nullptr && DebugPages::NextAnnouncement == 1);
	Requeue();
	VoxClass::Array.Count = 7;
	DebugPages::NextAnnouncement = 7;
	Key('w');
	Check("at the count, from 0", Queued(0) != nullptr && DebugPages::NextAnnouncement == 1);
	Requeue();
	DebugPages::NextAnnouncement = 6;
	Key('E');
	Check("below the count, kept", Queued(6) != nullptr && DebugPages::NextAnnouncement == 7);
	Requeue();
	DebugPages::NextAnnouncement = -3;
	Key('o');
	Check("a negative index: nothing queued, counted on", DebugPages::NextAnnouncement == -2);
	Requeue();
	VoxClass::Array.Count = 20;
	VoxClass::Stream = nullptr;
}

// A file whose deletion is logged (the stream's File, deleted by Destroy).
class FileSpy : public RawFileClass
{
public:
	explicit FileSpy(char const * tag) : RawFileClass("w27b10.spy"), Tag(tag) {}
	~FileSpy() override { Log.push_back(std::string("deleted ") + Tag); }
	char const * Tag;
};

AudioStream * Stream(char const * tag)
{
	AudioStream * const stream = new AudioStream{};
	stream->InitNode(); // alone: Destroy takes it off no list
	stream->File = new FileSpy(tag);
	return stream;
}

void TestSounds()
{
	// The sound system marked started, events made from a pool; two sounds
	// whose names differ only past "TestEnvelope", and the effect.
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	AudioEventTag::List.InitHead();
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::Pool = AudioPoolTag::Create(8, sizeof(AudioEventTag));
	VocClass::VoicesEnabled = true;
	VocClass * const envelope = new VocClass("TestEnvelope");
	VocClass * const shifted = new VocClass("TestEnvelopeFShift");
	VocClass * const effect = new VocClass("TestEffect");
	for (VocClass * voc : {envelope, shifted, effect}) {
		voc->EventClass->SamplesOK = 1;
	}

	AudioController * const sound = DebugPages::Sound;
	Key('L');
	AudioEventTag * const played = sound->Event;
	Check("key L: TestEnvelopeFShift played on the handle", played != nullptr && sound->EventType == shifted->EventClass
		&& played->Type == shifted->EventClass);
	Key('l');
	Check("key l: the handle's sound ended", sound->Event == nullptr && sound->EventType == nullptr
		&& (played->Flags & 0x60) == 0x60);

	int const before = AudioEventTag::Count;
	Key('t');
	AudioEventTag const * const last = static_cast<AudioEventTag const *>(AudioEventTag::List.Prev);
	Check("key t: TestEffect played without a handle", AudioEventTag::Count == before + 1
		&& last != &AudioEventTag::List && last->Type == effect->EventClass && last->Controller == nullptr
		&& sound->Event == nullptr);
	Key('S');
	Check("key S: every event stopped", AudioEventTag::Count == 0 || (last->Flags & 0x60) != 0);

	// '[' without a device: the slot null, nothing counted.
	DebugPages::StreamCount = 0;
	DebugPages::Streams[0] = reinterpret_cast<AudioStream *>(&InstanceObject);
	Key('[');
	Check("key [: no device, the slot null", DebugPages::Streams[0] == nullptr && DebugPages::StreamCount == 0);
	DebugPages::StreamCount = 5;
	DebugPages::Streams[0] = reinterpret_cast<AudioStream *>(&InstanceObject);
	Key('[');
	Check("key [: five streams, nothing", DebugPages::Streams[0] == reinterpret_cast<AudioStream *>(&InstanceObject)
		&& DebugPages::StreamCount == 5);

	// ']' the last one halted and destroyed; its slot keeps the pointer.
	AudioStream * const first = Stream("first");
	AudioStream * const second = Stream("second");
	DebugPages::Streams[0] = first;
	DebugPages::Streams[1] = second;
	DebugPages::StreamCount = 2;
	Log.clear();
	Key(']');
	Check("key ]: the last destroyed", DebugPages::StreamCount == 1 && DebugPages::Streams[1] == second
		&& Log == (V{"deleted second"}));
	Log.clear();
	Key(']');
	Check("key ]: then the first", DebugPages::StreamCount == 0 && DebugPages::Streams[0] == first
		&& Log == (V{"deleted first"}));
	Log.clear();
	Key(']');
	Check("key ]: none, nothing", DebugPages::StreamCount == 0 && Log.empty());
	DebugPages::Streams[0] = nullptr;
	DebugPages::Streams[1] = nullptr;
	AudioController::SystemStarted = 0;
}

} // namespace

int main()
{
	Install();
	TestRequest();
	TestWantedCurrent();
	TestSelect();
	TestPaintCommand();
	TestPageKeys();
	TestAnnouncements();
	TestSounds();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
