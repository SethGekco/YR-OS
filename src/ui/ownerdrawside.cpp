// The in-game sidebar's art (wave 18a, foundation pass): its shapes and
// palettes loaded and freed, its rectangles laid out from the shapes'
// sizes, and the side's text colour. Game::Prepare_Side_Mixfiles calls
// Load_Side_Art and Set_Side_Color once the side's archives are open.
#include "ui/ownerdraw.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "file/filesystem.h"
#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/cctooltip.h"

#include <new>

namespace OwnerDraw {

SHPStruct * SideBackgroundSmallShape = nullptr;  // 0xB0FAD4
SHPStruct * SideBackgroundMediumShape = nullptr; // 0xB0FAC8
SHPStruct * SideBackgroundLargeShape = nullptr;  // 0xB0FA50
SHPStruct * SideTopPieceShape = nullptr;         // 0xB0F9E0
SHPStruct * Side1Shape = nullptr;                // 0xB0FA70
SHPStruct * Side2Shape = nullptr;                // 0xB0FAFC
SHPStruct * Side2BShape = nullptr;               // 0xB0FA00
SHPStruct * Side3Shape = nullptr;                // 0xB0FA8C
SHPStruct * AddonShape = nullptr;                // 0xB0FA48
bool SideShapeAllocated[SideShapeCount] = {};    // 0xB0FC9F

BytePalette * SidebarPalette = nullptr;          // 0xB0FBE4
BytePalette * SideBackgroundPalette = nullptr;   // 0xB0FBEC
ConvertClass * SideBackgroundConvert = nullptr;  // 0xB0FBF0
BytePalette * RadarPalette = nullptr;            // 0xB0FBF4
ConvertClass * RadarConvert = nullptr;           // 0xB0FBF8
BytePalette * ObserverPalette = nullptr;         // 0xB0FBFC
ConvertClass * ObserverConvert = nullptr;        // 0xB0FC00
BytePalette * YuriFlagPalette = nullptr;         // 0xB0FC04

RectangleStruct * SideBackgroundRect = nullptr;  // 0xB0FC30
RectangleStruct * CreditsRect = nullptr;         // 0xB0FC34
RectangleStruct * SideTopPieceRect = nullptr;    // 0xB0FC38
RectangleStruct * RadarRect = nullptr;           // 0xB0FC3C
RectangleStruct * TopAndRadarRect = nullptr;     // 0xB0FC40
RectangleStruct * Side1Rect = nullptr;           // 0xB0FC44
RectangleStruct * SideColumnRect = nullptr;      // 0xB0FC54
RectangleStruct * LeftSpacerRect = nullptr;      // 0xB0FC5C

int SideButtonSlotCount = 0;  // 0xB0FADC
int CommandBarLeftX = 0;      // 0xB0FAD8
int CommandBarClosedX = 0;    // 0xB0FAA4
int CommandBarInnerWidth = 0; // 0xB0FA78

// Their static initializers 0x72A940, 0x72A960 and 0x72A980.
ColorStruct AlliedTextColor = {InitialValues::g_b0f9d8, InitialValues::g_b0f9d9, InitialValues::g_b0f9da}; // 0xB0F9D8
ColorStruct SovietTextColor = {InitialValues::g_b0fb04, InitialValues::g_b0fb05, InitialValues::g_b0fb06}; // 0xB0FB04
ColorStruct OtherTextColor = {InitialValues::g_b0faa0, InitialValues::g_b0faa1, InitialValues::g_b0faa2};  // 0xB0FAA0

namespace {

// One shape: destroyed (0x69E500) and freed (0x7C8B3D) when the loader
// allocated it, its flag cleared then; the pointer cleared either way.
void Free_Shape(SHPStruct *& shape, bool & allocated)
{
	if (allocated) {
		if (shape != nullptr) {
			shape->~SHPStruct();
			::operator delete(shape);
		}
		allocated = false;
	}
	shape = nullptr;
}

// The same for a shape TabClass keeps as a void pointer.
void Free_Shape(void *& shape, bool & allocated)
{
	SHPStruct * held = static_cast<SHPStruct *>(shape);
	Free_Shape(held, allocated);
	shape = held;
}

// One palette: freed (0x7C8B3D) and cleared, its file name forgotten by
// the mix cache (0x5B4270, whether or not there was one), then its
// convert deleted through slot 0 with 1 and cleared.
void Free_Palette(BytePalette *& palette, char const * name, ConvertClass *& convert)
{
	if (palette != nullptr) {
		::operator delete(palette);
		palette = nullptr;
	}
	MixFileClass::Forget_Cached(name);
	if (convert != nullptr) {
		delete convert;
		convert = nullptr;
	}
}

// operator new(0x10) (0x7C8E17) and the four stores: the executable keeps
// a null answer, so the stores and the reads further on go through null.
RectangleStruct * New_Rect(int x, int y, int width, int height)
{
	RectangleStruct * const rect = static_cast<RectangleStruct *>(::operator new(sizeof(RectangleStruct), std::nothrow));
	if constexpr (Fixes::Enabled) {
		// FIX SideRectNotMade: the executable stores the four values into a
		// sidebar rectangle operator new could not make (null: a fault);
		// this skips the stores and answers the null (the reads further on
		// still go through it).
		if (rect == nullptr) {
			return nullptr;
		}
	}
	rect->X = x;
	rect->Y = y;
	rect->Width = width;
	rect->Height = height;
	return rect;
}

// A shape's loader call: the name in ECX, the flag in EDX (0x4A38D0).
SHPStruct * Load_Shape(char const * name, bool & allocated)
{
	return static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, allocated));
}

