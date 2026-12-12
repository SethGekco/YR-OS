#pragma once

#include <cstdint>

#include "core/basicstructures.h"
#include "runtime/noticesink.h"

class ColorScheme;
class LoadProgressManager;
class Surface;
struct SHPStruct;

// The loading screen between the menu and a scenario (global instance at
// 0xAC4F58). Names and offsets from YRpp's ProgressScreenClass.h; YRpp's
// field_0 is the vtable (0x7F0064, one slot). The constructor, destructor,
// accessors, progress questions, the shape loading (0x642C20) and the
// layout (0x642C80) are converted.
class ProgressScreenClass : public INoticeSource
{
public:
	// The global instance, made by the initializer 0x642980 (the
	// constructor, then the exit-time destructor 0x6429A0 registered).
	static ProgressScreenClass Instance; // 0xAC4F58

	// The fields from MainProgress on are zeroed (PlayerSide and field_78
	// -1), and the eight player progresses. LoadManager and the bytes and
	// words the constructor does not write (+0x63, +0x71 .. +0x74) are zero
	// here.
	ProgressScreenClass();

	// The shape at +0x54 is freed when +0x58 says it is owned (the flag is
	// then cleared); the pointer is nulled either way. Not virtual.
	~ProgressScreenClass();

	ProgressScreenClass(ProgressScreenClass const &) = delete;
	ProgressScreenClass & operator=(ProgressScreenClass const &) = delete;

	// INoticeSource's slot (+0x00), the vtable's only entry: keeps `sink`
	// (the loading manager, or null) as LoadManager.
	void Attach_Sink(INoticeSink * sink) override;

	// (?) Starts a loading display: `total` is the value that counts as
	// done (MainProgress), `players` the number of players (TotalPlayers),
	// whose progresses are zeroed (as many as the signed count, none for 0
	// or less); field_60 is set; a non-null `window` becomes hWnd, while
	// for none the hidden surface (DSurface::Hidden) is filled with colour
	// 0 and hWnd is kept; PlayerStartSpot is nulled and field_7C set to -1.
	// Named by behavior.
	void Start(double total, char players, void * window);

	// (?) Clears field_60, which Start sets. Named by behavior.
	void Stop();

	// Loads the shape `shapeName` (FileSystem::LoadWholeFileEx, field_58
	// telling whether it was read from disk) after freeing the old one as
	// FreeShape does; nothing at all for a null name. When the shape is
	// had: a non-null `backgroundName` is kept in field_5C and drawn full
	// screen (Load_Title_Picture, not shown yet), and `value` goes to
	// field_74 (a ConvertClass * at the executable's calls, held
	// pointer-sized).
	void LoadShape(char const * shapeName, char const * backgroundName, std::intptr_t value);

	// (?) Places the progress display. For (-1, -1) it is centred in the
	// battlefield (TacticalClass::ViewBounds): its width is a line of
	// fifteen 'W' in the current font, the side icon (GDlgSupp::SideIcon
	// of side 0, when `withIcons`) and the shape's first frame, with 0x24
	// pixels more; its height the tallest of the icon, the frame plus 6
	// and the font's line, plus 4, times TotalPlayers when there are more
	// than one. Each half is (view - size) / 2 rounded toward zero. Any
	// other position is taken as it is. Then PlayerStartSpot, field_70
	// (`withIcons`) and field_71 are set. Named by behavior.
	void SetLayout(int x, int y, void * startSpot, char withIcons, char flag71);

	// (?) Frees the shape at +0x54 when +0x58 says it is owned (the flag
	// is then cleared) and nulls the pointer. Named by behavior.
	void FreeShape();

	// The side whose loading art is shown (the campaign's in single player).
	void SetSide(int side);
	int GetSide() const;

	// (?) The colour scheme of the loading text: "AlliedLoad" for side 0,
	// else "SovietLoad" (ColorScheme::Find, one shade). Named by behavior.
	ColorScheme * GetSideScheme() const;

	// (?) As GetSideScheme, but "LightGrey" in a LAN or Internet game
	// (GameMode 3 or 4) when the first entry of NodeNameType::Array is an
	// observer (SpectatorFlag -1). The list is not checked for entries.
	// Named by behavior.
	ColorScheme * GetLocalScheme() const;

