// VERIFIES 0x4C3E30
//
// Wave 24a (foundation): the credits (Show_Who_Was_Responsible, ego/
// credits.h). Expected values by hand from the disassembly of 0x4C3E30
// (0x4C3E30-0x4C494B; the pseudocode loses the stack slots): the phrases
// of a CREDITSMD.TXT written into the test's own directory, seen when the
// mouse is first hidden (just before the frames): their texts with the
// labels (a string table without labels: "MISSING:'label'"), the empty
// and the overlong label, their Y from the hidden surface's height plus 2
// and 16 per line (twice after a cut space), their flags by column and
// blank line; the last line without a line end dropped. One frame (Escape
// queued then, with a second key that ends every later wait at once): the
// lines up 2, the canvas (a DSurface over a DirectDraw stand-in) given the
// hidden surface's picture, its two fills (failing here, so the darkening
// shows: row r and the r-th row from the bottom times (8r - 1) / 256 for r
// from 1, row 0 black, row 32 as it was), the three copies to the primary
// surface, the 86 idle calls (1 + 85 tail frames), the volume raised to
// 0.4 and set back, the colour scheme name, the mouse hidden then shown,
// the canvas released, every line and the vector freed, the second key
// still queued. A run of 70 frames (no frame time): the lines' places,
// the frame's moving stopped when a line goes (two lines of one Y: the
// earlier one is left behind for a frame), a redraw frame (the primary
// cleared and copied whole, the mouse shown and hidden), 108 idle calls (a
// count of 70 jumps to 150 in the tail). A text without phrases: no
// frames but the 86 of the tail. No file: only DSurface::Temp set to the
// alternate surface.
//
// Not pinned: the lines' drawing (EgoClass::Render, pinned by its own
// test; no font here), the time-outs of the waits (keys or a frame time
// of 0 end them).
#include "w13s_ddraw.h"
#include "w19l_callbackprobe.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "ego/credits.h"
#include "ego/egoclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "platform/ddraw.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

int const W = 48;
int const H = 80;

// The mouse's calls as letters (H hide, S show); the first hide runs
// OnFirstHide.
struct Mouse : WWMouseClass
{
	std::string log;
	std::function<void()> onFirstHide;

	void HideCursor() override
	{
		log += 'H';
		if (onFirstHide) {
			auto run = std::move(onFirstHide);
			onFirstHide = nullptr;
			run();
		}
	}
	void ShowCursor() override { log += 'S'; }
};

// The primary surface: its copies and fills recorded.
struct Screen : Surface
{
	struct Copy
	{
		RectangleStruct To;
		Surface * Source;
		RectangleStruct From;
		bool Whole;
		bool Flag1;
		bool Flag2;
	};

	Screen() : Surface(W, H) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return false; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool a, bool b) override
	{
		copies.push_back(Copy{*to, source, *from, false, a, b});
		return true;
	}
	bool CopyFromWhole(Surface * source, bool a, bool b) override
	{
		copies.push_back(Copy{{}, source, {}, true, a, b});
		return true;
	}
	bool Fill(unsigned color) override
	{
		fills.push_back(color);
		return true;
	}

	std::vector<Copy> copies;
	std::vector<unsigned> fills;
};

// The hidden surface: a real memory surface whose clearing (slot 6) is only
// counted, so that the canvas copies a picture.
struct Hidden : BSurface
{
	Hidden() : BSurface(W, H) {}
	bool Fill(unsigned color) override
	{
		fills.push_back(color);
		return true;
	}
	std::vector<unsigned> fills;
};

struct Snapshot
{
	std::u16string Text;
	int X;
	int Y;
	int Flags;
};

std::vector<Snapshot> Lines()
{
	std::vector<Snapshot> lines;
	for (int i = 0; i < EgoClass::Array.Count; ++i) {
		EgoClass const * const ego = EgoClass::Array.Items[i];
		lines.push_back(Snapshot{std::u16string(ego->Text), ego->X, ego->Y, ego->Flags});
	}
	return lines;
}

