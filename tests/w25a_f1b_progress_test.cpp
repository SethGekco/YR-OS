// The loading screen's two functions without a caller (wave 25a, fork 1
// second batch): GetRowTop, the top of a row, and AddPlayerProgress, the
// progress that grows. Expected values by hand from the disassembly. The
// font is the wave 17b test's ('W' 7 wide; line height 4), the shape a
// ShapeSpy::Sprite whose frame 0 is 10 by 1 (the frame plus 6: 7 high),
// side 0's flag a 4 by 3 surface found by name (usai.pcx). The progress
// numbers are exact in doubles (200 x 0.01 chops to 2 exactly).
// VERIFIES 0x642FF0
// VERIFIES 0x6430C0
// VERIFIES 0x6431C0
// VERIFIES 0x643230
// VERIFIES 0x6432C0
// VERIFIES 0x6433A0
// VERIFIES 0x6435B0
// VERIFIES 0x643D60
#include "runtime/fixes.h"
#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "ui/loadprogressmanager.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "w12u_shapespy.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4] = {7, 0xFE, 0x82, 0xFE};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'W'] = 1;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
PictureDict::Node * PictureBucket[1];

unsigned HashNothing(Wstring const &)
{
	return 0;
}

char screenWindow = 0;
int repaints = 0;
int clientRects = 0;

std::intptr_t Repaint(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == &screenWindow && message == 0xF) {
		++repaints;
	}
	return 0;
}

// DisplayClass::UpdatePrimarySurface asks GetClientRect first and stops on
// its 0: each call counts one Draw that got to the end.
int ClientRect(void *, LTRBStruct * rect)
{
	++clientRects;
	*rect = LTRBStruct{};
	return 0;
}

// Counts the whole copies made onto it (the load manager's slot 0 copies
// its progress surface onto DSurface::Hidden).
class CopyProbe final : public XSurface
{
public:
	CopyProbe() : XSurface(4, 4) {}
	bool CopyFromWhole(Surface * source, bool, bool) override
	{
		++Copies;
		Source = source;
		return true;
	}
	int Copies = 0;
	Surface * Source = nullptr;
};

struct World
{
	World()
	{
		MakeFont(Font);
		SavedFont = BitFont::Instance;
		BitFont::Instance = &Font;
		SavedHidden = DSurface::Hidden;
		DSurface::Hidden = &Probe;
		SavedSendMessage = Platform::SendMessageHandler;
		SavedClientRect = Platform::ClientRectHandler;
		Platform::SendMessageHandler = &Repaint;
		Platform::ClientRectHandler = &ClientRect;
		for (Word & pixel : UsaPixels) {
			pixel = 1;
		}
		Nodes[0].Key = "usai.pcx";
		Nodes[0].Value.Surface = &Usa;
		Screen.someSHP = Bar.Get();
		Screen.field_60 = false;
		Screen.hWnd = nullptr;
		Screen.TotalPlayers = 0;
		Screen.MainProgress = 200.0;
		NodeNameType::Array.Clear();
	}
	~World()
	{
		Pictures(false);
		PCX::LastFound.Surface = nullptr;
		Screen.someSHP = nullptr;
		Screen.LoadManager = nullptr;
		Platform::SendMessageHandler = SavedSendMessage;
		Platform::ClientRectHandler = SavedClientRect;
		DSurface::Hidden = SavedHidden;
		BitFont::Instance = SavedFont;
	}
	World(World const &) = delete;
	World & operator=(World const &) = delete;
	void Pictures(bool on)
	{
		PictureDict & dict = PCX::Instance.Pictures;
		PCX::LastFound.Surface = nullptr;
		if (on) {
			PictureBucket[0] = &Nodes[0];
			dict.Table = PictureBucket;
			dict.TableSize = 1;
			dict.TableBits = 0;
			dict.HashFunction = &HashNothing;
			dict.Count = 1;
		} else {
			dict.Table = nullptr;
			dict.TableSize = 0;
			dict.Count = 0;
			dict.HashFunction = nullptr;
		}
	}
	using Word = unsigned short;
	BitFont Font;
	BitFont * SavedFont = nullptr;
	CopyProbe Probe;
	Surface * SavedHidden = nullptr;
	std::intptr_t (*SavedSendMessage)(void *, unsigned, std::uintptr_t, std::intptr_t) = nullptr;
	int (*SavedClientRect)(void *, LTRBStruct *) = nullptr;
	ShapeSpy::Sprite Bar{20, 10, 1, 10};
	Word UsaPixels[12] = {};
	BSurface Usa{4, 3, 2, UsaPixels};
	Word TallPixels[4 * 20] = {};
	BSurface Tall{4, 20, 2, TallPixels};
	PictureDict::Node Nodes[1];
	ProgressScreenClass Screen;
};