bool Is_Yuri_Side()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Sidebar.YuriFileNames= (Ares 0.1): any side's own.
		int const yuri = Library::Gamma1::Yuri_File_Names(ScenarioClass::Instance->PlayerSideIndex);
		if (yuri != -1) {
			return yuri != 0;
		}
	}
	return ScenarioClass::Instance->PlayerSideIndex == 2; // 0xA8B230; +0x34B8
}

} // namespace

// gamemd 0x730100 OwnerDraw::FreeSideShapes() (?)
void FreeSideShapes()
{
	bool * const flag = SideShapeAllocated; // 0xB0FC9F..0xB0FCAE
	Free_Shape(SideButtonShape, flag[SideShapeButton]);                         // 0xB0F9EC
	Free_Shape(SideBackgroundSmallShape, flag[SideShapeBackgroundSmall]);       // 0xB0FAD4
	Free_Shape(SideBackgroundMediumShape, flag[SideShapeBackgroundMedium]);     // 0xB0FAC8
	Free_Shape(SideBackgroundLargeShape, flag[SideShapeBackgroundLarge]);       // 0xB0FA50
	Free_Shape(TabClass::unknown_B0FB08, flag[SideShapeCredits]);               // 0xB0FB08
	Free_Shape(SideTopPieceShape, flag[SideShapeTop]);                          // 0xB0F9E0
	Free_Shape(TabClass::unknown_B0FA68, flag[SideShapeRadar]);                 // 0xB0FA68
	Free_Shape(Side1Shape, flag[SideShapeSide1]);                               // 0xB0FA70
	Free_Shape(Side2Shape, flag[SideShapeSide2]);                               // 0xB0FAFC
	Free_Shape(Side2BShape, flag[SideShapeSide2B]);                             // 0xB0FA00
	Free_Shape(Side3Shape, flag[SideShapeSide3]);                               // 0xB0FA8C
	Free_Shape(AddonShape, flag[SideShapeAddon]);                               // 0xB0FA48
	Free_Shape(TabClass::unknown_B0FA3C, flag[SideShapeLeftSpacer]);            // 0xB0FA3C
	Free_Shape(TabClass::unknown_B0FA90, flag[SideShapeLeftEndCap]);            // 0xB0FA90
	Free_Shape(TabClass::unknown_B0FAA8, flag[SideShapeButtonBackground]);      // 0xB0FAA8
	Free_Shape(TabClass::unknown_B0FABC, flag[SideShapeRightEndCap]);           // 0xB0FABC
}