bool Is(std::vector<Snapshot> const & lines, std::size_t i, char16_t const * text, int y, int flags)
{
	return i < lines.size() && lines[i].Text == text && lines[i].X == 0 && lines[i].Y == y && lines[i].Flags == flags;
}

bool Write_Credits(char const * text)
{
	std::FILE * const file = std::fopen("CREDITSMD.TXT", "wb");
	if (file == nullptr) {
		return false;
	}
	std::fputs(text, file);
	std::fclose(file);
	return true;
}

// The lines of the text below, Y from 82 (the hidden surface's 80 + 2):
// Title (column 0); a blank line; Name at column 4 two lines after the
// last phrase (0x148 | 0x80), the label at column 10 (0x248 | 0x20);
// "Pre{}Post" then, after its tab, the spaced label at column 16; "ab" and,
// after two spaces, "cd" at column 4 on the same line (0x148 | 0x20); the
// overlong label; "End" with its cut space (the line counted twice); "Six"
// at column 6 two lines on; "Last" without a line end, dropped.
char const Text[] = "Title\r\n"
	"\r\n"
	"    Name  {TXT_X}\r\n"
	"Pre{}Post\tX{ TXT_Y }Z\r\n"
	"ab  cd\r\n"
	"{ABCDEFGHIJKLMNOPQRSTUVWXYZ012345}\r\n"
	"End \r\n"
	"      Six\r\n"
	"Last";

} // namespace

