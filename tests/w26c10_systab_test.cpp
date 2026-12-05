// The owner-drawn tab control's window procedure (wave 26, w26c10).
// Expected values by hand from the disassembly: the messages' answers and
// calls (TCM_* sent, the procedure's calls, the validations, in order);
// for WM_PAINT the places of the panel's frame (tab 0's height and 3 under
// the display rectangle's top) and of each tab's pieces (moved left by up
// to 6, the middle between two tab_tlu widths, the ends keyed magenta),
// in the order 2, 0, 1 (selected last), checked pixel by pixel by hand
// and against a twin surface the same verified helpers draw on in the
// executable's order (CopyDimmedBackground 0x6214B0's picture, XSurface's
// CopyFromPart 0x7BBB90, TileToSurface 0x6BA3E0, BlitToSurface
// 0x6BA580). The text's box and colour are BitFont's after each
// DrawWideText, caught at the next TCM_GETITEMA.
// VERIFIES 0x6137D0
// VERIFIES 0x613A90
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

using W25wOd::Check;

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

void Poke(Surface & surface, int x, int y, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	std::memcpy(pixels + (y * surface.GetWidth() + x) * 2, &color, 2);
	surface.Unlock();
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

std::string Box(LTRBStruct const & box)
{
	return std::to_string(box.Left) + "," + std::to_string(box.Top) + "," + std::to_string(box.Right) + ","
		+ std::to_string(box.Bottom);
}

// Magenta in 5-6-5 (W25wOd::Reset's shifts).
constexpr unsigned short Key = 0xF81F;

// ---- the pieces --------------------------------------------------------------

struct Piece
{
	char const * Name;
	int Width;
	int Height;
	unsigned short Color;
	BSurface * Surface;
};

Piece pieces[] = {
	{"tab_fml.pcx", 3, 2, 0x1001, nullptr},
	{"tab_fmr.pcx", 3, 2, 0x1002, nullptr},
	{"tab_ftm.pcx", 2, 2, 0x1003, nullptr},
	{"tab_fbm.pcx", 2, 2, 0x1004, nullptr},
	{"tab_ftl.pcx", 4, 4, 0x1005, nullptr},
	{"tab_ftr.pcx", 4, 4, 0x1006, nullptr},
	{"tab_fbl.pcx", 4, 4, 0x1007, nullptr},
	{"tab_fbr.pcx", 4, 4, 0x1008, nullptr},
	{"tab_tlu.pcx", 5, 20, 0x2001, nullptr}, // the selected tab's left end and every tab's end width
	{"tab_tld.pcx", 5, 20, 0x2002, nullptr},
	{"tab_tru.pcx", 5, 20, 0x2003, nullptr},
	{"tab_trd.pcx", 5, 20, 0x2004, nullptr},
	{"tab_tmu.pcx", 2, 20, 0x2005, nullptr},
	{"tab_tmd.pcx", 2, 20, 0x2006, nullptr},
};

BSurface * PieceOf(char const * name)
{
	for (Piece & piece : pieces) {
		if (std::strcmp(piece.Name, name) == 0) {
			return piece.Surface;
		}
	}
	return nullptr;
}

void LoadPieces()
{
	for (Piece & piece : pieces) {
		piece.Surface = new BSurface(piece.Width, piece.Height);
		Fill(*piece.Surface, piece.Color);
		PCX::Entry entry;
		entry.Surface = piece.Surface;
		PCX::Instance.Pictures.Insert(Wstring(piece.Name), entry);
	}
	// tab_tlu's corner keyed out.
	Poke(*PieceOf("tab_tlu.pcx"), 0, 0, Key);
}

void Unload(char const * name)
{
	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring(name), &out);
}

void FreePieces()
{
	for (Piece & piece : pieces) {
		Unload(piece.Name);
		delete piece.Surface;
		piece.Surface = nullptr;
	}
}

// ---- the tab control's answers ------------------------------------------------

struct TabWorld
{
	std::vector<LTRBStruct> Tabs;
	int Selected = 1;
	// What TCM_GETITEMA found (one per call) and the font's state then.
	std::vector<std::string> Asked;
	std::vector<std::string> Seen;
	char Moved[16] = "Moved";
};