	// (?) The colour scheme of player `player`: in a LAN or Internet game
	// an observer's (SpectatorFlag -1) is the scheme of colour -2 (read
	// before the range check, as in the original); otherwise, for 0 to 7,
	// the scheme of NodeNameType::GetColor() through
	// PlayerColorToColorScheme and ColorScheme::Array; null outside that
	// range. Reads nothing of `this`. Named by behavior.
	ColorScheme * GetPlayerScheme(int player) const;

	// (?) Stores `value` in field_78. Named by behavior.
	void SetField78(int value);

	// (?) A player's progress, `percent` of MainProgress (MainProgress *
	// 0.01 * percent, kept at most MainProgress), for player `player`
	// (unchecked, as in the original). When it changed: the load manager is
	// told (slot 0, message 0x11AE) while one is set and the display runs
	// (field_60), and the display is drawn again: a window is sent WM_PAINT,
	// otherwise Draw(x, y). The mean percentages before and after are
	// computed for the load manager's message (which does not read them).
	// Named by behavior.
	void SetPlayerProgress(int player, double percent, int x, int y);

	// (?) SetPlayerProgress adding instead of setting: player `player`'s
	// progress (unchecked) grows by `percent` of MainProgress (MainProgress
	// * 0.01 * percent, added to it; kept at most MainProgress); when it
	// changed the display is drawn again (a window is sent WM_PAINT,
	// otherwise Draw(x, y)). Then, changed or not, the load manager is told
	// (slot 0, message 0x11AE) whenever one is set, whether the display
	// runs (field_60) or not. The mean percentages before and after are
	// computed for its message (which does not read them). No caller in the
	// executable. Named by behavior.
	void AddPlayerProgress(int player, double percent, int x, int y);

	// (?) Draws the display while it runs (field_60) and has its shape. In
	// a window: the first player's bar (DrawBar) at the corner of its
	// control 0x639 (UI::GetDisplayRect), on DSurface::Alternate without
	// a scheme. Otherwise at (x, y) ((-1, -1): field_68, field_6C):
	// one player (TotalPlayers 1) under PlayerStartSpot's name (in a
	// campaign the empty string for none, with the side's scheme; else the
	// first node's name and colours), or each node by its name and colours,
	// then DSurface::Hidden shown (DisplayClass::UpdatePrimarySurface).
	// Named by behavior.
	void Draw(int x, int y);

	// (?) One player's row at `origin` (row `player` down: each row is
	// GetRowSize's height): the bar (DrawBar, on DSurface::Hidden), with
	// `withIcon` the side's flag (the node's country, the observer flag for
	// an observer in a LAN or Internet game) copied next to it through
	// PCX::BlitToSurface (magenta transparent), and the name (DrawName)
	// after it. Named by behavior.
	void DrawPlayer(ColorScheme * scheme, WideChar const * name, Point2D const * origin, int player, bool withIcon);

	// (?) The bar: with field_71 its frame (the shape's first frame,
	// grown by 3) outlined in `scheme`'s colour (slot 22), then the shape's
	// first frame drawn clipped to `share` of its width, 3 pixels in from
	// (x, y), with field_74's drawer, else `scheme`'s (else
	// ShapeButtonClass::PalettePal for none, the scheme "DarkRed" found for
	// the outline). Named by behavior.
	void DrawBar(int x, int y, double share, Surface * surface, ColorScheme * scheme);

	// (?) `name` (taken as the format) printed at (x, y) on DSurface::Hidden
	// in `scheme`, style 0x19, clipped to `width` (-1: a line of fifteen
	// 'W') across and a line down. Named by behavior.
	void DrawName(int x, int y, WideChar const * name, ColorScheme * scheme, int width);

	// (?) The sizes the layout is made of. GetFrameSize: the shape's first
	// frame plus 6 each way. GetIconSize: side 0's flag (0, 0 without one).
	// GetTextSize: a line of fifteen 'W' and the font's line height (a
	// __fastcall). GetRowSize: a row (the line, the flag with `withIcon`,
	// the frame and 0x24 across; the tallest of the flag, the frame plus 6
	// and the line, plus 4, down), `rows` rows high when more than one.
	// Named by behavior.
	void GetFrameSize(int * width, int * height) const;
	void GetIconSize(int * width, int * height) const;
	static void GetTextSize(int * width, int * height);
	void GetRowSize(int * width, int * height, int rows, bool withIcon) const;