int main()
{
	// A font (empty: it draws nothing): the lines are printed through
	// BitFont::Instance, which the executable calls unchecked (FIX
	// PrintTextFixedNoFont).
	static BitFont font;
	BitFont::Instance = &font;
	mkdir("w24a_credits_test.d", 0755);
	if (chdir("w24a_credits_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}

	static InputManagerClass input;
	InputManagerClass::Instance = &input;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	int window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;

	Screen primary;
	Hidden hidden;
	BSurface alternate(8, 8);
	BSurface other(4, 4);
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Primary = &primary;
	DSurface::Hidden = &hidden;
	DSurface::Alternate = &alternate;
	Drawing::RenderWidth = W;
	Drawing::RenderHeight = H;
	DSurface::WindowBounds.Width = W;
	DSurface::WindowBounds.Height = H;
	DSurface::IsFocused = true;
	DSurface::WindowedMode = false;
	MSEngine::RedrawPending = false;
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;

	// The canvas's DirectDraw surface.
	FakeDDSurface canvasSurface(W, H);
	FakeDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	Platform::DirectDraw = &directDraw;

	// "LightGold" with one shade for the space printed first (no font: it
	// draws nothing). Raw storage: ColorScheme's constructors register it.
	alignas(ColorScheme) static unsigned char schemeStorage[sizeof(ColorScheme)];
	ColorScheme * const gold = reinterpret_cast<ColorScheme *>(schemeStorage);
	static char goldName[] = "LightGold";
	gold->ID = goldName;
	gold->ShadeCount = 1;
	gold->BaseColor = ColorStruct{0, 0, 255};
	ColorScheme * schemes[1] = {gold};
	ColorScheme ** const savedSchemes = ColorScheme::Array.Items;
	int const savedSchemeCount = ColorScheme::Array.Count;
	ColorScheme::Array.Items = schemes;
	ColorScheme::Array.Count = 1;

	// A string table without labels.
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;

	int calls = 0;
	std::function<void(int)> onCall;
	CallBackProbe::Probe probe([&]() {
		++calls;
		if (onCall) {
			onCall(calls);
		}
	});

	Check("the frame time in the data", EgoClass::FrameDelay == 2);
	GameOptionsClass & options = GameOptionsClass::Instance;

	// ---- One frame.
	Check("a file", Write_Credits(Text));
	for (int y = 0; y < H; ++y) {
		auto * const row = static_cast<unsigned short *>(hidden.Lock(0, y));
		for (int x = 0; x < W; ++x) {
			row[x] = 0xFFFF;
		}
		hidden.Unlock();
	}
	directDraw.Next = &canvasSurface;
	canvasSurface.BltAnswer = Platform::DDERR_SURFACELOST; // the fills fail
	options.MovieVolume = 0.0f;
	GadgetClass::ColorSchemeName = "Grey";
	DSurface::Temp = &other;
	std::vector<Snapshot> first;
	bool atHide = false;
	mouse.onFirstHide = [&]() {
		first = Lines();
		atHide = std::strcmp(GadgetClass::ColorSchemeName, "Green") == 0 && DSurface::Temp == &hidden
			&& options.MovieVolume == 0.4f && ThemeClass::Instance.Volume == 102 && EgoClass::Canvas != nullptr
			&& directDraw.Creates == 1 && directDraw.Asked.Width == static_cast<unsigned>(W)
			&& directDraw.Asked.Height == static_cast<unsigned>(H) && hidden.fills.size() == 1
			&& canvasSurface.Word(5, 40) == 0xFFFF;
		input.Put(0x1B);
		input.Put(0x41);
	};
	std::vector<int> moved;
	onCall = [&](int call) {
		if (call == 1) {
			for (int i = 0; i < EgoClass::Array.Count; ++i) {
				moved.push_back(EgoClass::Array.Items[i]->Y);
			}
		}
	};
	Show_Who_Was_Responsible();
	Check("one frame: the hidden surface's state at the first hide", atHide);
	Check("one frame: ten lines", first.size() == 10);
	Check("one frame: Title", Is(first, 0, u"Title", 82, 0x68));
	Check("one frame: Name, column 4 after a blank line", Is(first, 1, u"Name", 114, 0x1C8));
	Check("one frame: the label at column 10", Is(first, 2, u"MISSING:'TXT_X'", 114, 0x268));
	Check("one frame: the empty label", Is(first, 3, u"Pre{Missing Label}}Post", 130, 0x68));
	Check("one frame: the spaced label after the tab", Is(first, 4, u"XMISSING:'TXT_Y'Z", 130, 0x268));
	Check("one frame: ab", Is(first, 5, u"ab", 146, 0x68));
	Check("one frame: cd, column 4 on the same line", Is(first, 6, u"cd", 146, 0x168));
	Check("one frame: the overlong label", Is(first, 7, u"{Bad Label}}", 162, 0x68));
	Check("one frame: End, its space cut", Is(first, 8, u"End", 178, 0x68));
	Check("one frame: Six two lines on", Is(first, 9, u"Six", 210, 0x1C8));
	bool up2 = moved.size() == first.size();
	for (std::size_t i = 0; up2 && i < moved.size(); ++i) {
		up2 = moved[i] == first[i].Y - 2;
	}
	Check("one frame: every line up 2 at the frame's idle call", up2);
	Check("one frame: 86 idle calls", calls == 86);
	Check("one frame: the two fills asked of the canvas", canvasSurface.Blts == 2 && canvasSurface.LastFill == 0
		&& canvasSurface.LastDest.Left == 0 && canvasSurface.LastDest.Top == H - 0x22
		&& canvasSurface.LastDest.Right == W && canvasSurface.LastDest.Bottom == H);
	auto const darkened = [&](int row, unsigned short value) {
		return canvasSurface.Word(0, row) == value && canvasSurface.Word(W - 1, row) == value
			&& canvasSurface.Word(0, H - 1 - row) == value && canvasSurface.Word(W - 1, H - 1 - row) == value;
	};
	Check("one frame: row 0 black", darkened(0, 0));
	Check("one frame: row 1 times 7", darkened(1, 0x0020));
	Check("one frame: row 16 times 127", darkened(16, 0x7BEF));
	Check("one frame: row 31 times 247", darkened(31, 0xEF9D));
	Check("one frame: row 32 as it was", darkened(32, 0xFFFF) && canvasSurface.Word(7, 40) == 0xFFFF);
	Check("one frame: the last blend weights", OwnerDraw::BlendAlpha == 8 && OwnerDraw::BlendInverse == 247);
	Check("one frame: the canvas unlocked", canvasSurface.Locks == canvasSurface.Unlocks && canvasSurface.Locks >= 1);
	bool copies = primary.copies.size() == 3;
	if (copies) {
		Screen::Copy const & a = primary.copies[0];
		Screen::Copy const & b = primary.copies[1];
		Screen::Copy const & c = primary.copies[2];
		auto const rect = [](RectangleStruct const & r, int x, int y, int w, int h) {
			return r.X == x && r.Y == y && r.Width == w && r.Height == h;
		};
		copies = !a.Whole && a.Source == EgoClass::Canvas && rect(a.To, 0, 0, W, 0x22) && rect(a.From, 0, 0, W, 0x22)
			&& !b.Whole && b.Source == &primary && rect(b.To, 0, 0x20, W, H - 0x42) && rect(b.From, 0, 0x22, W, H - 0x42)
			&& !c.Whole && c.Source == EgoClass::Canvas && rect(c.To, 0, H - 0x22, W, 0x22)
			&& rect(c.From, 0, H - 0x22, W, 0x22);
		for (Screen::Copy const & copy : primary.copies) {
			copies = copies && !copy.Flag1 && copy.Flag2;
		}
	}
	Check("one frame: the bands to the primary, its middle up 2", copies && primary.fills.empty());
	Check("one frame: the mouse hidden, then shown", mouse.log == "HS");
	Check("one frame: the volume back", options.MovieVolume == 0.0f && ThemeClass::Instance.Volume == 0);
	Check("one frame: the colour scheme Blue", std::strcmp(GadgetClass::ColorSchemeName, "Blue") == 0);
	Check("one frame: Temp the hidden surface", DSurface::Temp == &hidden);
	Check("one frame: the hidden surface cleared twice", hidden.fills.size() == 2 && hidden.fills[1] == 0);
	Check("one frame: the canvas deleted, its pointer kept", canvasSurface.Releases == 1 && EgoClass::Canvas != nullptr);
	Check("one frame: the lines freed", EgoClass::Array.Count == 0 && EgoClass::Array.Items == nullptr
		&& EgoClass::Array.Capacity == 0 && !EgoClass::Array.IsAllocated);
	Check("one frame: Escape taken, the other key left", input.Check() == 0x41);
	input.DoSomething();
	EgoClass::Canvas = nullptr;

	// ---- Seventy frames, no frame time; frame 3 a redraw; a volume kept.
	FakeDDSurface canvas2(W, H);
	directDraw.Next = &canvas2;
	EgoClass::FrameDelay = 0;
	options.MovieVolume = 0.75f;
	primary.copies.clear();
	mouse.log.clear();
	calls = 0;
	float volumeSeen = -1.0f;
	std::vector<Snapshot> at67;
	std::vector<Snapshot> at68;
	std::vector<Snapshot> at69;
	bool redrawCleared = false;
	mouse.onFirstHide = [&]() { volumeSeen = options.MovieVolume; };
	onCall = [&](int call) {
		if (call == 2) {
			MSEngine::RedrawPending = true;
		} else if (call == 3) {
			redrawCleared = !MSEngine::RedrawPending;
		} else if (call == 67) {
			at67 = Lines();
		} else if (call == 68) {
			at68 = Lines();
		} else if (call == 69) {
			at69 = Lines();
		} else if (call == 70) {
			input.Put(0x1B);
		}
	};
	Show_Who_Was_Responsible();
	Check("seventy frames: the volume kept", volumeSeen == 0.75f && options.MovieVolume == 0.75f);
	Check("seventy frames: 108 idle calls", calls == 108);
	// Title (82) went at frame 52; Name and the label (114) are at -20
	// after frame 67; at frame 68 the label goes first and Name stays.
	Check("seventy frames: frame 67", at67.size() == 9 && Is(at67, 0, u"Name", -20, 0x1C8)
		&& Is(at67, 1, u"MISSING:'TXT_X'", -20, 0x268) && Is(at67, 2, u"Pre{Missing Label}}Post", 130 - 134, 0x68));
	Check("seventy frames: frame 68, the earlier line left behind", at68.size() == 8 && Is(at68, 0, u"Name", -20, 0x1C8)
		&& Is(at68, 1, u"Pre{Missing Label}}Post", 130 - 136, 0x68) && Is(at68, 7, u"Six", 210 - 136, 0x1C8));
	Check("seventy frames: frame 69, the earlier line gone", at69.size() == 7
		&& Is(at69, 0, u"Pre{Missing Label}}Post", 130 - 138, 0x68) && Is(at69, 6, u"Six", 210 - 138, 0x1C8));
	Check("seventy frames: the redraw frame", redrawCleared && primary.fills.size() == 1 && primary.fills[0] == 0
		&& mouse.log == "HSHS");
	int whole = 0;
	int parts = 0;
	for (Screen::Copy const & copy : primary.copies) {
		(copy.Whole ? whole : parts) += 1;
	}
	Check("seventy frames: one whole copy, three parts in the others", whole == 1 && parts == 3 * 69
		&& primary.copies.size() == 70 * 3 - 2 && primary.copies[6].Whole);
	Check("seventy frames: the lines freed", EgoClass::Array.Count == 0 && canvas2.Releases == 1);
	EgoClass::Canvas = nullptr;
	EgoClass::FrameDelay = 2;

	// ---- No phrases: the tail alone.
	FakeDDSurface canvas3(W, H);
	directDraw.Next = &canvas3;
	Check("a file of line ends", Write_Credits("\r\n\r\n  \t\r\n"));
	primary.copies.clear();
	mouse.log.clear();
	calls = 0;
	int linesAtHide = -1;
	mouse.onFirstHide = [&]() {
		linesAtHide = EgoClass::Array.Count;
		input.Put(0x41);
	};
	onCall = nullptr;
	Show_Who_Was_Responsible();
	Check("no phrases: none made, 86 idle calls", linesAtHide == 0 && calls == 86);
	Check("no phrases: no frame drawn", primary.copies.empty() && canvas3.Blts == 0 && mouse.log == "HS");
	Check("no phrases: the canvas deleted", canvas3.Releases == 1 && directDraw.Creates == 3);
	Check("no phrases: the key left", input.Check() == 0x41);
	input.DoSomething();
	EgoClass::Canvas = nullptr;

	// ---- No file: only Temp.
	std::remove("CREDITSMD.TXT");
	mouse.log.clear();
	calls = 0;
	DSurface::Temp = &other;
	GadgetClass::ColorSchemeName = "Grey";
	Show_Who_Was_Responsible();
	Check("no file: Temp the alternate surface", DSurface::Temp == &alternate);
	Check("no file: nothing else", mouse.log.empty() && calls == 0 && directDraw.Creates == 3
		&& EgoClass::Canvas == nullptr && EgoClass::Array.Count == 0
		&& std::strcmp(GadgetClass::ColorSchemeName, "Grey") == 0);

	// Teardown.
	onCall = nullptr;
	delete[] StringTable::Labels;
	StringTable::Labels = nullptr;
	StringTable::IsLoaded = false;
	ColorScheme::Array.Items = savedSchemes;
	ColorScheme::Array.Count = savedSchemeCount;
	Platform::DirectDraw = savedDirectDraw;
	DSurface::Primary = savedPrimary;
	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	DSurface::Temp = savedTemp;
	WWMouseClass::Instance = nullptr;
	InputManagerClass::Instance = nullptr;
	Game::hWnd = savedWindow;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	::rmdir("w24a_credits_test.d");
	if (failures == 0) {
		std::printf("w24a_credits: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
