// The main menu's animation engine (MSEngine, wave 17b, middle range): its
// lists of animations and sounds, the dirty rectangles it keeps (merged
// when they overlap or touch, the cheapest union when all twenty are
// used), the frame it runs (the game's callback 0x48D080, real since wave
// 19a: a probe at its in-game movie question, tests/w19l_callbackprobe.h,
// that waits for the next 16 ms tick so that each frame is one pass; its
// audio service 0x406F70 is real since wave 19b), the
// redraw from the background, the copy to the screen and the pause while
// the window has no focus (the sleep shim's handler gives it back).
// Expected values by hand from the pseudocode and the disassembly.
// VERIFIES 0x5D1AA0
// VERIFIES 0x5D1B30
// VERIFIES 0x5D2700
// VERIFIES 0x5AE590
// VERIFIES 0x5D26F0
// VERIFIES 0x5D1C20
// VERIFIES 0x5D1C90
// VERIFIES 0x5D1D80
// VERIFIES 0x5D1DF0
// VERIFIES 0x5D1E50
// VERIFIES 0x5D1E70
// VERIFIES 0x5D1FD0
// VERIFIES 0x5D2260
// VERIFIES 0x5D2410
// VERIFIES 0x5D2530
// VERIFIES 0x5D25D0
// VERIFIES 0x5D26C0
// VERIFIES 0x5D5820
// VERIFIES 0x5D5850
#include "w19l_callbackprobe.h"

#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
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

void Dump()
{
	for (std::string const & line : Log) {
		std::printf("  | %s\n", line.c_str());
	}
}

std::string Text(RectangleStruct const & rect)
{
	char text[64];
	std::snprintf(text, sizeof(text), "{%d,%d,%d,%d}", rect.X, rect.Y, rect.Width, rect.Height);
	return text;
}

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// A surface of a size without pixels that logs its fills and copies.
class ProbeSurface : public Surface
{
public:
	ProbeSurface(char const * name, int width, int height) : Surface(width, height), Name(name) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Log.push_back(std::string("fill ") + Name + " " + std::to_string(color));
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool unknown1, bool unknown2) override
	{
		Log.push_back(std::string("copy ") + Name + " " + Text(*toRect) + " <- "
			+ static_cast<ProbeSurface *>(source)->Name + " " + Text(*fromRect) + " "
			+ (unknown1 ? "1" : "0") + (unknown2 ? "1" : "0"));
		return true;
	}

	char const * Name;
};

ProbeSurface hidden("hidden", 640, 480);
ProbeSurface background("background", 600, 400);
ProbeSurface screen("screen", 800, 600);

// An animation whose slots log; Update writes `Step` when told to and
// answers `Finished`; IsDone answers true from its DoneAfter-th question.
class ProbeAnim : public MSAnim
{
public:
	explicit ProbeAnim(char const * name) : Name(name) {}
	~ProbeAnim() override { Log.push_back(std::string("delete ") + Name); }
	void Pause() override { Log.push_back(std::string("pause ") + Name); }
	void Resume() override { Log.push_back(std::string("resume ") + Name); }
	bool Update(Surface *, RectangleStruct * dirty) override
	{
		Log.push_back(std::string("update ") + Name);
		if (Writes) {
			*dirty = Step;
		}
		return Finished;
	}
	void Draw(Surface * surface, RectangleStruct const * clip) override
	{
		Log.push_back(std::string("draw ") + Name + " on " + static_cast<ProbeSurface *>(surface)->Name
			+ (clip == nullptr ? " whole" : " clipped"));
	}
	bool IsDone() override
	{
		Log.push_back(std::string("done? ") + Name);
		return ++DoneAsked >= DoneAfter;
	}
	void DrawToBackground(int value) override
	{
		Log.push_back(std::string("background ") + Name + " " + std::to_string(value));
	}

	char const * Name;
	bool Writes = false;
	RectangleStruct Step{0, 0, 0, 0};
	bool Finished = false;
	int DoneAsked = 0;
	int DoneAfter = 1000;
};

ProbeAnim * Make(char const * name)
{
	return new ProbeAnim(name);
}

// A derived screen whose two slots log (as MapSelect's do their own work).
class Screen : public MSEngine
{
public:
	void AfterRedraw(Surface * surface) override
	{
		Log.push_back(std::string("after ") + static_cast<ProbeSurface *>(surface)->Name);
	}
	void Process() override { Log.push_back("process"); }
};

