#pragma once

class ColorScheme;
class LoadProgressManager;
struct SHPStruct;

// The loading screen between the menu and a scenario (global instance at
// 0xAC4F58). Names and offsets from YRpp's ProgressScreenClass.h; YRpp's
// field_0 is the vtable (0x7F0064, one slot). The constructor, destructor,
// accessors, progress questions, the shape loading (0x642C20) and the
// layout (0x642C80) are converted.
class ProgressScreenClass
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

	// Slot 0 (+0x00), the vtable's only entry: stores `manager` in
	// LoadManager. Named by behavior (?).
	virtual void SetLoadManager(LoadProgressManager * manager);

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
	// field_74.
	void LoadShape(char const * shapeName, char const * backgroundName, int value);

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
	void * PlayerStartSpot;                        // +0x50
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
	int field_74 = 0;                              // +0x74
	int field_78;                                  // +0x78
	int field_7C;                                  // +0x7C
	int PlayerSide;                                // +0x80  -1 until set; the campaign's side in single player
};