TabWorld world;
BitFont * font = nullptr;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::string line = "send " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam);
	if (message == 0x1329) {
		line += " " + W19a::Hex(static_cast<std::uintptr_t>(lParam));
	}
	W19a::Log.push_back(line);
	switch (message) {
	case 0x1304: // TCM_GETITEMCOUNT
		return static_cast<std::intptr_t>(world.Tabs.size());
	case 0x130B: // TCM_GETCURSEL
		return world.Selected;
	case 0x130A: { // TCM_GETITEMRECT
		if (wParam >= world.Tabs.size()) {
			return 0;
		}
		*reinterpret_cast<LTRBStruct *>(lParam) = world.Tabs[wParam];
		return 1;
	}
	case 0x1305: { // TCM_GETITEMA
		auto * const item = reinterpret_cast<OwnerDraw::TabItemA *>(lParam);
		std::string asked = std::to_string(item->Mask) + " " + std::to_string(item->State) + " "
			+ std::to_string(item->StateMask) + " " + std::to_string(item->TextMax) + " "
			+ std::to_string(item->Image) + " " + std::to_string(item->Param) + " "
			+ (item->Text == OwnerDraw::SysTabItemText ? "buffer " : "other ") + item->Text;
		world.Asked.push_back(asked);
		std::string seen = Box(font->Bounds) + " " + W19a::Hex(font->Color) + " ";
		for (WideChar const * at = OwnerDraw::SysTabItemWideText; *at != 0; ++at) {
			seen += static_cast<char>(*at);
		}
		world.Seen.push_back(seen);
		if (wParam == 0) {
			std::strcpy(item->Text, "Tab0");
		} else if (wParam == 1) {
			// The control hands its own text (the pointer moved).
			item->Text = world.Moved;
		}
		// Tab 2 leaves "Title".
		return 1;
	}
	default:
		return 0;
	}
}

std::intptr_t Send(void * tab, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::SysTabHandlerProc(tab, message, wParam, lParam);
}

struct Stage
{
	Stage()
	{
		W25wOd::Reset();
		Platform::SendMessageHandler = Answer;
		Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
			std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
			W19a::Log.push_back("call " + W19a::Hex(procedure) + " " + W19a::Name(window) + " " + W19a::Hex(message) + " "
				+ W19a::Hex(wParam));
			return 0x77;
		};
		W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
		dialog = W19a::Handle(0);
		W19a::Add(dialog, "SysTabControl32", 0, W19a::Box(10, 20, 150, 60));
		tab = W19a::Handle(1);
		OwnerDrawDialogElement * const above = W25wOd::Enter(dialog, 0xB);
		parentPicture = new BSurface(200, 100);
		Fill(*parentPicture, 0x4208);
		above->CacheSurface = parentPicture;
		element = W25wOd::Enter(tab, 0xA);
		element->Font = font;
		world = TabWorld{};
		world.Tabs = {LTRBStruct{2, 2, 50, 22}, LTRBStruct{50, 2, 100, 22}, LTRBStruct{100, 2, 140, 22}};
		count = OwnerDraw::CacheSurfaceCount;
	}
	~Stage()
	{
		if (OwnerDrawDialogElement * const entry = OwnerDraw::Dialogs.Find(tab)) {
			delete entry->CacheSurface;
			entry->CacheSurface = nullptr;
		}
		OwnerDraw::Dialogs.Find(dialog)->CacheSurface = nullptr;
		delete parentPicture;
		OwnerDraw::CacheSurfaceCount = count;
		W25wOd::Uninstall();
	}
	void * dialog = nullptr;
	void * tab = nullptr;
	OwnerDrawDialogElement * element = nullptr;
	BSurface * parentPicture = nullptr;
	int count = 0;
};

// ---- the cases ---------------------------------------------------------------

