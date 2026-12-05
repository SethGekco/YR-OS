#pragma once

#include "core/basicstructures.h"

class DSurface;
class Surface;
class INIClass;

// The map preview picture of the scenario dialogs. Names from YRpp's
// PreviewClass.h; 4 bytes in the executable. Converted from gamemd 0x6406E0
// and 0x6406F0; the readers, the paletted form, the start points and the
// map wave 17a (shell pass); ReadPreview, GeneratePreviewImage and
// WritePreviewPack wave 18a.
class PreviewClass
{
public:
	PreviewClass();

	// (?) The column (pixels / 60) and row (pixels / 30) of `cell`'s
	// centre on the tactical view (TacticalClass::LeptonsToPixels of the
	// cell's leptons times 256 plus 128), written to `result` (X the
	// column, Y the row) and returned. Two stack arguments (ret 8), ECX
	// not read; no caller (the start points have it in line). Named by
	// behavior.
	static Point2D * CellToPreviewCell(Point2D * result, CellStruct cell);

	// Deletes the picture (its deleting destructor, vtable slot 0) and
	// clears the pointer.
	~PreviewClass();

	// The picture drawn into the dialog `dialog` (an HWND; its update
	// region validated first, ValidateRect): nothing more without a
	// picture. On DSurface::Alternate the rectangle of the dialog's control
	// 0x468 (UI::GetDisplayRect) is filled with 0 and the picture copied
	// into the middle of it, scaled by the smaller of the two ratios (in
	// thousandths, truncated; nothing more for an empty picture, which the
	// executable divides by); then, for 1 to 8 start points of the
	// scenario (none for another count), each point's place in the picture
	// (its offset from the map's StartX / StartY over the map's Width /
	// Height, in thousandths) gets STARTBUT.SHP (loaded once, the shell's
	// drawer, 9 left and 6 up of it) when the shape was found, and its
	// number (Fancy_Text_Print_Wide "%d", the "Yellow" scheme, style
	// 0x19) 2 left and 6 up of it. The executable faults for an empty
	// picture or a map of no width or height (a divide by zero) and
	// without a "Yellow" scheme (see FIX PreviewStartsEmptyPicture,
	// PreviewStartsEmptyMap, PreviewStartsNoYellow).
	void DrawStartPoints(void * dialog);

	// The picture with its starts drawn onto `surface`: nothing without a
	// picture. The smallest column (pixels / 60) and row (pixels / 30) of
	// the map's usable cells (the cell walk, IsWithinUsableArea without the
	// level) are the picture's corner. The defined waypoints among the
	// first eight are counted and the waypoints below that count drawn
	// (a gap among the first eight leaves the last ones out): each a black
	// 4 by 4 square on the picture at twice its column less the corner's,
	// less 1, and its row less the corner's, less 1. The target rectangle
	// is (499, 379, 216, 166) at a render width of 800, (570, 424, 300, 260)
	// at 1024, else (385, 270, 200, 200); the picture is copied into the
	// middle of a new DSurface of its size, scaled by the smaller ratio (in
	// thousandths, truncated). On it each of those starts with a house
	// (the scenario's HouseIndices, not -1) gets mmpb.shp (read on every
	// call, never freed; at the top left of its place, 0x400) through the
	// LightConvert of the house's colour scheme when both are there, at its
	// column and row from the corner over the map's Width and Height, in
	// millionths, times the copy's size, 3 left and 2 up of that, from the
	// copy's corner. Then the target rectangle of `surface` is filled with
	// 0, the new surface copied whole into it, and the new surface
	// deleted. The executable faults for an empty picture or a map of no
	// width or height (a divide by zero; see FIX PreviewMapEmptyPicture,
	// PreviewMapEmptyMap). `surface` is any surface (YRpp:
	// a DSurface; LoadProgressManager::Draw hands it its BSurface).
	void DrawMap(Surface & surface);

	// The picture read from the [Preview] section of `ini` (the INI's
	// current-section cache reset first; the old picture deleted): a new
	// DSurface of Size's width and height (Read4Integers: an empty or short
	// entry takes the rest from MapClass's VisibleRect, a missing one is 0
	// by 0) filled with 0; then the PreviewPack block (as much as
	// DSurface::Alternate holds, read into its locked pixels) unpacked
	// (LZOStraw, blocks of 0x2000) three bytes, red, green and blue, a
	// pixel, packed with the display's shifts and set row by row. True,
	// also without a block or the Alternate's pixels; false when the
	// unpacked bytes run out before the picture is full (the picture as
	// far as it got).
	bool ReadPreviewPack(INIClass & ini);

