#pragma once

#include "core/basicstructures.h"

class MixFileClass;
class Surface;
struct SHPStruct;

// The loading screen's manager (YRpp LoadProgressManager.h; 0x64 bytes,
// vtable 0x7ECF64 with one slot). Field names are YRpp's; the screen is
// drawn by Draw (0x552D60, not converted). The executable makes and frees
// the one instance with the two statics below (YRpp names them the
// constructor and the destructor).
class LoadProgressManager final
{
public:
	// The instance (YRpp's name), null without one.
	static LoadProgressManager * Instance; // 0xABC9BC

	// YRpp's constructor (0x552A40): a manager made (the constructor
	// inline) and kept as the Instance when there is none; null kept when
	// the allocation fails.
	static void Make_Instance();
	// YRpp's destructor (0x552AA0): the Instance destroyed (the destructor
	// called directly) and freed, when there is one; null kept.
	static void Delete_Instance();

	// No archives, texts, shapes or progress surface; vtable 0x7ECF64.
	// Deliberate: the executable leaves the three rectangles as the
	// allocation had them (Layout sets them); zero here.
	LoadProgressManager();

	// Each of the three shapes freed when its flag says the manager loaded
	// it (the flags stay), the pointers cleared; the loading screen's
	// palettes released (OwnerDraw::ReleaseLoadScreenPalettes, then
	// ReleaseLoadScreenPlayerPalettes); the two archives deleted (slot 0
	// with 1) and cleared; the progress surface deleted and cleared. Not a
	// virtual: Delete_Instance calls it directly.
	~LoadProgressManager();

	LoadProgressManager(LoadProgressManager const &) = delete;
	LoadProgressManager & operator=(LoadProgressManager const &) = delete;

	// Slot 0 (+0x00): message 0x11AE copies the progress surface (when
	// there is one) whole onto DSurface::Hidden (CopyFromWhole, false,
	// true) and answers true; any other answers false. `unused` is not
	// read. Named by behavior (YRpp: the destructor).
	virtual bool vt_entry_00(int message, int unused);

	// (?) The rectangles for the screen (RenderWidth, RenderHeight), the
	// frame 640 by 480 at a width of 640, else 800 by 600. In a campaign
	// (SessionClass::GameMode 0) the frame is centred with its three bands
	// stacked: TitleBarRect 40 high at the top, LoadBarSHPRect the frame's
	// height less 80 below it and LoadScreenSHPRect 40 high below that
	// (each the frame's width; the halves toward zero, the margin over the
	// height less 80 split again). Otherwise only LoadBarSHPRect is set:
	// the whole frame, centred. Named by behavior.
	void Layout();

	// (?) Where the progress bar goes, into `result` (answered): in a
	// campaign at LoadScreenSHPRect's corner moved right 0x54 (0xA4 at
	// other widths than 640) and down 7; otherwise at LoadBarSHPRect's
	// corner moved by (0xC, 0x100) at a width of 640, else (0x10, 0x141).
	// Named by behavior.
	Point2D * BarPosition(Point2D * result) const;

	// (?) -1 in a campaign; otherwise 0x146 at a width of 640, else 0x196
	// (`this` is not read). Named by behavior.
	int BarLimit() const;

	// (?) The archives and palettes the screen needs: LOADMD.MIX (with a
	// line to the video log first, " loadmd.MIX") and LOAD.MIX, each made
	// (MixFileClass with the game's key) when not had yet; when one cannot
	// be made the rest is skipped. Then the palettes: in a campaign the
	// loading screen's for the player's side (ScenarioClass::
	// PlayerSideIndex), otherwise the player's for the first player's
	// country (NodeNameType::Array.Items[0], unchecked). Named by behavior.
	void LoadArchives();

	// (?) `point` moved to the 800 by 600 frame centred on a screen wider
	// than 799 (a __fastcall; RenderWidth - 800 and RenderHeight - 600
	// halved toward zero); untouched on a smaller one. Named by behavior.
	static void CentrePoint(Point2D * point);

	// (?) The text box's rectangle into `result` (answered; a __fastcall):
	// (0x10, 0xEB) at a width of 640, else (0x14, 0x12C), moved as
	// CentrePoint moves a point; 200 by 20. Named by behavior.
	static RectangleStruct * TextBoxRect(RectangleStruct * result);

	// (?) The backdrop of `text` on `surface` (a __fastcall: `text` in ECX,
	// `surface` in EDX): its size in the game's font (GetTextDimension
	// wrapped at `width`), the full `width` instead when `fullWidth`; at
	// (`x`, `y`), centred in `width` from `x` with `align` bit 0, else
	// ending at `x` + `width` with bit 1; grown by 4 on every side and
	// darkened (OwnerDraw::BlendRect, colour 0, 0x9F). Named by behavior.
	static void DrawTextBackdrop(WideChar const * text, Surface * surface, int x, int y, int width, int align,
		bool fullWidth);

	// (?) `text` on `surface` (a __fastcall: `text` in ECX, `surface` in
	// EDX) in the box of `rect` in the game's font, in the colour of the
	// pixel `pixel` (its low word, each component shifted as the display
	// packs it: the COLORREF of red, green and blue), with `style`
	// (OwnerDraw::DrawWideText, vertical alignment 0xC, the rest 0). Named
	// by behavior.
	static void DrawText(WideChar const * text, Surface * surface, RectangleStruct const * rect, unsigned pixel,
		int style);

	MixFileClass * field_4 = nullptr;     // +0x04  LOAD.MIX (YRpp: field_4)
	MixFileClass * field_8 = nullptr;     // +0x08  LOADMD.MIX (YRpp: field_8)
	RectangleStruct TitleBarRect{};       // +0x0C
	RectangleStruct LoadBarSHPRect{};     // +0x1C
	RectangleStruct LoadScreenSHPRect{};  // +0x2C
	WideChar * LoadMessage = nullptr;     // +0x3C
	WideChar * LoadBriefing = nullptr;    // +0x40
	SHPStruct * TitleBarSHP = nullptr;    // +0x44
	SHPStruct * LoadScreenSHP = nullptr;  // +0x48
	SHPStruct * LoadBarSHP = nullptr;     // +0x4C
	bool TitleBarSHP_loaded = false;      // +0x50
	bool LoadScreenSHP_loaded = false;    // +0x51
	bool LoadBarSHP_loaded = false;       // +0x52
	int field_54 = 0;                     // +0x54
	int field_58 = 0;                     // +0x58
	int field_5C = 0;                     // +0x5C
	Surface * ProgressSurface = nullptr;  // +0x60  YRpp: a DSurface
};