void TestMessages()
{
	Stage stage;
	void * const tab = stage.tab;

	// WM_ERASEBKGND 1, WM_NCPAINT 0, nothing else.
	Check(Send(tab, 0x14, 0, 0) == 1 && Send(tab, 0x85, 0, 0) == 0 && W19a::Log.empty(), "0x14: 1, 0x85: 0");
	// Without an old procedure: 0, none called.
	Check(Send(tab, 0x200, 5, 0) == 0 && W19a::Log.empty(), "no old procedure: 0, no call");

	OwnerDraw::DialogProcs.Insert(tab, std::uintptr_t{0x4321});
	Check(Send(tab, 0x200, 5, 0) == 0x77 && W19a::Since(0) == "call 0x4321 w1 0x200 0x5\n",
		"other messages: the old procedure's answer");
	W19a::Log.clear();
	Check(Send(tab, 0x15, 0, 0) == 0x77 && Send(tab, 0x86, 0, 0) == 0x77 && Send(tab, 0x10, 0, 0) == 0x77
			&& W19a::Since(0) == "call 0x4321 w1 0x15 0x0\ncall 0x4321 w1 0x86 0x0\ncall 0x4321 w1 0x10 0x0\n",
		"0x15, 0x86, 0x10: the old procedure");
	W19a::Log.clear();

	// 0x497: TCM_SETITEMSIZE 0x59 wide, tab_tlu's 20 less 1 high, then
	// the old procedure.
	LoadPieces();
	Check(Send(tab, 0x497, 0, 0) == 0x77
			&& W19a::Since(0) == "send w1 0x1329 0x0 0x130059\ncall 0x4321 w1 0x497 0x0\n",
		"0x497: the tabs' size, then the old procedure");
	W19a::Log.clear();
	if constexpr (Fixes::Enabled) {
		// FIX SysTabNoCorner: no tab_tlu, no size sent.
		Unload("tab_tlu.pcx");
		Check(Send(tab, 0x497, 0, 0) == 0x77 && W19a::Since(0) == "call 0x4321 w1 0x497 0x0\n",
			"FIX SysTabNoCorner: 0x497 without tab_tlu sends no size");
		W19a::Log.clear();
	}
	FreePieces();
}