class ProbeMouse : public WWMouseClass
{
public:
	void func_3C(Surface * surface, bool alternate) override
	{
		Log.push_back(std::string("mouse on ") + static_cast<ProbeSurface *>(surface)->Name + (alternate ? " 1" : " 0"));
	}
	void func_40(Surface * surface, bool alternate) override
	{
		Log.push_back(std::string("mouse off ") + static_cast<ProbeSurface *>(surface)->Name + (alternate ? " 1" : " 0"));
	}
};

int focusAfter = 0; // the 500 ms sleeps until the focus comes back

void Sleeping(unsigned milliseconds)
{
	Log.push_back("sleep " + std::to_string(milliseconds));
	if (milliseconds == 500 && --focusAfter <= 0) {
		DSurface::IsFocused = true;
	}
}

int ClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{3, 4, 643, 484};
	return 1;
}

int ToScreen(void *, Point2D * point)
{
	point->X += 100;
	point->Y += 50;
	return 1;
}

void TestConstruct()
{
	MSEngine engine;
	Check("made: no dirty rectangles", engine.DirtyCount == 0);
	Check("made: room for twenty rectangles", engine.DirtyRects.Capacity == 20 && engine.DirtyRects.Items != nullptr
		&& engine.DirtyRects.IsAllocated && engine.DirtyRects.IsInitialized);
	Check("made: no animations", engine.Anims.Items == nullptr && engine.Anims.Capacity == 0 && engine.Anims.Count == 0
		&& engine.Anims.CapacityIncrement == 10 && engine.Anims.IsInitialized && !engine.Anims.IsAllocated);
	Check("made: no sounds", engine.Sfx.Items == nullptr && engine.Sfx.Capacity == 0 && engine.Sfx.Count == 0
		&& engine.Sfx.CapacityIncrement == 10);

	// The base's two slots do nothing.
	Log.clear();
	engine.AfterRedraw(&hidden);
	engine.Process();
	Check("base slots: nothing", Log.empty() && engine.DirtyCount == 0);

	// The destructor deletes every animation (nulls skipped).
	{
		MSEngine owner;
		owner.Add(Make("a"));
		owner.Add(Make("b"));
		owner.Anims.AddItem(nullptr);
		owner.Add(Make("c"));
		Log.clear();
	}
	Check("destroyed: the animations deleted", Log == V{"delete a", "delete b", "delete c"});

	// The deleting destructor through the base.
	Log.clear();
	MSEngine * const made = new Screen;
	made->Add(Make("d"));
	delete made;
	Check("deleted: through the vtable", Log == V{"delete d"});
}

void TestAdd()
{
	MSEngine engine;
	Check("add: null", engine.Add(nullptr) == -1 && engine.Anims.Count == 0 && engine.Anims.Capacity == 0);
	ProbeAnim * const a = Make("a");
	ProbeAnim * const b = Make("b");
	Check("add: the first grows the list", engine.Add(a) == 0 && engine.Anims.Capacity == 10 && engine.Anims.IsAllocated);
	Check("add: the second", engine.Add(b) == 1 && engine.Anims.Count == 2);
	Check("add: again, the first equal entry", engine.Add(a) == 0 && engine.Anims.Count == 3 && engine.Anims.Items[2] == a);
	engine.Anims.Count = 2; // the duplicate dropped (the destructor would delete it twice)
	for (int i = 2; i < 10; ++i) {
		engine.Add(new MSAnim);
	}
	MSAnim * const eleventh = new MSAnim;
	Check("add: the eleventh grows by ten", engine.Add(eleventh) == 10 && engine.Anims.Capacity == 20
		&& engine.Anims.Items[0] == a && engine.Anims.Items[10] == eleventh);

	// Storage that is not the list's own does not grow.
	MSAnim * storage[2] = {};
	MSEngine lent;
	lent.Anims.SetCapacity(2, storage);
	ProbeAnim * const x = Make("x");
	ProbeAnim * const y = Make("y");
	ProbeAnim * const z = Make("z");
	Check("add: lent storage", lent.Add(x) == 0 && lent.Add(y) == 1 && storage[1] == y);
	Check("add: full, not grown", lent.Add(z) == -1 && lent.Anims.Count == 2 && lent.Anims.Capacity == 2);
	// No increment: nothing at all.
	MSEngine fixed;
	fixed.Anims.CapacityIncrement = 0;
	Check("add: no increment", fixed.Add(z) == -1 && fixed.Anims.Count == 0 && fixed.Anims.Items == nullptr);
	Log.clear();
	delete z;
}

