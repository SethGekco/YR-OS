#pragma once
// Not a test: what the tests that reach the side art's loader
// (OwnerDraw::Load_Side_Art, 0x72F350, real since wave 18a) through
// Game::Prepare_Side_Mixfiles need.
//
// The twenty shapes it may read, each an 8-byte SHP header (the type, the
// given width and height, one frame) written into the current directory:
// the mix cache's Retrieve answers a shape reference that read that header,
// and the layout (0x72FC60) reads the sizes unchecked (a missing shape
// faults the executable there). The palettes are not written
// (ConvertClass::CreateFromFile then leaves them null). The cache keeps a
// shape's reference by name; Forget() drops the names from the tree
// (MixFileClass::Forget_Cached, 0x5B4270) so that new sizes are read.
//
// The side the text colour was set for (OwnerDraw::Set_Side_Color,
// 0x72F440) is told by the colour: MarkColors gives the three sides' colours
// blue channels 1, 2 and 3 and the colour itself 0xFF; ColorSide() answers
// 0, 1 or 2 for "other" and -1 for anything else.
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/cctooltip.h"
#include "ui/ownerdraw.h"

namespace W18aSideArt {

inline char const * const Names[20] = {"SIDEBTTN.SHP", "BKGDSM.SHP", "BKGDMD.SHP", "BKGDLG.SHP", "CREDITS.SHP",
	"TOP.SHP", "RADAR.SHP", "SIDE1.SHP", "SIDE2.SHP", "SIDE2B.SHP", "SIDE3.SHP", "ADDON.SHP", "LSPACER.SHP",
	"LENDCAP.SHP", "BTTNBKGD.SHP", "RENDCAP.SHP", "BKGDMDY.SHP", "BKGDSMY.SHP", "BKGDLGY.SHP", "RADARY.SHP"};

inline void WriteShape(char const * name, int width, int height)
{
	unsigned char header[8] = {0, 0, static_cast<unsigned char>(width), static_cast<unsigned char>(width >> 8),
		static_cast<unsigned char>(height), static_cast<unsigned char>(height >> 8), 1, 0};
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(header, sizeof(header));
	file.Close();
}

// The radar's two buttons, which RadarClass::Init_For_House (0x652E90)
// loads when the side's mixfiles reach it: it reads their sizes unchecked
// (a missing shape faults the executable there, FIX RadarButtonNoShape).
inline char const * const RadarButtons[2] = {"DIPLOBTN.SHP", "OPTBTN.SHP"};

// The command bar's first button, whose size TabClass::Load_Command_Bar
// (0x6D02B0) reads unchecked (a missing shape faults the executable
// there, FIX TabButtonShapeMissing); the game's side archives always have
// it.
inline char const * const CommandButton = "Button00.SHP";

// Every shape `width` by `height`, the radar's buttons and the command
// bar's first button too.
inline void WriteAll(int width, int height)
{
	for (char const * name : Names) {
		WriteShape(name, width, height);
	}
	for (char const * name : RadarButtons) {
		WriteShape(name, width, height);
	}
	WriteShape(CommandButton, width, height);
}

inline void Forget()
{
	for (char const * name : Names) {
		MixFileClass::Forget_Cached(name);
	}
	for (char const * name : RadarButtons) {
		MixFileClass::Forget_Cached(name);
	}
	MixFileClass::Forget_Cached(CommandButton);
}

// Wave 18g: TabClass::Load_Command_Bar (0x6D02B0) is real, so the side's
// mixfiles reach SidebarClass::Init_For_House, which remakes the sidebar's
// and the observer's drawers from the side art's palettes (read unchecked)
// over DSurface::Primary. WritePalettes writes those two palettes
// (SIDEBAR.PAL, OBSERVER.PAL; 768 bytes, entry i = (i, i, i) / 4 in six
// bits), which ConvertClass::CreateFromFile turns into drawers over
// DSurface::Alternate; Surfaces lends both screen surfaces (a 16 by 16
// BSurface each, on the heap) while either is null.
inline char const * const Palettes[2] = {"SIDEBAR.PAL", "OBSERVER.PAL"};

inline void WritePalettes()
{
	unsigned char bytes[768];
	for (int i = 0; i < 768; ++i) {
		bytes[i] = static_cast<unsigned char>((i / 3) >> 2);
	}
	for (char const * name : Palettes) {
		RawFileClass file(name);
		file.Open(FileAccessMode::Write);
		file.WriteBytes(bytes, sizeof(bytes));
		file.Close();
	}
}

struct Surfaces
{
	Surfaces() : SavedPrimary(DSurface::Primary), SavedAlternate(DSurface::Alternate)
	{
		if (DSurface::Primary == nullptr) {
			LentPrimary = new BSurface(16, 16);
			DSurface::Primary = LentPrimary;
		}
		if (DSurface::Alternate == nullptr) {
			LentAlternate = new BSurface(16, 16);
			DSurface::Alternate = LentAlternate;
		}
	}
	// A lent surface still in place is taken back (deleted, the old one
	// put back); one the code under test deleted and replaced (the
	// surfaces' allocation, Game::Allocate_Surfaces 0x533FD0, deletes the
	// alternate surface) is left to it, with its replacement.
	~Surfaces()
	{
		if (LentPrimary != nullptr && DSurface::Primary == LentPrimary) {
			delete LentPrimary;
			DSurface::Primary = SavedPrimary;
		}
		if (LentAlternate != nullptr && DSurface::Alternate == LentAlternate) {
			delete LentAlternate;
			DSurface::Alternate = SavedAlternate;
		}
	}
	Surfaces(Surfaces const &) = delete;
	Surfaces & operator=(Surfaces const &) = delete;

	Surface * SavedPrimary;
	Surface * SavedAlternate;
	BSurface * LentPrimary = nullptr;
	BSurface * LentAlternate = nullptr;
};

inline void RemoveAll()
{
	for (char const * name : Names) {
		RawFileClass file(name);
		file.DeleteFile();
	}
	for (char const * name : RadarButtons) {
		RawFileClass file(name);
		file.DeleteFile();
	}
	{
		RawFileClass file(CommandButton);
		file.DeleteFile();
	}
	for (char const * name : Palettes) {
		RawFileClass file(name);
		file.DeleteFile();
	}
	Forget();
}

inline void MarkColors()
{
	OwnerDraw::AlliedTextColor = ColorStruct{0, 0, 1};
	OwnerDraw::SovietTextColor = ColorStruct{0, 0, 2};
	OwnerDraw::OtherTextColor = ColorStruct{0, 0, 3};
	CCToolTip::ToolTipTextColor = ColorStruct{0, 0, 0xFF};
	TabClass::unknown_B0FA1C = ColorStruct{0, 0, 0xFF};
}

inline int ColorSide()
{
	ColorStruct const color = CCToolTip::ToolTipTextColor;
	ColorStruct const other = TabClass::unknown_B0FA1C;
	if (color.R != 0 || color.G != 0 || color.B < 1 || color.B > 3 || other.R != color.R || other.G != color.G
		|| other.B != color.B) {
		return -1;
	}
	return color.B - 1;
}

} // namespace W18aSideArt