void TestPaint()
{
	static BitFont theFont;
	font = &theFont;
	unsigned const savedPrimary = OwnerDraw::PrimaryTextColor;
	unsigned const savedTab = OwnerDraw::SelectedTabTextColor;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF; // 0xFFFF
	OwnerDraw::SelectedTabTextColor = 0x000000FF; // 0xF800
	Stage stage;
	void * const tab = stage.tab;
	OwnerDraw::DialogProcs.Insert(tab, std::uintptr_t{0x4321});
	LoadPieces();

	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	Check(Send(tab, 0xF, 0, 0) == 0, "paint: 0");
	Check(W19a::Since(0)
			== "send w1 0x1304 0x0\n"
			   "send w1 0x130A 0x0\n"
			   "send w1 0x130A 0x0\n"
			   "validate w1 all\n"
			   "send w1 0x130B 0x0\n"
			   "send w1 0x130A 0x2\n"
			   "send w1 0x1305 0x2\n"
			   "validate w1 100,2,140,22\n"
			   "send w1 0x130A 0x3\n"
			   "send w1 0x130A 0x0\n"
			   "send w1 0x1305 0x0\n"
			   "validate w1 2,2,50,22\n"
			   "send w1 0x130A 0x1\n"
			   "send w1 0x1305 0x1\n"
			   "validate w1 50,2,100,22\n"
			   "validate w1 all\n",
		"paint: the calls in order, no old procedure");
	// Each TCM_GETITEMA: TCIF_TEXT, 0x40 characters into the buffer
	// holding "Title".
	Check(world.Asked.size() == 3 && world.Asked[0] == "1 0 0 64 0 0 buffer Title"
			&& world.Asked[1] == "1 0 0 64 0 0 buffer Title" && world.Asked[2] == "1 0 0 64 0 0 buffer Title",
		"paint: TCM_GETITEMA's request");
	// The text drawn for tab 2 ("Title" left) in its box (6 below its
	// top) in the colour of the others; tab 0's "Tab0".
	Check(world.Seen.size() == 3 && world.Seen[1] == "104,28,150,42 0xF800 Title"
			&& world.Seen[2] == "10,28,60,42 0xF800 Tab0",
		"paint: the tabs not selected: box, colour, text");
	// The selected tab last: the control's own text copied in, the
	// primary colour.
	Check(Box(theFont.Bounds) == "54,28,110,42" && theFont.Color == 0xFFFF
			&& std::strcmp(OwnerDraw::SysTabItemText, "Moved") == 0
			&& std::char_traits<WideChar>::compare(OwnerDraw::SysTabItemWideText, u"Moved", 6) == 0,
		"paint: the selected tab's text: box, colour, text");

	// The panel's picture: made at the client size plus one.
	OwnerDrawDialogElement * const element = OwnerDraw::Dialogs.Find(tab);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 151 && picture->GetHeight() == 61
			&& OwnerDraw::CacheSurfaceCount == stage.count + 1,
		"paint: the panel's picture made");

	// The twin: the panel (from the picture at 0, 23), the frame, the tabs.
	{
		RectangleStruct const panel{10, 43, 150, 37};
		RectangleStruct const from{0, 23, 150, 37};
		twin.CopyFromPart(&panel, picture, &from, false, true);
		auto tile = [&](char const * name, RectangleStruct const & place) {
			PCX::Instance.TileToSurface(&place, &twin, PieceOf(name), 0, 0);
		};
		auto copy = [&](char const * name, int x, int y) {
			BSurface * const piece = PieceOf(name);
			RectangleStruct const place{x, y, piece->GetWidth(), piece->GetHeight()};
			RectangleStruct const all{0, 0, piece->GetWidth(), piece->GetHeight()};
			twin.CopyFromPart(&place, piece, &all, false, true);
		};
		auto blit = [&](char const * name, int x, int y) {
			BSurface * const piece = PieceOf(name);
			RectangleStruct const place{x, y, piece->GetWidth(), piece->GetHeight()};
			PCX::Instance.BlitToSurface(&place, &twin, piece, Key);
		};
		tile("tab_fml.pcx", RectangleStruct{10, 43, 3, 37});
		tile("tab_fmr.pcx", RectangleStruct{157, 43, 3, 37});
		tile("tab_ftm.pcx", RectangleStruct{10, 43, 150, 2});
		tile("tab_fbm.pcx", RectangleStruct{10, 78, 150, 2});
		copy("tab_ftl.pcx", 10, 43);
		copy("tab_ftr.pcx", 156, 43);
		copy("tab_fbl.pcx", 10, 76);
		copy("tab_fbr.pcx", 156, 76);
		// Tab 2: {104, 22, 46, 20}.
		tile("tab_tmd.pcx", RectangleStruct{109, 22, 36, 20});
		blit("tab_tld.pcx", 104, 22);
		blit("tab_trd.pcx", 145, 22);
		// Tab 0: {10, 22, 50, 20} (2 left of its left end only).
		tile("tab_tmd.pcx", RectangleStruct{15, 22, 40, 20});
		blit("tab_tld.pcx", 10, 22);
		blit("tab_trd.pcx", 55, 22);
		// Tab 1, selected: {54, 22, 56, 20}.
		tile("tab_tmu.pcx", RectangleStruct{59, 22, 46, 20});
		blit("tab_tlu.pcx", 54, 22);
		blit("tab_tru.pcx", 105, 22);
	}
	Check(Same(screen, twin), "paint: the screen as the twin");

	// By hand: the frame.
	Check(PixelAt(screen, 10, 43) == 0x1005 && PixelAt(screen, 13, 46) == 0x1005 && PixelAt(screen, 14, 43) == 0x1003
			&& PixelAt(screen, 10, 47) == 0x1001 && PixelAt(screen, 12, 75) == 0x1001 && PixelAt(screen, 159, 50) == 0x1002
			&& PixelAt(screen, 157, 50) == 0x1002 && PixelAt(screen, 156, 50) != 0x1002 && PixelAt(screen, 155, 43) == 0x1003
			&& PixelAt(screen, 156, 43) == 0x1006 && PixelAt(screen, 12, 79) == 0x1007 && PixelAt(screen, 80, 78) == 0x1004
			&& PixelAt(screen, 80, 79) == 0x1004 && PixelAt(screen, 159, 79) == 0x1008 && PixelAt(screen, 80, 45) != 0x1003,
		"paint: the frame's places");
	// The panel's inside: the picture's pixel; nothing above it (42) or
	// past the display rectangle.
	Check(PixelAt(screen, 80, 60) == PixelAt(*picture, 70, 40) && PixelAt(screen, 80, 60) != 0x7BEF
			&& PixelAt(screen, 80, 42) == 0x7BEF && PixelAt(screen, 160, 60) == 0x7BEF && PixelAt(screen, 80, 80) == 0x7BEF
			&& PixelAt(screen, 9, 60) == 0x7BEF,
		"paint: the panel, nothing past it");
	// The tabs: 2, then 0, then the selected 1 over both; tab_tlu's keyed
	// corner shows tab 0's middle under it.
	Check(PixelAt(screen, 10, 22) == 0x2002 && PixelAt(screen, 14, 41) == 0x2002 && PixelAt(screen, 15, 22) == 0x2006
			&& PixelAt(screen, 54, 22) == 0x2006 && PixelAt(screen, 55, 22) == 0x2001 && PixelAt(screen, 54, 23) == 0x2001
			&& PixelAt(screen, 58, 41) == 0x2001 && PixelAt(screen, 59, 22) == 0x2005 && PixelAt(screen, 104, 30) == 0x2005
			&& PixelAt(screen, 105, 22) == 0x2003 && PixelAt(screen, 109, 41) == 0x2003 && PixelAt(screen, 110, 22) == 0x2006
			&& PixelAt(screen, 144, 22) == 0x2006 && PixelAt(screen, 145, 22) == 0x2004 && PixelAt(screen, 149, 41) == 0x2004
			&& PixelAt(screen, 150, 22) == 0x7BEF && PixelAt(screen, 80, 21) == 0x7BEF && PixelAt(screen, 9, 30) == 0x7BEF,
		"paint: the tabs' places and order");

	// The picture kept on the next paint; tab 0 selected: drawn last
	// from tab 1 on, 'u' now for tab 0 (from the display's left: no
	// room to move it left).
	world.Selected = 0;
	world.Asked.clear();
	world.Seen.clear();
	W19a::Log.clear();
	Check(Send(tab, 0xF, 0, 0) == 0 && OwnerDraw::Dialogs.Find(tab)->CacheSurface == picture
			&& OwnerDraw::CacheSurfaceCount == stage.count + 1,
		"paint again: the picture kept");
	Check(W19a::Since(4)
			== "send w1 0x130B 0x0\n"
			   "send w1 0x130A 0x1\n"
			   "send w1 0x1305 0x1\n"
			   "validate w1 50,2,100,22\n"
			   "send w1 0x130A 0x2\n"
			   "send w1 0x1305 0x2\n"
			   "validate w1 100,2,140,22\n"
			   "send w1 0x130A 0x3\n"
			   "send w1 0x130A 0x0\n"
			   "send w1 0x1305 0x0\n"
			   "validate w1 2,2,50,22\n"
			   "validate w1 all\n",
		"paint again: from tab 1 on, tab 0 last");
	// (10, 22): tab_tlu's keyed corner leaves the last paint's tab_tld.
	Check(PixelAt(screen, 10, 22) == 0x2002 && PixelAt(screen, 10, 23) == 0x2001 && PixelAt(screen, 15, 22) == 0x2005
			&& PixelAt(screen, 55, 22) == 0x2003 && PixelAt(screen, 59, 22) == 0x2003 && PixelAt(screen, 60, 22) == 0x2006
			&& PixelAt(screen, 105, 22) == 0x2002 && PixelAt(screen, 103, 22) == 0x2006 && Box(theFont.Bounds) == "10,28,60,42" && theFont.Color == 0xFFFF,
		"paint again: tab 0 selected, over tab 1");

	if constexpr (Fixes::Enabled) {
		// FIX SysTabNoCorner: without tab_tlu the middle spans the tab
		// (its ends 0 wide) and the selected tab has no left end.
		Unload("tab_tlu.pcx");
		Fill(screen, 0x7BEF);
		Check(Send(tab, 0xF, 0, 0) == 0, "FIX SysTabNoCorner: painted");
		Check(PixelAt(screen, 10, 22) == 0x2005 && PixelAt(screen, 59, 22) == 0x2003
				&& PixelAt(screen, 54, 22) == 0x2005 && PixelAt(screen, 60, 22) == 0x2006,
			"FIX SysTabNoCorner: the middle over the whole tab");
		PCX::Entry entry;
		entry.Surface = PieceOf("tab_tlu.pcx");
		PCX::Instance.Pictures.Insert(Wstring("tab_tlu.pcx"), entry);

		// FIX SysTabPaintLoop: no selection, the tabs drawn twice round,
		// then the paint ends.
		world.Selected = -1;
		world.Asked.clear();
		W19a::Log.clear();
		Check(Send(tab, 0xF, 0, 0) == 0 && world.Asked.size() == 6
				&& W19a::Log.back() == "validate w1 all" && W19a::Log[W19a::Log.size() - 2] == "send w1 0x130A 0x3",
			"FIX SysTabPaintLoop: no selection ends after one wrap");
		// No tabs: tab 0's rectangle missing ends it at once (the panel at
		// 3 below the top: tab 0's rectangle zero).
		world.Tabs.clear();
		world.Selected = 0;
		world.Asked.clear();
		W19a::Log.clear();
		Check(Send(tab, 0xF, 0, 0) == 0 && world.Asked.empty()
				&& W19a::Since(4) == "send w1 0x130B 0x0\nsend w1 0x130A 0x1\nsend w1 0x130A 0x0\nvalidate w1 all\n",
			"FIX SysTabPaintLoop: no tabs ends at tab 0");
	}

	FreePieces();
	DSurface::Alternate = savedAlternate;
	OwnerDraw::PrimaryTextColor = savedPrimary;
	OwnerDraw::SelectedTabTextColor = savedTab;
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c10_systab: ok\n");
	return 0;
}