void TestReplace()
{
	MSEngine engine;
	ProbeAnim * const a = Make("a");
	ProbeAnim * const b = Make("b");
	ProbeAnim * const c = Make("c");
	ProbeAnim * const d = Make("d");
	engine.Add(a);
	engine.Add(b);
	engine.Add(c);
	Log.clear();
	engine.Replace(d, b);
	MSAnim ** const items = engine.Anims.Items;
	Check("replace: after the old one, which goes", engine.Anims.Count == 3 && items[0] == a && items[1] == d
		&& items[2] == c && Log == V{"delete b"});

	// No old one: at the front, nothing deleted.
	ProbeAnim * const f = Make("f");
	Log.clear();
	engine.Replace(f, nullptr);
	Check("replace: null, at the front", engine.Anims.Count == 4 && engine.Anims.Items[0] == f
		&& engine.Anims.Items[1] == a && engine.Anims.Items[3] == c && Log.empty());

	// An old one not in the list: at the front, and it is not deleted.
	ProbeAnim * const stranger = Make("stranger");
	ProbeAnim * const g = Make("g");
	engine.Replace(g, stranger);
	Check("replace: a stranger, at the front", engine.Anims.Count == 5 && engine.Anims.Items[0] == g
		&& engine.Anims.Items[1] == f && Log.empty());
	delete stranger;

	// The last one: appended after it, then it goes.
	ProbeAnim * const h = Make("h");
	Log.clear();
	engine.Replace(h, c);
	Check("replace: the last", engine.Anims.Count == 5 && engine.Anims.Items[3] == d && engine.Anims.Items[4] == h
		&& Log == V{"delete c"});

	// A full list grows.
	MSEngine full;
	char const * const names[10] = {"n0", "n1", "n2", "n3", "n4", "n5", "n6", "n7", "n8", "n9"};
	ProbeAnim * entries[10];
	for (int i = 0; i < 10; ++i) {
		entries[i] = Make(names[i]);
		full.Add(entries[i]);
	}
	ProbeAnim * const n10 = Make("n10");
	Log.clear();
	full.Replace(n10, entries[4]);
	Check("replace: a full list grows", full.Anims.Capacity == 20 && full.Anims.Count == 10
		&& full.Anims.Items[3] == entries[3] && full.Anims.Items[4] == n10 && full.Anims.Items[5] == entries[5]
		&& full.Anims.Items[9] == entries[9] && Log == V{"delete n4"});

	// A list that may not grow: the new one is not added, the old one
	// still goes.
	MSAnim * storage[2] = {};
	MSEngine lent;
	lent.Anims.SetCapacity(2, storage);
	ProbeAnim * const p = Make("p");
	ProbeAnim * const q = Make("q");
	ProbeAnim * const r = Make("r");
	lent.Add(p);
	lent.Add(q);
	Log.clear();
	lent.Replace(r, p);
	Check("replace: no room, the old one still goes", lent.Anims.Count == 1 && storage[0] == q && Log == V{"delete p"});
	delete r;
	Log.clear();
}

void TestRemove()
{
	MSEngine engine;
	ProbeAnim * const a = Make("a");
	ProbeAnim * const b = Make("b");
	ProbeAnim * const c = Make("c");
	engine.Add(a);
	engine.Add(b);
	engine.Add(c);
	ProbeAnim * const stranger = Make("stranger");
	Log.clear();
	engine.Remove(nullptr);
	engine.Remove(stranger);
	Check("remove: null and a stranger", engine.Anims.Count == 3 && Log.empty());
	engine.Remove(b);
	Check("remove: taken out and deleted", engine.Anims.Count == 2 && engine.Anims.Items[0] == a
		&& engine.Anims.Items[1] == c && Log == V{"delete b"});
	delete stranger;
	Log.clear();
}

