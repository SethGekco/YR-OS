// VERIFIES 0x767E90
// VERIFIES 0x767ED0
// VERIFIES 0x767EF0
// VERIFIES 0x767F80
// VERIFIES 0x769BD0
// VERIFIES 0x7B0440
// VERIFIES 0x76FD10
// VERIFIES 0x76FD40
// VERIFIES 0x76FEB0
// VERIFIES 0x76FF20
// VERIFIES 0x76FF30
// VERIFIES 0x76FF40
// VERIFIES 0x76F000
// VERIFIES 0x7692F0
// VERIFIES 0x7665D0
// VERIFIES 0x76F1C0
// VERIFIES 0x76F210
// The World Domination Tour's smaller pieces (wave 24w): the frame
// animation (its two draw switches off: the frame itself needs the shell's
// shapes), the faction dialog control's destructor, a territory's label,
// owner overlay and highlight, the territory search, the map's opening and
// a conflict's options text. Expected values by hand from the disassembly.
#include "w19l_callbackprobe.h"

#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "platform/sleep.h"
#include "runtime/systemtimer.h"
#include "shell/msanim.h"
#include "shell/mapselect.h"
#include "shell/msengine.h"
#include "wol/wdt.h"
#include "wol/wdtfaction.h"
#include "wol/wdtframeanim.h"
#include "wol/wdtvoices.h"

#include <cstdio>
#include <string>
#include <vector>

// A shape file of no frames (8 bytes: no size, 0 frames) for the stand-in
// overlay animations: the executable reads a missing file's frame count
// through null (FIX MSShapeAnimNoShape); the file is read whole and
// removed again.
static MSOverlayAnim * NoFramesOverlay()
{
	unsigned char const bytes[8] = {};
	if (std::FILE * const file = std::fopen("none.shp", "wb")) {
		std::fwrite(bytes, 1, sizeof bytes, file);
		std::fclose(file);
	}
	MSOverlayAnim * const anim = new MSOverlayAnim(Wstring("none.shp"), 0, 0, nullptr, 0, nullptr, true, 0, false);
	std::remove("none.shp");
	return anim;
}

using WorldDominationTour::GameOption;
using WorldDominationTour::SelectionLayout;
using WorldDominationTour::Territory;

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface that records fills (no pixels).
struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		return true;
	}
	std::vector<unsigned> Fills;
};

int surfacesGone = 0;

struct Counted : Recorder
{
	Counted() : Recorder(1, 1) {}
	~Counted() override { ++surfacesGone; }
};

int territoriesGone = 0;

struct Probe : Territory
{
	~Probe() override { ++territoriesGone; }
};

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

void TestFrame()
{
	Recorder surface(10, 10);
	MSFrameAnim::DrawOnUpdate = false;
	MSFrameAnim::DrawOnDraw = false;
	MSAnim * const frame = new MSFrameAnim; // 0x767E90
	Check("frame: made hidden at 0, 0", frame->X == 0 && frame->Y == 0 && !frame->Visible && frame->Timer.TimeLeft == 0
		&& frame->Timer.StartTime != -1);
	RectangleStruct dirty{1, 2, 3, 4};
	Check("frame: update, never done", !frame->Update(&surface, &dirty) && Same(dirty, 1, 2, 3, 4)); // 0x767ED0
	frame->Draw(&surface, nullptr); // 0x767EF0
	frame->Draw(&surface, &dirty);
	Check("frame: switched off, nothing drawn", surface.Fills.empty());
	RectangleStruct rect{9, 9, 9, 9};
	Check("frame: 640 x 480", frame->GetRect(&rect) == &rect && Same(rect, 0, 0, 640, 480)); // 0x767F80
	delete frame; // 0x769BD0
	MSFrameAnim::DrawOnUpdate = true;
	MSFrameAnim::DrawOnDraw = true;
}

void TestFaction()
{
	auto * const control = new WorldDominationTour::FactionSelectDialogControl(
		WorldDominationTour::FactionSelectDialogControl::NoPictures{});
	control->unknown_10 = new Counted;
	control->unknown_18 = new Counted;
	delete control; // 0x7B0440
	Check("faction: its pictures deleted (the empty one skipped)", surfacesGone == 2);
}