// gamemd 0x730400 OwnerDraw::FreeSidePalettes() (?)
void FreeSidePalettes()
{
	// The names are the pointers at 0x844C08, 0x844C04, 0x844C00, 0x844BF0
	// and 0x844BF4: what the loader read for the other sides. UIBKGDY.PAL
	// and RADARYURI.PAL are not forgotten (quirk kept).
	Free_Palette(YuriFlagPalette, "YRII.PAL", YuriFlagConvert);                     // 0xB0FC04, 0xB0FC08
	Free_Palette(ObserverPalette, "OBSERVER.PAL", ObserverConvert);                 // 0xB0FBFC, 0xB0FC00
	Free_Palette(RadarPalette, "SIDEBAR.PAL", RadarConvert);                        // 0xB0FBF4, 0xB0FBF8
	Free_Palette(SidebarPalette, "SIDEBAR.PAL", SideButtonConvert);                 // 0xB0FBE4, 0xB0FBE8
	Free_Palette(SideBackgroundPalette, "UIBKGD.PAL", SideBackgroundConvert);       // 0xB0FBEC, 0xB0FBF0
}

// gamemd 0x730530 OwnerDraw::FreeSideRects() (?)
void FreeSideRects()
{
	RectangleStruct ** const rects[] = {
		&SideBackgroundRect,             // 0xB0FC30
		&CreditsRect,                    // 0xB0FC34
		&SideTopPieceRect,               // 0xB0FC38
		&RadarRect,                      // 0xB0FC3C
		&TopAndRadarRect,                // 0xB0FC40
		&Side1Rect,                      // 0xB0FC44
		&InGameButtonSlotRect,           // 0xB0FC48
		&InGameSideBottomRect,           // 0xB0FC4C
		&InGameSideBaseRect,             // 0xB0FC50
		&SideColumnRect,                 // 0xB0FC54
		&DisplayClass::BottomStripRect,  // 0xB0FC58
		&LeftSpacerRect,                 // 0xB0FC5C
		&TabClass::unknown_B0FC60,       // 0xB0FC60
		&TabClass::unknown_B0FC64,       // 0xB0FC64
		&TabClass::unknown_B0FC68,       // 0xB0FC68
		&TabClass::unknown_B0FC6C,       // 0xB0FC6C
	};
	for (RectangleStruct ** rect : rects) {
		delete *rect; // 0x7C8B3D
		*rect = nullptr;
	}
}

// gamemd 0x72FA10 OwnerDraw::LoadSideShapes() (?)
void LoadSideShapes()
{
	// The names are the pointers at 0x844CFC..0x844D48.
	bool * const flag = SideShapeAllocated;
	if (Is_Yuri_Side()) {
		TabClass::unknown_B0FA68 = Load_Shape("RADARY.SHP", flag[SideShapeRadar]);
		SideBackgroundMediumShape = Load_Shape("BKGDMDY.SHP", flag[SideShapeBackgroundMedium]);
		SideBackgroundSmallShape = Load_Shape("BKGDSMY.SHP", flag[SideShapeBackgroundSmall]);
		SideBackgroundLargeShape = Load_Shape("BKGDLGY.SHP", flag[SideShapeBackgroundLarge]);
	} else {
		TabClass::unknown_B0FA68 = Load_Shape("RADAR.SHP", flag[SideShapeRadar]);
		SideBackgroundMediumShape = Load_Shape("BKGDMD.SHP", flag[SideShapeBackgroundMedium]);
		SideBackgroundSmallShape = Load_Shape("BKGDSM.SHP", flag[SideShapeBackgroundSmall]);
		SideBackgroundLargeShape = Load_Shape("BKGDLG.SHP", flag[SideShapeBackgroundLarge]);
	}
	SideButtonShape = Load_Shape("SIDEBTTN.SHP", flag[SideShapeButton]);
	TabClass::unknown_B0FB08 = Load_Shape("CREDITS.SHP", flag[SideShapeCredits]);
	SideTopPieceShape = Load_Shape("TOP.SHP", flag[SideShapeTop]);
	Side1Shape = Load_Shape("SIDE1.SHP", flag[SideShapeSide1]);
	Side2Shape = Load_Shape("SIDE2.SHP", flag[SideShapeSide2]);
	Side2BShape = Load_Shape("SIDE2B.SHP", flag[SideShapeSide2B]);
	Side3Shape = Load_Shape("SIDE3.SHP", flag[SideShapeSide3]);
	AddonShape = Load_Shape("ADDON.SHP", flag[SideShapeAddon]);
	TabClass::unknown_B0FA3C = Load_Shape("LSPACER.SHP", flag[SideShapeLeftSpacer]);
	TabClass::unknown_B0FA90 = Load_Shape("LENDCAP.SHP", flag[SideShapeLeftEndCap]);
	TabClass::unknown_B0FAA8 = Load_Shape("BTTNBKGD.SHP", flag[SideShapeButtonBackground]);
	TabClass::unknown_B0FABC = Load_Shape("RENDCAP.SHP", flag[SideShapeRightEndCap]);
}