void TestDirty()
{
	MSEngine engine;
	RectangleStruct const empty1{5, 5, 0, 4};
	RectangleStruct const empty2{5, 5, 4, -1};
	engine.AddDirtyRect(&empty1);
	engine.AddDirtyRect(&empty2);
	Check("dirty: empty ones ignored", engine.DirtyCount == 0);

	RectangleStruct const first{0, 0, 10, 10};
	RectangleStruct const second{20, 0, 10, 10};
	engine.AddDirtyRect(&first);
	engine.AddDirtyRect(&second);
	Check("dirty: two apart", engine.DirtyCount == 2 && Same(engine.DirtyRects.Items[0], 0, 0, 10, 10)
		&& Same(engine.DirtyRects.Items[1], 20, 0, 10, 10));

	// Touching the first at x 10: their union replaces it, added again at
	// the end (it does not reach the second).
	RectangleStruct const touching{10, 0, 5, 5};
	engine.AddDirtyRect(&touching);
	Check("dirty: a touching one merged", engine.DirtyCount == 2 && Same(engine.DirtyRects.Items[0], 20, 0, 10, 10)
		&& Same(engine.DirtyRects.Items[1], 0, 0, 15, 10));

	// A bridge: merged with the first, the union then with the other.
	RectangleStruct const bridge{12, 2, 10, 2};
	engine.AddDirtyRect(&bridge);
	Check("dirty: merged twice", engine.DirtyCount == 1 && Same(engine.DirtyRects.Items[0], 0, 0, 30, 10));

	// Below, apart by one pixel: kept apart.
	RectangleStruct const below{0, 11, 5, 5};
	engine.AddDirtyRect(&below);
	Check("dirty: one pixel apart", engine.DirtyCount == 2 && Same(engine.DirtyRects.Items[1], 0, 11, 5, 5));

	// Full: twenty apart; a new one apart from all becomes the cheapest
	// union. Kept i is {100 i, 0, 10, 10}; the new one {455, 500, 10, 10}:
	// with kept 4 the union is 65 x 510, with kept 5 55 x 510.
	engine.DirtyCount = 0;
	for (int i = 0; i < 20; ++i) {
		RectangleStruct const kept{i * 100, 0, 10, 10};
		engine.AddDirtyRect(&kept);
	}
	Check("dirty: twenty kept", engine.DirtyCount == 20);
	RectangleStruct const distant{455, 500, 10, 10};
	engine.AddDirtyRect(&distant);
	Check("dirty: full, the cheapest union", engine.DirtyCount == 20
		&& Same(engine.DirtyRects.Items[5], 455, 0, 55, 510) && Same(engine.DirtyRects.Items[4], 400, 0, 10, 10)
		&& Same(engine.DirtyRects.Items[6], 600, 0, 10, 10));
	// A tie (kept 0 and kept 1 both 60 wide): the first wins.
	RectangleStruct const tie{50, 500, 10, 10};
	engine.AddDirtyRect(&tie);
	Check("dirty: full, a tie goes to the first", engine.DirtyCount == 20
		&& Same(engine.DirtyRects.Items[0], 0, 0, 60, 510) && Same(engine.DirtyRects.Items[1], 100, 0, 10, 10));
}

