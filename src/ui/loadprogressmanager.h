#pragma once

#include "core/basicstructures.h"
#include "runtime/noticesink.h"

class MixFileClass;
class Surface;
struct SHPStruct;

// The loading screen's manager (YRpp LoadProgressManager.h; 0x64 bytes,
// vtable 0x7ECF64 with one slot). Field names are YRpp's; the screen is
// drawn by Draw (wave 18a). The executable makes and frees the one
// instance with the two statics below (YRpp names them the constructor
// and the destructor).
class LoadProgressManager final : public INoticeSink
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
	// The three rectangles are left as the allocation had them (Layout
	// sets them; FIX LoadProgressRectsZeroed: zeroed).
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

	// INoticeSink's slot (+0x00): message 0x11AE copies the progress
	// surface (when there is one) whole onto DSurface::Hidden
	// (CopyFromWhole, false, true) and answers true; any other answers
	// false. `unused` is not read.
	bool Receive_Notice(int message, int unused) override;

	// (?) The progress surface (when there is one) copied whole onto
	// `target` (CopyFromWhole, false, true): what Receive_Notice does for
	// DSurface::Hidden. `target` is not checked. No caller in the
	// executable. Named by behavior.
	void CopyTo(Surface * target);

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

	// The loading screen drawn into a new progress surface (BSurface of
	// RenderWidth by RenderHeight, two bytes a pixel; nothing more without
	// one), filled black first (the constant colour at 0xA83CD9 packed).
	// Quirk kept: an earlier progress surface and shapes are not freed.
	// Every shape below is frame 0 within the whole surface, flag 0x400,
	// brightness 1000. The 800 by 600 values of the scenario are used at
	// any width but 640.
	//
	// In a campaign (GameMode 0): nothing more without the scenario's
	// background (LS640BkgdName, else LS800BkgdName). Else the side
	// palette reloaded from LS800BkgdPal; LoadMessage and LoadBriefing the
	// string table's texts of LSLoadMessage and LSBrief (null for an empty
	// label); the title bar, splash bar (OwnerDraw's names for the screen's
	// size and ProgressScreenClass's side) and background loaded (the
	// flags at +0x50, +0x52 and +0x51). The title bar is drawn (the
	// loading screen palette) at TitleBarRect's corner, else that
	// rectangle filled black; the background (the side palette) at
	// TitleBarRect.X, LoadBarSHPRect.Y; the splash bar (its palette) at
	// TitleBarRect.X, LoadScreenSHPRect.Y, else LoadScreenSHPRect filled
	// black. LoadMessage printed as a format (quirk kept) at TitleBarRect's
	// corner plus (10, 10) in the side's scheme, style 0x19. The briefing
	// (a copy) at LoadBarSHPRect's corner plus the LS640/LS800 BriefLoc:
	// its backdrop and text as DrawTextBackdrop and DrawText draw them
	// (width 400, style 0) in the side scheme's colour.
	//
	// Otherwise the background: a co-op campaign's (the game mode's slot
	// 2 true and CoopCampaignINIClass's entry for the scenario file with
	// both a LoadScreen and a palette: that palette reloaded as the custom
	// one), else "ls<640|800><country>.shp" for the first player's
	// country (0 .. 9; "obs" for an observer of a LAN or Internet game),
	// with the player palette. The scenario file read into an INI that
	// nothing reads (quirk kept), its preview read (RandMap.img's for a
	// random map) and drawn (PreviewClass::DrawMap) after the background
	// (at LoadBarSHPRect's corner when it has a palette). Then the texts,
	// in the local scheme's colour: the country's name (observers
	// "Name:Observer") right-aligned with a backdrop in a 200 by 20 box;
	// unless an observer, the country's unit name upper-cased in black
	// and its LoadBrief text over the box's full width with a backdrop;
	// then "GUI:LoadingEx" in TextBoxRect with a backdrop. Positions are
	// for 640 or 800 by 600, moved as CentrePoint moves a point.
	void Draw();

	MixFileClass * field_4 = nullptr;     // +0x04  LOAD.MIX (YRpp: field_4)
	MixFileClass * field_8 = nullptr;     // +0x08  LOADMD.MIX (YRpp: field_8)
	RectangleStruct TitleBarRect;         // +0x0C
	RectangleStruct LoadBarSHPRect;       // +0x1C
	RectangleStruct LoadScreenSHPRect;    // +0x2C
	WideChar const * LoadMessage = nullptr;  // +0x3C  the string table's text
	WideChar const * LoadBriefing = nullptr; // +0x40  the string table's text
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