	// (?) The top of row `row` of a column starting at `top`: `top` plus
	// `row` times GetRowSize's height of one row (the tallest of the flag
	// with `withIcon`, the frame plus 6 and the line, plus 4). The widths
	// are asked as GetRowSize asks them (the flag's, the fifteen 'W') and
	// not used. No caller in the executable. Named by behavior.
	int GetRowTop(int top, int row, bool withIcon) const;

	// (?) Where within a row its parts start, from the row's height as
	// GetRowSize has it (the tallest of the frame (someSHP's frame 0 plus
	// 6), the flag with `withIcon` and the font's line; the flag and the
	// fifteen 'W' asked as GetRowSize asks them), the answers halved
	// toward zero. GetFrameTop (0x6430C0): the height less the frame's
	// (asked again) and 2. GetIconTop (0x6431C0): the height plus 4 less
	// side 0's flag's height (asked again whatever `withIcon`; 0 without
	// one). GetTextTop (0x6432C0): the height plus 4 less the line height
	// (the font and its fifteen 'W' asked again). __thiscalls with no
	// caller in the executable. Named by behavior.
	int GetFrameTop(bool withIcon) const;
	int GetIconTop(bool withIcon) const;
	int GetTextTop(bool withIcon) const;

	// (?) Side 0's flag's size at (`x`, `y`) (0 by 0 without one) as the
	// place `flag` is copied to on DSurface::Hidden, magenta (0xFF, 0,
	// 0xFF packed with the display's shifts in line) its transparent
	// colour (PCX::BlitToSurface), unless there is no hidden surface or it
	// is lost. Three stack arguments (ret 0xC), ECX not read; no caller
	// (DrawPlayer has it in line). Named by behavior.
	static void DrawFlag(int x, int y, Surface * flag);

	// (?) Whether hWnd is set. Named by behavior.
	bool HasWindow() const;

	// (?) Forgets hWnd. Named by behavior.
	void ClearWindow();

	// (?) Player `player`'s share of the whole, PlayerProgresses[player] /
	// MainProgress, for a player below TotalPlayers (signed); for any
	// other the whole itself (MainProgress, not 1). Each division chops to
	// 53 bits (fpu.h). Named by behavior.
	double GetPlayerShare(int player) const;

	// (?) The players' mean share: the progresses of the first
	// TotalPlayers (signed) summed from 0.0, divided by the count, then by
	// MainProgress, each step chopped to 53 bits; with no players 0 / 0
	// (NaN). Named by behavior.
	double GetMeanShare() const;

	LoadProgressManager * LoadManager = nullptr;   // +0x04
	double PlayerProgresses[8];                    // +0x08
	// YRpp declares MainProgress and field_4C as two ints; the executable
	// reads and writes the eight bytes as one double (fldl / fdivl +0x48),
	// the value Start's caller counts as done (100.0 at the calls seen).
	double MainProgress;                           // +0x48
	void * PlayerStartSpot;                        // +0x50  (?) a WideChar name (Draw)
	SHPStruct * someSHP;                           // +0x54
	bool field_58;                                 // +0x58  (?) someSHP is owned (freed with it)
	char field_59 = 0;                             // +0x59
	char field_5A = 0;                             // +0x5A
	char field_5B = 0;                             // +0x5B
	char const * field_5C;                         // +0x5C  (?) the background picture's name (LoadShape)
	bool field_60;                                 // +0x60  (?) set by Start, cleared by Stop
	char TotalPlayers;                             // +0x61  read signed (movsx)
	char field_62;                                 // +0x62
	char field_63 = 0;                             // +0x63
	void * hWnd;                                   // +0x64  HWND
	int field_68;                                  // +0x68  (?) the display's left (SetLayout)
	int field_6C;                                  // +0x6C  (?) the display's top (SetLayout)
	char field_70;                                 // +0x70  (?) side icons shown (SetLayout)
	char field_71 = 0;                             // +0x71
	char field_72 = 0;                             // +0x72
	char field_73 = 0;                             // +0x73
	std::intptr_t field_74 = 0;                    // +0x74  (?) a ConvertClass *: the bar's drawer (DrawBar)
	int field_78;                                  // +0x78
	int field_7C;                                  // +0x7C
	int PlayerSide;                                // +0x80  -1 until set; the campaign's side in single player
};