void TestUpdate()
{
	Screen engine;
	ProbeAnim * const a = Make("a");
	a->Writes = true;
	a->Step = RectangleStruct{5, 5, 10, 10};
	ProbeAnim * const b = Make("b");
	b->Writes = true;
	b->Step = RectangleStruct{100, 100, 10, 10};
	b->Finished = true;
	ProbeAnim * const c = Make("c");
	c->Writes = true;
	c->Step = RectangleStruct{300, 300, 10, 10};
	engine.Add(a);
	engine.Add(b);
	engine.Add(c);

	// A step: b finishes and goes; c moves into its index and waits.
	Log.clear();
	engine.Update(&hidden);
	Check("update: steps", Log == V{"update a", "update b", "delete b"});
	Check("update: the list", engine.Anims.Count == 2 && engine.Anims.Items[1] == c);
	Check("update: the rectangles", engine.DirtyCount == 2 && Same(engine.DirtyRects.Items[0], 5, 5, 10, 10)
		&& Same(engine.DirtyRects.Items[1], 100, 100, 10, 10));
	Log.clear();
	engine.Update(&hidden);
	Check("update: the next frame", Log == V{"update a", "update c"});
	Check("update: merged and appended", engine.DirtyCount == 3 && Same(engine.DirtyRects.Items[0], 100, 100, 10, 10)
		&& Same(engine.DirtyRects.Items[1], 5, 5, 10, 10) && Same(engine.DirtyRects.Items[2], 300, 300, 10, 10));

	// Everything again from the background: the background centred on the
	// hidden surface, every animation drawn whole, the rectangles replaced
	// by the whole surface.
	Log.clear();
	engine.Redraw_All();
	Check("redraw: the order", Log == V{"fill hidden 0", "copy hidden {0,0,600,400} <- background {20,40,600,400} 01",
		"draw a on hidden whole", "draw c on hidden whole", "after hidden", "update a", "update c"});
	Check("redraw: the whole surface", engine.DirtyCount == 1 && Same(engine.DirtyRects.Items[0], 0, 0, 640, 480));
	Check("redraw: the flag cleared", !MSEngine::RedrawPending);

	// A silent animation (the base's step writes nothing): before any
	// redraw, nothing is added.
	MSEngine silent;
	silent.Add(new MSAnim);
	Log.clear();
	silent.Update(&hidden);
	Check("update: a silent step adds nothing", silent.DirtyCount == 0 && Log.empty());

	// After a redraw it adds the centred background's rectangle. On a
	// 101 x 99 surface the halves round toward zero: (101 - 600) / 2 is
	// -249 and (99 - 400) / 2 is -150; with the surface's own rectangle
	// they make the background's.
	ProbeSurface small("small", 101, 99);
	MSEngine::RedrawPending = true;
	silent.Update(&small);
	Check("update: the background centred", Log == V{"fill small 0",
		"copy small {0,0,600,400} <- background {-249,-150,600,400} 01"});
	Check("update: the silent step adds the background's place", silent.DirtyCount == 1
		&& Same(silent.DirtyRects.Items[0], -249, -150, 600, 400));
	Log.clear();
}

void TestBlit()
{
	Screen engine;
	engine.DirtyCount = 2;
	engine.DirtyRects.Items[0] = RectangleStruct{0, 0, 10, 10};
	engine.DirtyRects.Items[1] = RectangleStruct{50, 60, 5, 6};
	ProbeMouse mouse;
	WWMouseClass::Instance = &mouse;
	Platform::ClientRectHandler = ClientRect;
	Platform::ClientToScreenHandler = ToScreen;
	Log.clear();
	engine.BlitDirty(&hidden);
	Check("blit: moved by the client corner, the cursor around", Log == V{"mouse on hidden 0",
		"copy screen {103,54,10,10} <- hidden {0,0,10,10} 01", "copy screen {153,114,5,6} <- hidden {50,60,5,6} 01",
		"mouse off hidden 0"});
	Check("blit: none left", engine.DirtyCount == 0);
	Log.clear();
	engine.BlitDirty(&hidden);
	Check("blit: nothing to copy", Log.empty());

	// No mouse, no window: the corner is (0, 0).
	WWMouseClass::Instance = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	engine.DirtyCount = 1;
	engine.BlitDirty(&hidden);
	Check("blit: without a mouse", Log == V{"copy screen {0,0,10,10} <- hidden {0,0,10,10} 01"});
	Log.clear();
}

void TestRun()
{
	Screen engine;
	ProbeAnim * const a = Make("a");
	a->Writes = true;
	a->Step = RectangleStruct{1, 1, 2, 2};
	engine.Add(a);
	Log.clear();
	engine.Run(2);
	V const frame{"callback", "process", "update a", "copy screen {1,1,2,2} <- hidden {1,1,2,2} 01", "sleep 0"};
	V twice = frame;
	twice.insert(twice.end(), frame.begin(), frame.end());
	Check("run: two frames", Log == twice);
	if (Log != twice) {
		Dump();
	}

	// Without the focus: the animations paused while it is gone.
	DSurface::IsFocused = false;
	focusAfter = 2;
	Log.clear();
	engine.Run(1);
	Check("run: unfocused", Log == V{"callback", "process", "update a", "copy screen {1,1,2,2} <- hidden {1,1,2,2} 01",
		"pause a", "sleep 500", "sleep 500", "resume a", "sleep 0"});
	if (!DSurface::IsFocused) {
		DSurface::IsFocused = true;
	}

	// With the focus the pause does nothing.
	Log.clear();
	engine.Pause_While_Unfocused();
	Check("pause: focused", Log.empty());
	Log.clear();
}