void TestRowTop(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	w.Pictures(false);
	// The tallest of the frame plus 6 (7) and the line (4), plus 4: 11 a row.
	CheckIs("row top: row 0", screen.GetRowTop(100, 0, false), 100);
	CheckIs("row top: row 3", screen.GetRowTop(100, 3, false), 133);
	CheckIs("row top: row -1", screen.GetRowTop(100, -1, false), 89);
	// A flag wanted, none loaded: the same.
	CheckIs("row top: no flag loaded", screen.GetRowTop(5, 2, true), 27);
	// usai.pcx (4 x 3) is shorter than the frame: the same.
	w.Pictures(true);
	CheckIs("row top: a short flag", screen.GetRowTop(5, 2, true), 27);
	// A flag 20 high: 24 a row; without `withIcon` it is not asked.
	w.Nodes[0].Value.Surface = &w.Tall;
	PCX::LastFound.Surface = nullptr;
	CheckIs("row top: a tall flag", screen.GetRowTop(5, 2, true), 53);
	CheckIs("row top: a tall flag not wanted", screen.GetRowTop(5, 2, false), 27);
	w.Nodes[0].Value.Surface = &w.Usa;
	PCX::LastFound.Surface = nullptr;
	// A tall frame (12: 18 with the 6) and a taller line (30: 34 a row).
	w.Bar.Frame(0, 0, 0, 10, 12);
	CheckIs("row top: a tall frame", screen.GetRowTop(0, 1, true), 22);
	w.Font.LineHeight = 30;
	CheckIs("row top: a tall line", screen.GetRowTop(0, 2, true), 68);
	// The line equal to the tallest: the same height either way.
	w.Font.LineHeight = 18;
	CheckIs("row top: the line as tall as the frame", screen.GetRowTop(1, 1, true), 23);
	w.Font.LineHeight = 4;
	w.Bar.Frame(0, 0, 0, 10, 1);
	// Integer arithmetic wraps (imul, add).
	CheckIs("row top: wraps", screen.GetRowTop(0x7FFFFFFF, 1, false), static_cast<int>(0x8000000Au));
	w.Pictures(false);
}

// Wave 26 batch B03: where a row's frame, flag and text start (halved
// toward zero), and the flag's copy without a hidden surface.
void TestRowParts(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	w.Pictures(false);
	// The frame plus 6 (7) the tallest; the frame 1, the line 4.
	CheckIs("frame top: (7 - 1 - 2) / 2", screen.GetFrameTop(false), 2);
	CheckIs("icon top: no flag, (7 + 4) / 2", screen.GetIconTop(false), 5);
	CheckIs("text top: (7 + 4 - 4) / 2", screen.GetTextTop(false), 3);
	// usai.pcx (4 x 3): asked again by GetIconTop even when not wanted.
	w.Pictures(true);
	CheckIs("icon top: the flag asked again, (11 - 3) / 2", screen.GetIconTop(false), 4);
	CheckIs("frame top: a short flag", screen.GetFrameTop(true), 2);
	// A flag 20 high makes the row.
	w.Nodes[0].Value.Surface = &w.Tall;
	PCX::LastFound.Surface = nullptr;
	CheckIs("frame top: a tall flag, (20 - 1 - 2) / 2", screen.GetFrameTop(true), 8);
	CheckIs("icon top: a tall flag, (24 - 20) / 2", screen.GetIconTop(true), 2);
	CheckIs("text top: a tall flag, (24 - 4) / 2", screen.GetTextTop(true), 10);
	CheckIs("icon top: not wanted, (11 - 20) / 2 toward zero", screen.GetIconTop(false), -4);
	CheckIs("frame top: not wanted", screen.GetFrameTop(false), 2);
	// A taller line (30).
	w.Font.LineHeight = 30;
	CheckIs("text top: the line the tallest, (34 - 30) / 2", screen.GetTextTop(true), 2);
	CheckIs("frame top: the line the tallest, (30 - 1 - 2) / 2", screen.GetFrameTop(false), 13);
	w.Font.LineHeight = 4;
	w.Nodes[0].Value.Surface = &w.Usa;
	PCX::LastFound.Surface = nullptr;
	// No hidden surface: nothing copied.
	Surface * const hidden = DSurface::Hidden;
	DSurface::Hidden = nullptr;
	ProgressScreenClass::DrawFlag(3, 4, &w.Usa);
	DSurface::Hidden = hidden;
	CheckIs("flag: nothing copied without a hidden surface", w.Probe.Copies, 0);
	w.Pictures(false);
}