// gamemd 0x72FBC0 OwnerDraw::LoadSidePalettes() (?)
void LoadSidePalettes()
{
	// The names are the pointers at 0x844BF0..0x844C08 (0x72ADE0: the name
	// in ECX, the palette's place in EDX, the convert's pushed).
	if (Is_Yuri_Side()) {
		ConvertClass::CreateFromFile("UIBKGDY.PAL", SideBackgroundPalette, SideBackgroundConvert);
		ConvertClass::CreateFromFile("RADARYURI.PAL", RadarPalette, RadarConvert);
	} else {
		ConvertClass::CreateFromFile("SIDEBAR.PAL", RadarPalette, RadarConvert);
		ConvertClass::CreateFromFile("UIBKGD.PAL", SideBackgroundPalette, SideBackgroundConvert);
	}
	ConvertClass::CreateFromFile("SIDEBAR.PAL", SidebarPalette, SideButtonConvert);
	ConvertClass::CreateFromFile("OBSERVER.PAL", ObserverPalette, ObserverConvert);
	ConvertClass::CreateFromFile("YRII.PAL", YuriFlagPalette, YuriFlagConvert);
}

// gamemd 0x72FC60 OwnerDraw::LayoutSideArt(int, int) (?)
void LayoutSideArt(int width, int height)
{
	// SHPStruct Width +0x02, Height +0x04 (signed words) throughout.
	SHPStruct const * const background = width == 640 ? SideBackgroundSmallShape
		: width == 800 ? SideBackgroundMediumShape : SideBackgroundLargeShape;
	SideBackgroundRect = New_Rect(0, 0, background->Width, background->Height);

	// The column at the right edge, as wide as the credits counter: the
	// pieces stacked from the top. The slots, SIDE3 and ADDON start where
	// SIDE1 ends and are moved down below.
	SHPStruct const * const credits = static_cast<SHPStruct const *>(TabClass::unknown_B0FB08);
	int const columnWidth = credits->Width;
	int const x = width - columnWidth;
	int y = credits->Height;
	CreditsRect = New_Rect(x, 0, columnWidth, credits->Height);
	SideTopPieceRect = New_Rect(x, y, columnWidth, SideTopPieceShape->Height);
	y += SideTopPieceShape->Height;
	SHPStruct const * const radar = static_cast<SHPStruct const *>(TabClass::unknown_B0FA68);
	RadarRect = New_Rect(x, y, columnWidth, radar->Height);
	y += radar->Height;
	Side1Rect = New_Rect(x, y, columnWidth, Side1Shape->Height);
	y += Side1Shape->Height;
	InGameButtonSlotRect = New_Rect(x, y, columnWidth, Side2Shape->Height);
	InGameSideBottomRect = New_Rect(x, y, columnWidth, Side3Shape->Height);
	InGameSideBaseRect = New_Rect(x, y, columnWidth, AddonShape->Height);

	// As many slots as fit below the rest of the column (idiv: toward
	// zero; a slot of height 0 faults the executable, and here).
	SideButtonSlotCount = (height - InGameSideBottomRect->Height - Side1Rect->Height - RadarRect->Height
		- SideTopPieceRect->Height - CreditsRect->Height) / InGameButtonSlotRect->Height;
	y += SideButtonSlotCount * InGameButtonSlotRect->Height;
	InGameSideBottomRect->Y = y;
	InGameSideBaseRect->Y = InGameSideBottomRect->Height + y;

	// The bottom strip and the command bar's pieces, all at its top.
	int const stripY = height - 32;
	DisplayClass::BottomStripRect = New_Rect(0, stripY, GameOptionsClass::Instance.ScreenWidth - 0xA8, 0x20); // 0xA8EB84
	SHPStruct const * const spacer = static_cast<SHPStruct const *>(TabClass::unknown_B0FA3C);
	LeftSpacerRect = New_Rect(0, stripY, spacer->Width, spacer->Height);
	SHPStruct const * const leftCap = static_cast<SHPStruct const *>(TabClass::unknown_B0FA90);
	TabClass::unknown_B0FC60 = New_Rect(0, stripY, leftCap->Width, leftCap->Height);
	TabClass::unknown_B0FC64 = New_Rect(0, stripY, leftCap->Width, leftCap->Height);
	SHPStruct const * const button = static_cast<SHPStruct const *>(TabClass::unknown_B0FAA8);
	TabClass::unknown_B0FC68 = New_Rect(0, stripY, button->Width, button->Height);
	SHPStruct const * const rightCap = static_cast<SHPStruct const *>(TabClass::unknown_B0FABC);
	RectangleStruct * const right = New_Rect(0, stripY, rightCap->Width, rightCap->Height);
	TabClass::unknown_B0FC6C = right;

	// How many button backgrounds fit between the end caps and the credits
	// column (idiv), then the X of each piece from the right end cap
	// leftward.
	RectangleStruct * const open = TabClass::unknown_B0FC60;
	RectangleStruct * const piece = TabClass::unknown_B0FC68;
	TabClass::unknown_B0F9E4 = (width - open->Width - CreditsRect->Width - right->Width) / piece->Width;
	int left = CreditsRect->X - right->Width;
	right->X = left;
	left -= piece->Width * TabClass::unknown_B0F9E4;
	piece->X = left;
	left -= open->Width;
	open->X = left;
	CommandBarLeftX = left;
	RectangleStruct * const closed = TabClass::unknown_B0FC64;
	closed->X = right->X - closed->Width;
	CommandBarClosedX = closed->X;
	CommandBarInnerWidth = right->X - open->Width - open->X;

	TopAndRadarRect = New_Rect(SideTopPieceRect->X, SideTopPieceRect->Y, SideTopPieceRect->Width,
		RadarRect->Height + SideTopPieceRect->Height);
	SideColumnRect = New_Rect(Side1Rect->X, Side1Rect->Y, Side1Rect->Width,
		InGameButtonSlotRect->Height * SideButtonSlotCount + InGameSideBottomRect->Height + Side1Rect->Height);

	// LIBRARY Delta4 CenterPauseMenuBackground= (Phobos 0.4): the
	// background centred in the space left of the credits column.
	if constexpr (Library::Points) {
		Library::Delta4::Center_Pause_Background(&SideBackgroundRect->X, &SideBackgroundRect->Y,
			SideBackgroundRect->Width, SideBackgroundRect->Height, CreditsRect->X, height);
	}
}

