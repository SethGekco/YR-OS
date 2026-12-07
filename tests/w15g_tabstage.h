#pragma once

// Wave 15g: the map object's tab layer is converted (TabClass::Draw
// 0x6D0A20, SidebarClass::Draw 0x6A6C30, PowerClass::Draw 0x63FB20,
// SidebarClass::BlitSidebar 0x6A70E0), so tests that render the map object
// (GScreenClass::Render and its callers) run it. This stage gives it what
// it reads and the art loader (0x72FA10, not converted) would have made:
// zero rectangles for the bottom strip and the command bar pieces (no
// shapes, so nothing is drawn), a real sidebar surface when the test has
// none, an empty shape (no frames) for each of the three sidebar
// background pieces (SidebarClass::GDIShapes) and a sidebar palette
// (FileSystem::SIDEBAR_PAL, a ShapeSpy palette of recorders) when the test
// has none, for a sidebar that is shown and must redraw its background.
// The radar's drawing (RadarClass::Draw 0x653100, converted in wave 18b)
// runs on the quiet radar of tests/w18u_radarspy.h, which reports each
// call: with the sidebar inactive (IsSidebarActive false, as in these
// tests) it is drawn with TabClass::Draw's own `full`, which `onRadar`
// receives (with it shown, with SidebarClass::Draw's).
// StripClass::Draw (0x6A9540) runs since wave 15b; a strip that may not
// draw (AllowedToDraw clear) draws nothing.
// The game always has a font (the executable measures the counter text
// through BitFont::Instance unchecked); a test that sets none gets an empty
// one (no font data, no default glyph), so the counter text measures 0 and
// draws nothing.

#include "w12u_shapespy.h"
#include "w18u_radarspy.h"

#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "radar/radarclass.h"
#include "sidebar/sidebarclass.h"

#include <functional>
#include <utility>

struct W15gTabStage
{
	explicit W15gTabStage(std::function<void(bool)> onRadar = nullptr)
		: OnRadar(std::move(onRadar))
		, Radar([this](bool full) {
			if (OnRadar) {
				OnRadar(full);
			}
		})
	{
		SavedStrip = DisplayClass::BottomStripRect;
		SavedC60 = TabClass::unknown_B0FC60;
		SavedC64 = TabClass::unknown_B0FC64;
		SavedC68 = TabClass::unknown_B0FC68;
		SavedC6C = TabClass::unknown_B0FC6C;
		SavedSidebar = DSurface::Sidebar;
		DisplayClass::BottomStripRect = &Strip;
		TabClass::unknown_B0FC60 = &Piece;
		TabClass::unknown_B0FC64 = &Piece;
		TabClass::unknown_B0FC68 = &Piece;
		TabClass::unknown_B0FC6C = &Piece;
		if (DSurface::Sidebar == nullptr) {
			DSurface::Sidebar = &SidebarSurface;
		}
		for (int i = 0; i < 3; ++i) {
			SavedGDI[i] = SidebarClass::GDIShapes[i];
			if (SidebarClass::GDIShapes[i] == nullptr) {
				SidebarClass::GDIShapes[i] = &EmptyShape;
			}
		}
		SavedPal = FileSystem::SIDEBAR_PAL;
		if (FileSystem::SIDEBAR_PAL == nullptr) {
			FileSystem::SIDEBAR_PAL = SidebarPal.Get();
		}
		SavedFont = BitFont::Instance;
		if (BitFont::Instance == nullptr) {
			BitFont::Instance = &EmptyFont;
		}
	}

	~W15gTabStage()
	{
		DisplayClass::BottomStripRect = SavedStrip;
		TabClass::unknown_B0FC60 = SavedC60;
		TabClass::unknown_B0FC64 = SavedC64;
		TabClass::unknown_B0FC68 = SavedC68;
		TabClass::unknown_B0FC6C = SavedC6C;
		DSurface::Sidebar = SavedSidebar;
		for (int i = 0; i < 3; ++i) {
			SidebarClass::GDIShapes[i] = SavedGDI[i];
		}
		FileSystem::SIDEBAR_PAL = SavedPal;
		if (BitFont::Instance == &EmptyFont) {
			BitFont::Instance = SavedFont;
		}
	}

	W15gTabStage(W15gTabStage const &) = delete;
	W15gTabStage & operator=(W15gTabStage const &) = delete;

	std::function<void(bool)> OnRadar;
	RectangleStruct Strip{};
	RectangleStruct Piece{};
	BSurface SidebarSurface{8, 8};
	SHPStruct EmptyShape{};
	ShapeSpy::Palette SidebarPal;
	BitFont EmptyFont;
	BitFont * SavedFont = nullptr;
	void * SavedGDI[3] = {};
	ConvertClass * SavedPal = nullptr;
	W18uRadar::Spy Radar;
	RectangleStruct * SavedStrip = nullptr;
	RectangleStruct * SavedC60 = nullptr;
	RectangleStruct * SavedC64 = nullptr;
	RectangleStruct * SavedC68 = nullptr;
	RectangleStruct * SavedC6C = nullptr;
	Surface * SavedSidebar = nullptr;
};