	// The picture made from the map (the old one deleted): the smallest
	// and largest column (pixels / 60) and row (pixels / 30) of the map's
	// usable cells (the cell walk, IsWithinUsableArea without the level;
	// 10000 and 0 for none) give a new DSurface of twice the columns' span
	// by the rows' span, filled with 0. Each usable cell is two pixels at
	// twice its column less the smallest and its row less the smallest:
	// the two colours of CellClass::GetColour (the left one in the high
	// word). An overlay (OverlayTypeIndex not -1) changes them: ore
	// (Tiberium) by its RadarColor (its frame colour,
	// OverlayTypeClass::GetFrameColor at OverlayData, when that packs to 5
	// or less), mixed by Drawing::BlendColors at 25 percent for an
	// OverlayData below 2, 50 below 5, else 75 (first into the right
	// colour, then that answer into itself for the right pixel and 0 for
	// the left: quirk kept); any other overlay replaces both with its
	// frame colour (its RadarColor when that packs to 5 or less) unless
	// that packs to 0. Without an overlay a tree (the cell's first object
	// a TerrainClass) mixes its type's RadarColor in at 75 percent. A
	// pixel left 0 makes both grey (0x80 each), with a debug line. Then
	// each of the first eight waypoints that is defined gets a red (0xF0)
	// square of 4 by 4, 1 left and up of its cell's left pixel. The
	// picture is locked over the cells and the squares.
	void GeneratePreviewImage();

	// The picture written into `ini`, made first when there is none
	// (GeneratePreviewImage; that one is deleted again at the end): the
	// [Preview] section cleared and its Size written (the picture's
	// rectangle, Write4Integers); each pixel's red, green and blue (its
	// low word unpacked with the display's shifts) packed through an
	// LZOPipe (blocks of 0x2000) into DSurface::Alternate's pixels (no
	// more than the Alternate holds); the [PreviewPack] section cleared,
	// and when anything was packed the packed bytes written as it
	// (WriteUUBlock, from a second lock of the Alternate). True when
	// anything was packed.
	bool WritePreviewPack(INIClass & ini);

	// The picture read from the map file `fileName` (a CCFileClass): false
	// when it does not exist or does not open. The whole file is read as a
	// CCINIClass with the digest check (its answer dropped), its section
	// cache reset and the scenario's start points read from it
	// (ScenarioClass::ReadStartPoints, on ScenarioClass::Instance). Then
	// the first 25, 50, 75 and 100 percent of the file (its size times the
	// percentage over 100, truncated) are read in turn from its start until
	// one holds "[Map]": the text before it, less the one character in
	// front of it (with a single line end there the last line is left
	// unterminated, and INIClass::Load drops it), is read as a second
	// CCINIClass (no digest) and the
	// picture is ReadPreviewPack's from that one, which is the answer.
	// False when no part holds "[Map]" (the picture untouched).
	bool ReadPreview(char const * fileName);

	// The picture read from the PCX file `fileName`: false when the file
	// is not there (the old picture kept), when it does not read or is
	// empty (the old picture deleted; an empty one is not freed). Else a new
	// DSurface of its size, filled with 0 and the PCX copied whole onto it
	// (false, true); true.
	bool ReadPCXPreview(char const * fileName);

	// The picture with `colors` colours of 12 bits (4 a channel), half its
	// size, as one block (operator new; its size in `bytes`): the width,
	// the height and `colors` as ints, the colours (16-bit 0x0RGB) and a
	// byte a pixel, row by row. The picture is copied half size
	// (DSurface::CopyFromPart) and each pixel cut to 4 bits a channel; the
	// colours are the most frequent (the first on a tie); each pixel the
	// colour nearest to it (the sum of the channels' differences; the
	// first exact one, else the first nearest; 0 for none or one past
	// 0xFF). Null without a picture.
	void * CreatePalettedPreview(int colors, int & bytes);

	// The picture made from a block CreatePalettedPreview made (the old
	// picture deleted): its width and height, each pixel's colour widened
	// to 8 bits a channel (the 4 bits moved to the top) and packed with the
	// display's shifts, set through the clip of the picture's rectangle
	// (PutPixelClip).
	void CreatePreviewSurface(void * data);

	DSurface * ImageSurface;  // +0x00
};