// gamemd 0x72F270 OwnerDraw::LoadSideArtUnfreed() (?)
void LoadSideArtUnfreed()
{
	LoadSideShapes();   // 0x72FA10
	LoadSidePalettes(); // inline in the executable: the same calls as 0x72FBC0
	LayoutSideArt(GameOptionsClass::Instance.ScreenWidth, GameOptionsClass::Instance.ScreenHeight); // 0xA8EB84, 0xA8EB88
	TabClass::unknown_B0FC0C = true; // 0xB0FC0C
}

// gamemd 0x72F330 OwnerDraw::FreeSideArt() (?)
void FreeSideArt()
{
	FreeSideShapes();   // 0x730100
	FreeSidePalettes(); // 0x730400
	FreeSideRects();    // 0x730530
	TabClass::unknown_B0FC0C = false; // 0xB0FC0C
}

// gamemd 0x72F350 OwnerDraw::Load_Side_Art() (?)
void Load_Side_Art()
{
	// FreeSideArt's steps, then LoadSideArtUnfreed's (both in line; the
	// shapes, palettes and rectangles freed through their own calls).
	FreeSideArt();
	LoadSideArtUnfreed();
}

// gamemd 0x72F440 OwnerDraw::Set_Side_Color(int) (?)
void Set_Side_Color(int side)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 [Side] ToolTipColor= (Ares 0.4).
		if (Library::Gamma4::In_Series()) {
			ColorStruct const & stock = side == 0 ? AlliedTextColor : side == 1 ? SovietTextColor : OtherTextColor;
			ColorStruct const own = Library::Gamma4::Side_Text_Color(side, stock);
			CCToolTip::ToolTipTextColor = own;
			TabClass::unknown_B0FA1C = own;
			return;
		}
	}
	ColorStruct const & color = side == 0 ? AlliedTextColor : side == 1 ? SovietTextColor : OtherTextColor;
	// The three bytes at 0xB0FA1C, which two classes declare (MERGE).
	CCToolTip::ToolTipTextColor = color;
	TabClass::unknown_B0FA1C = color;
}