void TestTerritory(MSEngine & engine)
{
	int marker = 0;
	{
		Territory territory;
		auto * const label = reinterpret_cast<MSShapeAnim *>(&marker);
		territory.Set_Label(label); // 0x76FF20
		Check("label: set", territory.Label == label);
		Check("label: taken", territory.Take_Label() == label && territory.Label == nullptr); // 0x76FF30
		Check("label: none left", territory.Take_Label() == nullptr);

		// No overlay, no highlight: nothing.
		territory.Show_Owner(1, &engine, 0);     // 0x76FD40
		territory.Show_Highlight(true, &engine); // 0x76FEB0

		auto * const overlay = NoFramesOverlay();
		territory.Overlay = overlay;
		int const owners[] = {1, 2, 3};
		unsigned const frames[] = {3, 2, 1};
		for (int i = 0; i < 3; ++i) {
			overlay->Step = 5;
			overlay->Frame = 99;
			overlay->Visible = false;
			territory.Show_Owner(owners[i], &engine, 0);
			Check("owner: its frame faded in", overlay->Frame == frames[i] && overlay->Step == 0 && overlay->Visible);
		}
		overlay->Frame = 99;
		territory.Show_Owner(0, &engine, 0);
		Check("owner 0: hidden, the frame kept", !overlay->Visible && overlay->Frame == 99);
		territory.Show_Owner(4, &engine, 0);
		Check("owner 4: hidden", !overlay->Visible);

		auto * const highlight = NoFramesOverlay();
		territory.Highlight = highlight;
		territory.Show_Highlight(true, &engine); // not on the engine: no wait
		Check("highlight: shown", highlight->Visible);
		territory.Show_Highlight(false, &engine);
		Check("highlight: hidden", !highlight->Visible);
		territory.Overlay = nullptr;
		territory.Highlight = nullptr;
		delete overlay;
		delete highlight;
	} // 0x76FD10

	auto * const doomed = new Probe;
	doomed->unknown_20 = Wstring("ovl01.shp");
	rc_ptr<Territory> holder;
	holder.Assign(doomed);
	holder.Assign(nullptr);
	Check("territory: destroyed at its last reference", territoriesGone == 1);
}

void TestFind()
{
	SelectionLayout map;
	auto * const a = new Probe;
	auto * const b = new Probe;
	a->Index = 3;
	b->Index = 7;
	map.Territories.SetCapacity(2, nullptr);
	map.Territories.Items[0].Assign(a);
	map.Territories.Items[1].Assign(b);
	map.Territories.Count = 2;
	rc_ptr<Territory> found;
	Check("find territory: answers the result", map.Find_Territory(&found, 7) == &found); // 0x76F000
	Check("find territory: the second, held", found.Pointer == b && b->RefCount == 2);
	Check("find: the first", Territory::Find(&found, map.Territories, 3) == &found && found.Pointer == a
		&& a->RefCount == 2 && b->RefCount == 1); // 0x76FF40
	map.Find_Territory(&found, 5);
	Check("find: none, emptied", found.Pointer == nullptr && a->RefCount == 1);
	map.Territories.Count = 1;
	map.Find_Territory(&found, 7);
	Check("find: past Count not seen", found.Pointer == nullptr);
	map.Territories.Count = 2;
}

void TestOpening(MSEngine & engine)
{
	INIClass ini;
	ini.WriteString("VoiceOvers", "SOVStartup", "11");
	Wstring section("VoiceOvers");
	WorldDominationTour::Voices voices(3);
	voices.Load(ini, section);
	SelectionLayout map;
	map.Play_Opening(&engine, &voices); // 0x7692F0
	Check("opening: none, nothing said", voices.Queue.Count == 0);

	auto * const background = new MSPCXAnim(Wstring("none.pcx"), nullptr, Point2D{0, 0}, false);
	background->Visible = false;
	map.Background = background;
	map.Play_Opening(&engine, &voices);
	Check("opening: no movie, the background shown, nothing said", background->Visible && voices.Queue.Count == 0);

	// A movie the engine does not run: the startup voice queued, no wait.
	int marker = 0;
	background->Visible = false;
	map.Opening = reinterpret_cast<MSBinkAnim *>(&marker);
	map.Play_Opening(&engine, &voices);
	Check("opening: the startup voice", voices.Queue.Count == 1 && voices.Queue.Items[0] == "WWD-Soviet11"
		&& voices.Pending == 1 && background->Visible);
	map.Opening = nullptr;
	map.Background = nullptr;
	delete background;
}