void TestAddProgress(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	screen.PlayerProgresses[0] = 0.0;
	screen.PlayerProgresses[1] = 0.0;
	screen.hWnd = &screenWindow;
	screen.field_60 = false;
	screen.LoadManager = nullptr;
	repaints = 0;
	clientRects = 0;

	// 10 per cent of 200 added: 20, then 40; each change repaints.
	screen.AddPlayerProgress(1, 10.0, -1, -1);
	Check("add: 20", screen.PlayerProgresses[1] == 20.0 && screen.PlayerProgresses[0] == 0.0);
	CheckIs("add: repainted", repaints, 1);
	screen.AddPlayerProgress(1, 10.0, -1, -1);
	Check("add: 40", screen.PlayerProgresses[1] == 40.0);
	CheckIs("add: repainted again", repaints, 2);
	// Nothing added: unchanged, no repaint.
	screen.AddPlayerProgress(1, 0.0, -1, -1);
	CheckIs("add: unchanged, no repaint", repaints, 2);
	// Past the whole: the whole; once there, more changes nothing.
	screen.AddPlayerProgress(1, 90.0, -1, -1);
	Check("add: kept at the whole", screen.PlayerProgresses[1] == 200.0);
	CheckIs("add: repainted at the whole", repaints, 3);
	screen.AddPlayerProgress(1, 5.0, -1, -1);
	Check("add: still the whole", screen.PlayerProgresses[1] == 200.0);
	CheckIs("add: at the whole, no repaint", repaints, 3);
	// A negative share takes away.
	screen.AddPlayerProgress(1, -50.0, -1, -1);
	Check("add: taken away", screen.PlayerProgresses[1] == 100.0);
	CheckIs("add: taken away, repainted", repaints, 4);
	CheckIs("add: no Draw in a window", clientRects, 0);

	// No window: Draw(x, y), which (running, with its shape, no players)
	// shows Hidden; not running, Draw does nothing.
	screen.hWnd = nullptr;
	screen.AddPlayerProgress(0, 10.0, 3, 4);
	Check("add: no window, 20", screen.PlayerProgresses[0] == 20.0);
	CheckIs("add: Draw not running", clientRects, 0);
	screen.field_60 = true;
	screen.AddPlayerProgress(0, 10.0, 3, 4);
	CheckIs("add: Draw shown", clientRects, 1);
	screen.AddPlayerProgress(0, 0.0, 3, 4);
	CheckIs("add: unchanged, no Draw", clientRects, 1);
	CheckIs("add: no repaint without a window", repaints, 4);

	// The load manager is told on every call, changed or not, running or
	// not (slot 0, 0x11AE: its progress surface copied onto Hidden).
	BSurface progressSurface(2, 2);
	LoadProgressManager manager;
	manager.ProgressSurface = &progressSurface;
	screen.LoadManager = &manager;
	screen.hWnd = &screenWindow;
	screen.field_60 = false;
	screen.AddPlayerProgress(0, 10.0, -1, -1);
	Check("add: told", w.Probe.Copies == 1 && w.Probe.Source == &progressSurface && repaints == 5);
	screen.AddPlayerProgress(0, 0.0, -1, -1);
	Check("add: unchanged, told all the same", w.Probe.Copies == 2 && repaints == 5);
	screen.field_60 = true;
	screen.AddPlayerProgress(0, 0.0, -1, -1);
	Check("add: running, told", w.Probe.Copies == 3 && repaints == 5);
	Check("add: player 0 at 60", screen.PlayerProgresses[0] == 60.0);
	manager.ProgressSurface = nullptr;
	screen.LoadManager = nullptr;
	screen.hWnd = nullptr;
	screen.field_60 = false;
}

} // namespace

int main()
{
	{
		World w;
		TestRowTop(w);
		TestRowParts(w);
		TestAddProgress(w);
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