// gamemd 0x72F4A0 OwnerDraw::GetSidebarPalette() (?)
BytePalette * GetSidebarPalette()
{
	return SidebarPalette;
}

// gamemd 0x72F4E0 OwnerDraw::GetObserverPalette() (?)
BytePalette * GetObserverPalette()
{
	return ObserverPalette;
}

// gamemd 0x72F510 OwnerDraw::GetRadarConvert() (?)
ConvertClass * GetRadarConvert()
{
	return RadarConvert;
}

// gamemd 0x72F4C0 OwnerDraw::GetYuriFlagPalette() (?)
BytePalette * GetYuriFlagPalette()
{
	return YuriFlagPalette;
}

// gamemd 0x72F4F0 OwnerDraw::GetObserverConvert() (?)
ConvertClass * GetObserverConvert()
{
	return ObserverConvert;
}

// gamemd 0x72F500 OwnerDraw::GetRadarPalette() (?)
BytePalette * GetRadarPalette()
{
	return RadarPalette;
}

// gamemd 0x72F520 OwnerDraw::GetSideBackgroundPalette() (?)
BytePalette * GetSideBackgroundPalette()
{
	return SideBackgroundPalette;
}

// gamemd 0x72F530 OwnerDraw::GetSideBackgroundConvert() (?)
ConvertClass * GetSideBackgroundConvert()
{
	return SideBackgroundConvert;
}

// gamemd 0x730660 OwnerDraw::ReloadSideShapes() (?)
void ReloadSideShapes()
{
	FreeSideShapes(); // 0x730100
	LoadSideShapes(); // 0x72FA10, a tail jump
}

// gamemd 0x730670 OwnerDraw::ReloadSidePalettes() (?)
void ReloadSidePalettes()
{
	FreeSidePalettes(); // 0x730400
	LoadSidePalettes(); // inline in the executable: the same calls as 0x72FBC0
}

// gamemd 0x730720 OwnerDraw::RelayoutSideArt(int, int) (?)
void RelayoutSideArt(int width, int height)
{
	FreeSideRects();             // 0x730530
	LayoutSideArt(width, height); // 0x72FC60, a tail jump (ECX, EDX kept)
}

// gamemd 0x730740 OwnerDraw::GetScreenWidth() (?)
int GetScreenWidth()
{
	return GameOptionsClass::Instance.ScreenWidth; // 0xA8EB84 (+0x24)
}

// gamemd 0x730750 OwnerDraw::GetScreenHeight() (?)
int GetScreenHeight()
{
	return GameOptionsClass::Instance.ScreenHeight; // 0xA8EB88 (+0x28)
}

} // namespace OwnerDraw