void TestWait()
{
	Screen engine;
	ProbeAnim * const a = Make("a");
	a->DoneAfter = 3;
	engine.Add(a);
	ProbeAnim * const stranger = Make("stranger");
	Log.clear();
	engine.Wait_For(stranger, 1);
	Check("wait: not in the list", Log.empty());
	engine.Wait_For(a, 0);
	Check("wait: no timeout, looked at once", Log == V{"done? a"});
	a->DoneAsked = 0;
	Log.clear();
	engine.Wait_For(a, 7);
	Check("wait: frames until done", Log == V{"done? a", "callback", "process", "update a", "sleep 0", "done? a",
		"callback", "process", "update a", "sleep 0", "done? a"});

	// One that finishes in a frame: gone from the list, the wait ends.
	ProbeAnim * const b = Make("b");
	b->Finished = true;
	engine.Add(b);
	Log.clear();
	engine.Wait_For(b, 1);
	Check("wait: finished and gone", Log == V{"done? b", "callback", "process", "update a", "update b", "delete b",
		"sleep 0"});
	delete stranger;

	// Every animation onto the background.
	ProbeAnim * const c = Make("c");
	engine.Add(c);
	Log.clear();
	engine.DrawToBackground_All(7);
	Check("background: every animation", Log == V{"background a 7", "background c 7"});
	Log.clear();
}

void TestSfx()
{
	MSEngine engine;
	int marker = 0;
	Check("sfx: no name", !engine.Add_Sfx(nullptr, &marker) && engine.Sfx.Count == 0);
	Check("sfx: no second argument", !engine.Add_Sfx("menu", nullptr) && engine.Sfx.Count == 0);
	Check("sfx: without a device", engine.Add_Sfx("menu", &marker) && engine.Sfx.Count == 1
		&& engine.Sfx.Capacity == 10 && engine.Sfx.Items[0] != nullptr && engine.Sfx.Items[0]->Name == nullptr
		&& engine.Sfx.Items[0]->unknown_4 == 0 && !engine.Sfx.Items[0]->unknown_8);

	static int device = 0;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	char name[] = "click";
	Check("sfx: with a device, a copy of the name", engine.Add_Sfx(name, &marker) && engine.Sfx.Count == 2
		&& engine.Sfx.Items[1]->Name != nullptr && engine.Sfx.Items[1]->Name != name
		&& std::strcmp(engine.Sfx.Items[1]->Name, "click") == 0);
	MSSfx direct("swish", nullptr);
	Check("sfx: made directly", direct.Name != nullptr && std::strcmp(direct.Name, "swish") == 0);
	Audio::Device = nullptr;
	MSSfx quiet("swish", nullptr);
	Check("sfx: made without a device", quiet.Name == nullptr);

	// Storage that is not the list's own: no room, false.
	MSSfx * storage[1] = {};
	MSEngine lent;
	lent.Sfx.SetCapacity(1, storage);
	Check("sfx: lent storage", lent.Add_Sfx("menu", &marker) && storage[0] != nullptr);
	MSSfx * const kept = storage[0];
	Check("sfx: no room", !lent.Add_Sfx("menu", &marker) && lent.Sfx.Count == 1 && storage[0] == kept);
}

} // namespace

int main()
{
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::Hidden = &hidden;
	DSurface::Alternate = &background;
	DSurface::Primary = &screen;
	DSurface::IsFocused = true;
	Platform::SleepHandler = Sleeping;

	// The game's callback: logs, and waits for the next tick so that each
	// frame of Run is one pass.
	CallBackProbe::Probe callback{[]() {
		Log.push_back("callback");
		unsigned const now = SystemTimer::GetTime();
		while (SystemTimer::GetTime() == now) {
		}
	}};

	TestConstruct();
	TestAdd();
	TestReplace();
	TestRemove();
	TestDirty();
	TestUpdate();
	TestBlit();
	TestRun();
	TestWait();
	TestSfx();

	Platform::SleepHandler = nullptr;
	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	DSurface::IsFocused = savedFocus;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