// A game option of mask `mask` whose Value is `value`; its Text adds its
// letter to the text so far.
struct Option : GameOption
{
	Option(int mask, int value, char16_t letter) : Answer(value), Letter(letter) { Mask = mask; }
	int Value(rc_ptr<WDTTerritory> const &) const override { return Answer; }
	WideWstring Text(rc_ptr<WDTTerritory> const &, WideWstring const & prefix) const override
	{
		std::u16string text = prefix.PeekBuffer() != nullptr ? prefix.PeekBuffer() : u"";
		text += Letter;
		return WideWstring(text.c_str());
	}
	int Answer;
	char16_t Letter;
};

void Add(int mask, int value, char16_t letter)
{
	rc_ptr<GameOption> option;
	option.Assign(new Option(mask, value, letter));
	WorldDominationTour::GameOptions.AddItem(option);
}

std::u16string Text(WideWstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::u16string(text.PeekBuffer()) : std::u16string();
}

void TestOptions()
{
	WorldDominationTour::Conflict const conflict;
	// A and E (value 0) first, B's mask taken by A, D (value 2) never, C
	// (value 1) in the second pass.
	Add(1, 0, u'A');
	Add(1, 0, u'B');
	Add(2, 1, u'C');
	Add(4, 2, u'D');
	Add(8, 0, u'E');
	Check("options: zeros first, then not twos", Text(conflict.Options_Text()) == u"AEC"); // 0x7665D0
	WorldDominationTour::GameOptions.Clear();

	// At most six.
	for (int i = 0; i < 7; ++i) {
		Add(1 << i, 0, static_cast<char16_t>(u'A' + i));
	}
	Check("options: six at most", Text(conflict.Options_Text()) == u"ABCDEF");
	WorldDominationTour::GameOptions.Clear();

	Add(1, 2, u'A');
	Add(2, 2, u'B');
	Check("options: all twos, nothing", Text(conflict.Options_Text()).empty());
	WorldDominationTour::GameOptions.Clear();
}

// The two vector constructors the selection screen's vectors start from.
void TestVectors()
{
	VectorClass<MSAnim *> anims(3, nullptr); // 0x76F1C0
	Check("anims: an owned block of 3", anims.Items != nullptr && anims.Capacity == 3 && anims.IsAllocated
		&& anims.IsInitialized);
	MSSfxEntry * storage[2] = {};
	VectorClass<MSSfxEntry *> sounds(2, storage); // 0x76F210
	Check("sounds: the caller's storage", sounds.Items == storage && sounds.Capacity == 2 && !sounds.IsAllocated);
	VectorClass<MSSfxEntry *> none(0, nullptr);
	Check("none: nothing made", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated);
}

void Quiet(unsigned)
{
}

} // namespace

int main()
{
	Check("start: the draw switches set", MSFrameAnim::DrawOnUpdate && MSFrameAnim::DrawOnDraw);

	Recorder hidden(640, 480);
	Recorder alternate(640, 480);
	Recorder primary(640, 480);
	DSurface::Hidden = &hidden;
	DSurface::Alternate = &alternate;
	DSurface::Primary = &primary;
	DSurface::IsFocused = true;
	Platform::SleepHandler = Quiet;
	// The engine's frames (Show_Owner runs one): each waits for the next
	// tick.
	CallBackProbe::Probe callback{[]() {
		unsigned const now = SystemTimer::GetTime();
		while (SystemTimer::GetTime() == now) {
		}
	}};

	TestFrame();
	TestFaction();
	{
		MSEngine engine;
		TestTerritory(engine);
		TestOpening(engine);
	}
	TestFind();
	TestOptions();
	TestVectors();

	DSurface::Hidden = nullptr;
	DSurface::Alternate = nullptr;
	DSurface::Primary = nullptr;
	if (failures == 0) {
		std::printf("w24w_wdtparts: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
