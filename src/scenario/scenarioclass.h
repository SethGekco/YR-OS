#pragma once

#include "core/basicstructures.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

// The current scenario. Only the fields the converted functions touch are
// declared; names from YRpp's ScenarioClass.h. Converted methods: gamemd
// 0x68BCC0 / 0x68BD80.
// Bits of ScenarioClass::SpecialFlags (YRpp ScenarioFlags, in its order).
enum class ScenarioFlag : unsigned int
{
	CTFMode = 0x10,
	Inert = 0x20,
	TiberiumGrows = 0x40,
	TiberiumSpreads = 0x80,
	MCVDeploy = 0x100,
	InitialVeteran = 0x200,
	FixedAlliance = 0x400,
	HarvesterImmune = 0x800,
	FogOfWar = 0x1000,
	TiberiumExplosive = 0x4000,
	DestroyableBridges = 0x8000,
	Meteorites = 0x10000,
	IonStorms = 0x20000,
	Visceroids = 0x40000,
};

// A trigger variable of the scenario (YRpp Variable): its name and whether
// it is set. 0x29 bytes, unaligned.
struct ScenarioVariable
{
	char Name[40] = {};  // +0x00
	bool Value = false;  // +0x28
};

class CCINIClass;
class CellClass;
class CRCEngine;
class INIClass;
class ObjectClass;
class TechnoTypeClass;
struct IStream;

// A lighting setting of the map (YRpp ScenarioClass.h: TintStruct and
// LightingStruct, 0x14 bytes): the tint in thousandths of full light, then
// the two values YRpp calls Ground and Level.
struct LightingTint
{
	int Red = 0;    // +0x00
	int Green = 0;  // +0x04
	int Blue = 0;   // +0x08
};
struct LightingStruct
{
	LightingTint Tint;  // +0x00
	int Ground = 0;     // +0x0C
	int Level = 0;      // +0x10
};
static_assert(sizeof(LightingStruct) == 0x14);

// The bits of ScenarioClass::SpecialFlags (and of the copy
// EventClass::SpecialFlags keeps) a fresh scenario starts with.
namespace ScenarioFlags {

// (?) Bits 3, 7 (TiberiumSpreads) and 15 (DestroyableBridges) set, bits 19
// and up kept, the rest (CTFMode, Inert, TiberiumGrows, MCVDeploy ..
// TiberiumExplosive, Meteorites, IonStorms, Visceroids) cleared: `flags &
// 0xFFF88088 | 0x8088`. Named by behavior (thiscall on the flags word;
// the scenario's constructor and 0x52F620 call it).
void Reset(unsigned & flags);

// (?) Does nothing (a lone `ret`, thiscall on a flags word):
// ReadScenarioINI calls it on EventClass::SpecialFlags once the map's
// [Basic] is read. Named by behavior.
void Nothing(unsigned & flags);

// (?) Whether two flags words agree in the flags' bits, 0 .. 18 (a
// thiscall on the first, the second by pointer; bits 19 and up are not
// compared). The saved game's options check (0x5B67F0) asks it of the
// session's flags. Named by behavior.
bool Same(unsigned const & flags, unsigned const & other);

// (?) The flags from the [SpecialFlags] section of `ini` (a thiscall on
// the flags word; the section is looked up afresh, INIClass::Reset
// first): TiberiumExplosive, MCVDeploy, InitialVeteran, IonStorms,
// Meteorites and Visceroids always; TiberiumGrows, TiberiumSpreads,
// DestroyableBridges, FixedAlliance, FogOfWar, Inert and HarvesterImmune
// only in a campaign or in Armageddon mode. Each key defaults to its
// bit's current state. Named by behavior.
void Read(unsigned & flags, INIClass & ini);

// (?) The flags written to the [SpecialFlags] section of `ini` (0x6B8B30;
// wave 22u, a thiscall on the flags word): each as a boolean
// (INIClass::WriteBool), in the order TiberiumGrows, TiberiumSpreads,
// TiberiumExplosive, DestroyableBridges, MCVDeploy, InitialVeteran,
// FixedAlliance, HarvesterImmune, FogOfWar, Inert, IonStorms, Meteorites,
// Visceroids. The scenario's INI writer (0x68AD70) calls it. Named by
// behavior.
void Write(unsigned const & flags, INIClass & ini);

} // namespace ScenarioFlags

class ScenarioClass
{
public:
	static int const WaypointCount = 702;
	static int const GlobalVariableCount = 50;
	static int const LocalVariableCount = 100;

	// The one scenario; YRpp's ScenarioClass::Instance.
	static ScenarioClass * Instance;  // 0xA8B230

	// The tests' double and the loading path's start: the declared
	// fields' own initial values (the executable's constructor is the
	// tagged one below).
	ScenarioClass() = default;

	// Selects the executable's constructor (0x6832C0).
	struct InitTag
	{
	};

	// The scenario as the executable makes one (YRpp's ScenarioClass()):
	// Random seeded with 0, ElapsedTimer and PauseTimer started now on the
	// system clock with nothing left, the mission timer, ShroudRegrowTimer,
	// FogTimer, IceTimer, unknown_timer_123c, AmbientTimer and
	// unknown_timer_34C0 started at the current frame with nothing left,
	// MissionTimerText emptied, the three unit lists empty (growth 10),
	// Set_Defaults run, the low byte of unknown_3598 and IsRandom cleared,
	// SpecialFlags reset (ScenarioFlags::Reset), TechLevel 1, CampaignIndex
	// -1, NextScenario and AltNextScenario empty, every waypoint
	// UndefinedWaypointCell, Name, UINameLoaded and the briefing text
	// (+0x1450) empty (wcscpy of the empty string 0x887734), FileName,
	// +0x1C50 and UIName empty; every global and local variable's name
	// emptied and, when it was set, cleared with VariablesChanged set and
	// the tags told (TagClass::NotifyGlobalChanged / NotifyLocalChanged
	// with its index); the four views 0. The member initializers have
	// made the generator and the lists already; the body repeats what the
	// executable stores.
	explicit ScenarioClass(InitTag);

	// Copies waypoint `index` to `dest`. The index is not checked.
	void GetWaypointCoords(CellStruct * dest, int index) const;

	// True when `index` is in range and the waypoint is not the "no waypoint"
	// cell.
	bool IsDefinedWaypoint(int index) const;

	// (?) Counts UniqueID up by one and returns the new value: the number
	// AbstractClass's constructor gives each object (0x410230 stores it at
	// +0x0C).
	int NextUniqueID();

	// Brings the three channels of a lighting tint (1000 = full) into
	// range: at most 1000, nothing below 1 (those become 0), and at detail
	// levels 0, 1 and 2 rounded down to a multiple of 128, 64 and 32 (so
	// few distinct light levels are built at low detail).
	static void ScenarioLighting(int * red, int * green, int * blue);

	// Relights everything drawn through a light: every LightConvertClass
	// of LightConvertClass::Array, the LightConvert of every scheme of
	// ColorScheme::Array with more than one shade row, and the first
	// GetNumberOfSchemes schemes of every extra palette (the palette walk
	// stops at the first palette without schemes; quirk kept: those first
	// schemes are both shade counts of the first colours, not one of
	// each colour), all with (`red`, `green`, `blue`, `tint`); then the
	// cells' lighting (UpdateCellLighting) and the sidebar redrawn
	// (MapClass::RedrawSidebar(1)). The scenario's initializers pass -1,
	// -1, -1, false; the tint actions the tint times 10. A __fastcall
	// static (`red` in ECX, `green` in EDX).
	static void RecalcLighting(int red, int green, int blue, bool tint);

	// Relights the extra palettes only: the first GetNumberOfSchemes
	// schemes of each palette of the scheme table, walked with one
	// HashIterator until the walk answers null (the first palette without
	// schemes ends it), each scheme's LightConvert updated with (`red`,
	// `green`, `blue`, `tint`) (slot 1). The same walk RecalcLighting has
	// in line; nothing in the executable calls this copy. Quirk kept: the
	// count is the colour table's, not the palette's: a palette's list
	// holding fewer schemes (made before colours were added) is read past
	// its end, as in RecalcLighting (see FIX ScenarioPaletteSchemesShort).
	// A __fastcall static (`red` in ECX, `green` in EDX).
	static void UpdateHashPalLighting(int red, int green, int blue, bool tint);

	// The map's light for the effect under way: during a nuke flash fading
	// in (status 1) or a chrono screen effect, NukeAmbient and NukeLighting;
	// else during a lightning storm IonAmbient and IonLighting; else while
	// the psychic dominator runs (status neither 0 nor 5)
	// DominatorAmbient and DominatorLighting. That ambient light becomes
	// AmbientTarget and the lighting's tint times ten is RecalcLighting's
	// (tinted). With none of them the map's own AmbientOriginal is the
	// target and RecalcLighting gets -1, -1, -1, untinted.
	static void UpdateLighting();

	// The cells' lighting brought up to date (a static in the executable,
	// which never reads ECX): every cell of the map, in the cell walk's
	// order (MapClass::CellIteratorReset / CellIteratorNext), recomputes its
	// own (CellClass::UpdateCellLighting). The walk needs the map's cells.
	static void UpdateCellLighting();

	// (?) Puts `object` on the map at `cell` or as near it as it finds
	// room: first `cell` itself, then, for each distance from `distance`
	// up to 31, eight cells around it at that distance in turn (N, NE, E,
	// SE, S, SW, W, NW, from a direction the scenario's randomizer picks;
	// clamped into MapCoordBounds), then the same eight again each moved
	// up to one cell either way at random. A cell is tried when it lies in
	// the usable area (with the level), is not `cell` itself (after the
	// first try) and holds no techno, or holds infantry and `object` is
	// infantry: the object is unlimboed (slot 54, facing 0) at the cell's
	// centre on the ground there. True once that worked; false when every
	// distance up to 31 failed (or at once for a `distance` of 32 or more
	// after the first try). A __fastcall free function in the executable
	// (`object` in ECX, `cell` in EDX). Named by behavior.
	static bool PlaceNear(ObjectClass * object, CellStruct const & cell, int distance);

	// (?) The value of global variable `index` (0 to 49) into `*value`;
	// false, and `*value` untouched, for an index outside that range.
	bool GetGlobalVariable(int index, bool * value) const;

	// (?) The same for local variable `index` (0 to 99).
	bool GetLocalVariable(int index, bool * value) const;

	// (?) The same by name: the first global (local) variable whose name
	// is `name` (strcmp, case counts) into `*value`, true; false and
	// `*value` untouched when no variable has the name. Named by behavior;
	// nothing calls them.
	bool GetGlobalVariableByName(char const * name, bool * value) const;
	bool GetLocalVariableByName(char const * name, bool * value) const;

	// (?) The index of the first global (local) variable named `name`
	// (strcmp), -1 when none is. Named by behavior; nothing calls them.
	int FindGlobalVariable(char const * name) const;
	int FindLocalVariable(char const * name) const;

	// (?) The map's [VariableNames] written from the local variables: the
	// section emptied (INIClass::Clear), then for each variable with a
	// name the key "n" (its index) and the value "name,0" or "name,1"
	// (wsprintfA into 12 and 128 bytes). True. Named by behavior; nothing
	// calls it.
	bool WriteVariableNames(INIClass & ini);

	// (?) The number of local variables with a name. Named by behavior;
	// nothing calls it.
	int CountLocalVariables() const;

	// (?) The index of the first local variable without a name, -1 when
	// all 100 have one. Named by behavior; nothing calls it.
	int FirstFreeLocalVariable() const;

	// (?) The world coordinates of the cell waypoint `index` holds, lifted
	// by a bridge's height when the cell carries a bridge (cell flags
	// 0x100 or 0x400). The index is not checked.
	CoordStruct * GetWaypointCoords3D(CoordStruct * result, int index) const;

	// (YRpp: ReadStartPoints) The map's [Header]: StartX, StartY, Width,
	// Height and NumberStartingPoints (each -1 when the key is missing),
	// NumCoopHumanStartSpots (its value kept when missing), and for each
	// starting point n from 1 the point Waypoint<n> (0,0 when missing).
	// Only eight points fit: the original writes further ones past the
	// array (over HouseIndices and on); here they are read and dropped.
	// Always true.
	bool ReadStartPoints(INIClass & ini);

	// The scenario's random number generator (trigger delays, ...). Seeded
	// here with 0 only so the class stays default-constructible; the
	// constructor that seeds it is not converted yet.
	// The [SpecialFlags] of the map and the game options folded into them
	// (YRpp ScenarioFlags, a bit-field struct there); ScenarioFlag names
	// the bits.
	unsigned SpecialFlags = 0;            // +0x00
	char NextScenario[0x104] = {};        // +0x04   YRpp's name; the constructor empties it
	char AltNextScenario[0x104] = {};     // +0x108  YRpp's name; the constructor empties it
	int UniqueID = 0;                     // +0x214  YRpp: "defaults to 1,000,000" (by the constructor, not converted); the last number NextUniqueID gave out
	Randomizer Random{0u};                // +0x218
	int Difficulty1 = 0;                  // +0x60C  YRpp's name: the difficulty the triggers are filtered by (0 easy, 1 normal, 2 hard)
	CellStruct Waypoints[WaypointCount];  // +0x632
	// The map's [Header] (ReadStartPoints): the playable rectangle and the
	// multiplayer starting points.
	int StartX = 0;                       // +0x112C
	int StartY = 0;                       // +0x1130
	int Width = 0;                        // +0x1134
	int Height = 0;                       // +0x1138
	int NumberStartingPoints = 0;         // +0x113C
	Point2D StartingPoints[8] = {};       // +0x1140
	int HouseIndices[16] = {};            // +0x1180  starting position -> index into HouseClass::Array
	CellStruct HouseHomeCells[8] = {};    // +0x11C0  YRpp's name: each starting position's cell (RMG::StartsToScenario copies the generator's)
	// YRpp's name: the map's houses are played in teams (multiplayer
	// alliances are then left alone, HouseClass::AllyAIHouses).
	bool TeamsPresent = false;            // +0x11E0
	int NumCoopHumanStartSpots = 0;       // +0x11E4  YRpp's name
	CDTimerClass MissionTimer;            // +0x11E8  the countdown shown on screen (StartTime +0x11E8, TimeLeft +0x11F0)
	WideChar const * MissionTimerTextCSF = nullptr; // +0x11F4  the timer's caption as shown (the string table's value)
	char MissionTimerText[0x20] = {};     // +0x11F8  the caption's label
	// YRpp's name: the countdown of the ambient light's steps toward
	// AmbientTarget (the screen effects restart it with one frame left).
	CDTimerClass AmbientTimer;            // +0x1248
	int TechLevel = 0;                    // +0x1254  the campaign mission's number, which themes are gated by
	int Theater = 0;                      // +0x1258  YRpp TheaterType: 0 temperate, 1 snow, 2 urban, 3 desert, 4 new urban, 5 lunar
	// (?) Waypoint helpers, named by behavior: the map's cell at waypoint
	// `index`; waypoint `index` set to `cell`; every waypoint set to
	// UndefinedWaypointCell. The index is not checked.
	CellClass * GetWaypointCell(int index) const;
	void SetWaypoint(int index, CellStruct cell);
	void ClearWaypoints();

	// (?) Waypoint `index` set to UndefinedWaypointCell (unchecked); the
	// name (Waypoint::Name) of the first waypoint that is
	// UndefinedWaypointCell, "" when every one is set. Named by behavior;
	// nothing calls them.
	void ClearWaypoint(int index);
	char const * FirstFreeWaypointName() const;

	// (?) The CD the game in progress plays from: in a campaign (GameMode
	// 0) the campaign's (CampaignClass::idxCD of ScenarioClass::Instance's
	// CampaignIndex; 0 for CampaignIndex -1), else the side (SideIndex) of
	// the first lobby node's country (-3, the random one, as country 0).
	// The node and the indices are not checked. A free function in the
	// executable. Named by behavior; nothing calls it.
	static int Required_CD();

	// (?) The house index of starting position `position` (0..15), -1
	// outside that. Named by behavior.
	int GetHouseIndex(int position) const;

	// (?) Takes `name` as the scenario's file name: at most 260 bytes,
	// the last one always 0. Nothing for null. Named by behavior.
	void SetFileName(char const * name);

	// (?) Sets global variable `index` to `value` and answers what it was
	// before; a change is flagged in VariablesChanged and told to the tags
	// (TagClass::NotifyGlobalChanged). An index of 50 or more answers
	// false and changes nothing. Named by behavior.
	bool SetGlobalVariable(unsigned index, bool value);

	// (?) The same for local variable `index` (below 100;
	// TagClass::NotifyLocalChanged). Named by behavior.
	bool SetLocalVariable(unsigned index, bool value);

	// (?) The same by name: the first global (local) variable whose name
	// is `name` (strcmp, case counts) set to `value`, answering what it
	// was. Quirk kept: a name no variable has answers true. Named by
	// behavior (a plain overload would be ambiguous with the index ones
	// for a literal 0).
	bool SetGlobalVariableByName(char const * name, bool value);
	bool SetLocalVariableByName(char const * name, bool value);

	// (?) The map's [VariableNames]: every local variable's name emptied,
	// then for the first min(keys, 100) keys, the key's number (atoi) the
	// variable, the value's first comma-separated field its name and the
	// second, when there is one, its value (atoi, non-zero is true). True.
	// Guards (the original's are unchecked): a number outside 0..99 skips
	// the key, a name is cut to 39 characters and an empty value gives an
	// empty name (the original takes the length of a null pointer there).
	// Named by behavior.
	bool ReadVariableNames(INIClass & ini);

	// (?) The map's [Waypoints]: for each waypoint n (0..701) the integer
	// under the key "n" (0 by default), y * 1000 + x (0 for the "no
	// waypoint" cell UndefinedWaypointCell); every waypoint that is not
	// that cell sets flag 4 on its map cell (MapClass::GetCellAt). Named
	// by behavior.
	void ReadWaypoints(INIClass & ini);

	// (?) The other way: [Waypoints] emptied (INIClass::Clear of the whole
	// section), then every waypoint that is not UndefinedWaypointCell
	// written under the key "n" as y * 1000 + x (WriteInteger, plain).
	// Named by behavior; the map writer (0x4AD7E0) calls it. Wave 19b.
	void WriteWaypoints(INIClass & ini);

	// (?) The global variables' names from [VariableNames] (the rules'):
	// at most 50 keys, each key's number the variable's index and its
	// value, up to 39 characters, the name (ReadString with no default
	// into the 40-byte name: an entry without a value empties the name).
	// The values are left alone. Answers true. The array is indexed with
	// the key's number unchecked (see FIX ScenarioVariableIndex). Named
	// by behavior; the
	// scenario's start (0x599650) calls it. Wave 19b.
	bool ReadGlobalVariableNames(INIClass & ini);

	// (?) The four functions that stop and restart the game for a
	// scripted pause, named by behavior. They read the scenario through
	// Instance (statics in the executable too; PauseFor is a __fastcall
	// with the seconds in ECX).
	//
	// LockUserInput: the player may not give orders: the band selection
	// is cancelled (ScrollClass::CancelBand), the cursor hidden unless it
	// already is (WWMouseClass slot 3 when its hide count is 0),
	// UserInputLocked and its global twin Unsorted::UserInputLocked
	// (0xA8ED9C) set, the input manager told
	// (InputManagerClass::DoSomething, a seam) and InputUnlockFrame
	// cleared.
	//
	// UnlockUserInput: the reverse: when UserInputLocked is set the cursor
	// is shown until its hide count is 0 (slot 4), then both flags are
	// cleared, the input manager told and InputUnlockFrame cleared.
	//
	// PauseFor: one more pause. With `seconds` the pause timer (on the
	// SystemTimer clock) runs seconds x 60 ticks from now and IsGamePaused
	// is set; nothing more when it was set already. The first pause
	// (PauseCount 0) pauses the sound (Audio::Pause), stops the elapsed
	// timer in campaign and skirmish games, remembers in
	// InputWasLockedBeforePause whether the input was locked, and locks
	// it (LockUserInput's steps) when it was not. PauseCount goes up.
	//
	// EndPause: one pause less; nothing at PauseCount 0. When the last one
	// ends, the input is unlocked (UnlockUserInput's steps) unless it was
	// locked before the pause, a stopped elapsed timer starts again and
	// the sound resumes (Audio::Resume).
	// (?) The multiplayer start cells, written to `out` (a vector built
	// by this static in the original: the result in ECX). As many as the
	// larger of the defined start waypoints (the first of waypoints 0..7
	// that is unset ends them) and the lobby's players
	// (NodeNameType::Array) less the observers plus the session's AI
	// players: waypoint i for each i below that number that is set
	// (waypoints past the eighth are read too, up to 701), then, while
	// short, random cells: x in 10 .. Right - 10 plus the map's Left, y in
	// 0 .. Bottom - 10 plus its Top plus 10 (MapCoordBounds; the y drawn
	// first from Scenario's Random), each moved by MapClass::NearByLocation
	// (wheeled, any zone, an 8 x 8 space, bridges allowed) and kept unless
	// it comes back unset. A list that cannot grow keeps the loop going,
	// as in the original. Named by behavior; the multiplayer modes place
	// the houses' bases with it.
	static void StartingCells(DynamicVectorClass<CellStruct> * out);

	// The houses of a multiplayer game made (YRpp's name; a static, ECX is
	// not read). First every lobby player (NodeNameType::Array, its count
	// read once) whose Country is -3 gets SetCountry(0) and Observer is
	// cleared. Then the players, lowest Color first (the earlier slot on a
	// tie; a player once taken is skipped): a new HouseClass of the
	// player's country (HouseTypeClass::ArrayItems, unchecked), named
	// "<human player>" (in an Internet game, GameMode 4, the player's Name
	// narrowed through Wstring::FromWide, up to 20 characters; empty for a
	// null text), its UIName the player's Name (wcsncpy of 21 characters,
	// the last cleared), human, SetColorSchemeAndCredits(Color, Country,
	// the session's Money), ColorSchemeIndex from PlayerColorToColorScheme,
	// SetColorFromScheme and UpdateLaserColor, StartPoint from
	// GetStartPoint, Team from the node; the first slot's house becomes
	// HouseClass::CurrentPlayer (IsInPlayerControl set), an observer's
	// (SpectatorFlag -1) HouseClass::Observer; TechLevel is
	// Unsorted::TechLevel, AssignHandicap(1), and the node's HouseIndex the
	// house's ArrayIndex. Then the session's AI slots in order while fewer
	// than AIPlayers were made, skipping a country of -1 or -3: a computer
	// house of that country (TechLevel, SetColorSchemeAndCredits(color,
	// country, Money), the colour's scheme, StartPoint and Team from the
	// slot; a Team other than -1 sets TeamsPresent), named "Computer" and
	// TXT_COMPUTER (wcscpy, bounded to 21 here), IQLevel2 the rules'
	// MaxIQLevels outside a campaign, AssignHandicap(difficulty), the
	// difficulty one easier (above 0) with CompEasyBonus when more than one
	// player is in the lobby. Last the houses "Neutral" and "Special" (the
	// HouseTypeClass names), each with the scheme "LightGrey" (53 shades)
	// and SetColorFromScheme. Quirk kept: a player whose Color is -1 resets
	// the search, so the next untaken slot wins.
	static void AssignHouses();

	// YRpp's StartScenario (a __fastcall static: `name` in ECX, `briefing`
	// in DL, `campaign` on the stack). A null or empty name with a
	// campaign other than -1 is the name at 0xA83E48 while
	// DisplayClass::unknown_A8ED5D is set, else that campaign's first
	// scenario (CampaignClass +0x9C). CampaignIndex takes `campaign`, the
	// name goes into FileName (upper-cased, _strupr). The required CD:
	// none (-1), then in a campaign (GameMode 0) the campaign's disc when
	// there is one; in another game the chosen map's (ScenarioIndex of
	// the session's options, when not -1) first CD unless the disc in the
	// drive (asked with a timeout of 60) is one of the map's. Then
	// SessionClass's Suspended goes up and the CD is asked for
	// (CD::ForceAvailable, platform/cd.h); without it: false, Suspended
	// left raised. With it Suspended goes down again, the mouse is hidden
	// (slot 3), and a scenario file of that name (CCINIClass over a
	// CCFileClass) with a [Basic] Intro movie (else Brief) stops the theme
	// at once and plays that movie (PlayMovieByIndex with 1, 1, 1). The
	// LOADING theme plays and the scenario is read (Read_Scenario); when
	// that fails the mouse is shown (slot 4) and the answer is false.
	// Otherwise: the dropship loadout screen when StartingDropships is
	// above 0; with `briefing` the ActionMovie (PlayMovieByIndex); the
	// video mode changed to the options' ScreenWidth x ScreenHeight when
	// the window is of another size; the owner-drawn frame unloaded
	// (OwnerDraw::UnloadFrame); the options applied (GameOptionsClass::
	// Set); the hidden surface cleared (slot 6, colour 0) and put on the
	// screen (UpdatePrimarySurface(true, Hidden, null)); ElapsedTimer
	// started when stopped; the scenario's theme queued (ThemeIndex) or,
	// with -1, the theme stopped with a fade; the IME off; ScenarioStarted
	// and TacticalActive set; true. Leaving, an Internet game (GameMode 4)
	// clears WOL's away state (WOL::Set_Away(false, "")) on both answers.
	//
	// The original formats "<BriefMovie's name>.VQA" (wsprintfA into a
	// stack buffer of 28 bytes) when BriefMovie is set and never reads
	// it: left out. A null name with campaign -1 is read through null
	// (see FIX StartScenarioNullName); the name is copied into FileName
	// unbounded (strcpy; see FIX StartScenarioFileNameBound).
	static bool StartScenario(char const * name, bool briefing, int campaign);

	// (?) The scenario file read and the scenario set up (a __fastcall
	// static, the name in ECX; called by StartScenario). The name (copied
	// to the stack, unbounded there: cut at 0x103 characters here) ends
	// in ".SED" (compared without case) for a generated map: IsRandom.
	// CurrentFrame is 0, the low byte of unknown_3598 set and ScenarioInit
	// counted up for the read. Outside Armageddon mode the progress screen
	// is started for 100 (one player in a campaign or skirmish, else every
	// node), with the game id caption (TXT_GAME_ID with WOLGameID) in an
	// Internet tournament; the load-progress manager made, laid out and
	// handed to the screen; the player's side (the campaign's idxCD, else
	// the first node's country's side, country -3 counting as 0) kept in
	// PlayerSideIndex and given to the screen; the manager's archives
	// loaded; the bar shape (SPLDBR.SHP with the splash convert in a
	// campaign, else PROGBARM.SHP) and layout set; and in an Internet game
	// of more than one player the UDP broadcast addresses reset and every
	// other node's added with its port (WinsockInterfaceClass slots 12 and
	// 11). A random map is loaded (MapSeedClass::Load) and, when that
	// worked, generated and its houses prepared (Prepare_Houses(true)),
	// its name kept in FileName; any other map is read by
	// Read_Scenario_INI. Without the rules' Shroud the map is unshrouded.
	// A failed read fades the palette, shows TXT_UNABLE_READ_SCENARIO and
	// gives everything back (false). Otherwise the message list is set
	// up, Finish_Start run, the LAN and Internet progress raised (99, and
	// the route server awaited 15 seconds in an Internet game that uses
	// one), the progress 100 (200 for a random map), SawCompletion and
	// OutOfSync cleared, the other players awaited
	// (Wait_For_Players_Loaded) and the Internet squads allied; with all
	// there (outside Armageddon mode) every player's bar is pushed to the
	// end until the screen's mean share reaches 1. Then the screen
	// stopped, the manager's destructor run and every house's starting
	// forces recorded (last house first). True.
	static bool Read_Scenario(char const * name);

	// (?) In a networked game (not a campaign or skirmish): the wait for
	// the other players to finish loading. Two timers on the system clock
	// (300 ticks for the progress resend, 3600 for giving up); the input
	// checked and the game's callback run each round; a modem game with no
	// carrier ends the wait (false). When the give-up timer runs out,
	// every node whose share is below 0.999 is dropped (the house its
	// HouseIndex names disconnected; the host's name and id forgotten when
	// it was the host) and the answer is false. A mean share of 0.9995 or
	// more sends the progress once more (100, 200 for a random map) and
	// answers true; a changed share restarts the give-up timer at 7200;
	// the resend timer, run out, sends the progress and restarts at 60.
	// True at once in a campaign or skirmish. Named by behavior.
	static bool Wait_For_Players_Loaded();

	// (?) The scenario file `name` read (its log line names it; a
	// __fastcall static, the name in ECX and a flag in DL that it never
	// reads): false when the required CD is not there or the file does
	// not load as an INI (CCINIClass::ReadCCFile with the digest); else
	// the name copied to FileName (unbounded there: cut at its end here)
	// and the answer of ReadScenarioINI(ini, false). CurrentFrame is 0.
	static bool Read_Scenario_INI(char const * name, bool unused);

	// (?) The scenario written to the file `name` (a __fastcall static, the
	// name in ECX, the flag in DL; wave 23b, writescenario.cpp). An INI
	// made on the stack; in Armageddon mode (Unsorted::ArmageddonMode) the
	// file's old contents are read into it first when it exists
	// (CCFileClass, ReadCCFile with the digest, no comments), so sections
	// no writer empties survive. Then Write_Basic (`multiplayer` handed
	// on); with `multiplayer` the map seed's preview packed in
	// (MapSeedClass::Instance.Preview's WritePreviewPack when it has a
	// picture, else a PreviewClass made for the occasion, its picture
	// generated, written and deleted), without it the houses
	// (HouseClass::Write_INI_List); the map (DisplayClass::WriteToINI), the
	// terrain, units, infantry, aircraft, buildings, overlays, smudges and
	// tubes; the scripts, task forces, team types and AI triggers (not
	// global) only without `multiplayer` or in Armageddon mode; the
	// trigger types and tag types; the file written (RawFileClass,
	// WriteCCFile with the digest). Named after Read_Scenario_INI.
	static void Write_Scenario_INI(char const * name, bool multiplayer);

	// The scenario set up from `ini` (a __fastcall static: the INI in ECX,
	// `random` in DL; YRpp's name). See readscenario.cpp for the order of
	// its steps. A campaign runs the first part twice: once with
	// MISSIONMD.INI alone, then, after Clear_Scenario, with the map's own
	// <name>.INI read into the rules first. `random` (the generator's
	// call) leaves the houses' preparation (Prepare_Houses) to the
	// caller. False when the side's archives or the [Basic] part fail.
	static bool ReadScenarioINI(CCINIClass & ini, bool random);

	// (?) The houses readied once the map is read (a __fastcall static,
	// `official` in CL): the computer houses left out of a game with
	// fewer players than the rules' Players lose their objects and
	// triggers (when no computer players were asked for); outside
	// Armageddon mode the starting units made (by the game mode when
	// there is one, else Create_Units) with ScenarioInit 0; the progress
	// 0x5D; the crates placed when crates are on (the session's count
	// held between the rules' minimum and maximum); the views centred;
	// every house's base owned by it, each computer house given its
	// difficulty's first-attack delay (the timer at +0x5640 from the
	// current frame; its clock word, an uninitialized stack word in the
	// original, is 0 here) and its money times its difficulty's
	// MultiplayerAICM percentage, each country's WallOwner set unless
	// it is MultiplayPassive, each house and Special made allies; the game
	// mode's alliances; the secret labs; every chat recipient on. Named
	// by behavior.
	static void Prepare_Houses(bool official);

	// (?) The [Basic] part of the map (a thiscall with the INI): the
	// special flags, [Header] (the rectangle, the starting points
	// Waypoint1..N, eight kept), [Basic] (the next maps, the movies, the
	// flags, the theme, NewINIFormat, the carry-over money capped at 1.0,
	// the allowable units and their maximums, half the missing maximums
	// padded with -1, a dropship count of 0 per maximum appended), the
	// variable names, [Ranking] (par times and texts), [Lighting]
	// (percentages kept in hundredths or thousandths, chopped), and the
	// player's house ([Basic] Player in a campaign, else AssignHouses),
	// marked human and in control with dropship 0; the progress 55, 58
	// and 60, with LightConvertClass::ResetAll in Armageddon mode. Always
	// true. Named by behavior.
	bool Read_Basic(CCINIClass & ini);

	// (?) The map writer's [Basic] (emptied first), [Header] (the usable
	// cells' extent and the first eight start waypoints in 60 x 30 pixel
	// columns and rows), [SpecialFlags], [VariableNames] (emptied first),
	// [Ranking] and [Lighting] (emptied first; the integer levels as
	// fractions); the campaign keys (Player, the movies, CarryOverMoney,
	// ...) only when not `multiplayer`. Always true. See writebasic.cpp.
	// Named after Read_Basic.
	bool Write_Basic(CCINIClass & ini, bool multiplayer);

	// (?) The multiplayer starting units (a __fastcall static, `official`
	// in CL; "Creating %d units"): see readscenario.cpp. Named by behavior.
	static void Create_Units(bool official);

	// (?) Every secret lab given its boon (a thiscall the executable makes
	// on the scenario, which it never reads): when there are labs and
	// they are no more than the rules' SecretSum, a list of the indices
	// 0 .. SecretSum - 1 (CanBuild's growth path: AddItem) from which
	// each lab draws one at random (the scenario's randomizer between 0
	// and the count - 1), the drawn index taken out of the list (when it
	// was in it); the index picks a type of SecretInfantry, then
	// SecretUnits, then SecretBuildings (an index past all three gives
	// none), which becomes the lab's SecretProduction when there is one.
	// Named by behavior.
	void Assign_Secret_Labs();

	// (?) A byte nothing in the executable writes (0 in its data): with
	// it set a skirmish also reads TMCJ4F.INI into the rules once its
	// map's objects are read (ReadScenarioINI). Named by behavior.
	static bool ReadSkirmishRules; // 0xA8ED91

	// (?) The views centred on the player's forces: the average Location of
	// every techno (TechnoClass::Array) that is not InLimbo and is
	// IsOwnedByCurrentPlayer, its Z dropped (the sum is kept but the
	// result's Z is 0 / count); with none, the X and Y of the player's base
	// centre (HouseClass::GetBaseCenterCoords of CurrentPlayer, called once
	// for each; unchecked). View4, then View3, View2 and View1 in turn take
	// the cell of that point (each coordinate / 256 toward zero), AltHomeCell
	// takes HomeCell, and the tactical view (when there is one) is set to
	// the point (TacticalClass::SetTacticalPosition). A free function in
	// the executable (0x686890 calls it), named by behavior.
	static void Center_Views();

	// (?) The last steps of starting a scenario (a __fastcall without
	// arguments; callers 0x684620 and 0x599650, not converted), with
	// ScenarioInit raised around the first part: every building's
	// construction options (slot 312); the sidebar redrawn (mode 2);
	// outside Armageddon mode the sidebar shown (TabClass::Activate(1))
	// and, in a campaign (SessionClass GameMode 0), the four views set to
	// the home waypoint (AltHomeCell when the carried-over record's first
	// global, EvadeClass's first byte, is set, else HomeCell) and the
	// radar centred on that cell's middle at the ground's height
	// (GetZPos, RadarClass::CenterView); every tag type's instance
	// (TagClass::GetInstance, asked again for each flag) put on
	// MapClass::MapTags for flag 4, LogicClass::LogicTags for flag 0x10
	// and, for flag 8, the RelatedTags of the house of its first trigger's
	// house type (ArrayIndex, +0xB8). Then each tag type with an AllowWin
	// action adds one to AllowWinBlocks of the house of its first
	// trigger's house type (TypeIndex, +0xB4). With FillSilos each house's
	// money, while more than the first tiberium's Value and storage is
	// left, buys a unit of it (GiveTiberium(1, 0)) for that Value. Then
	// all sight (UpdateAllSight(true, false)), the wave tables, every
	// cell's attributes (RecalcAttributes(-1)), the zones, the path
	// finder's numbering, the subzones and the bridge bodies; the scenario
	// particle system (a GasCloudSys at 0xA80, 0xA80) when there is none;
	// with an OreTwinkle anim type, one twinkle (loop 1, flags 0x600) on
	// each cell with ore that wins a 1 in OreTwinkleChance draw from the
	// scenario's numbers; last the detail rates from the rules
	// (DetailMinFrameRateNormal, DetailBufferZoneWidth). The home
	// waypoint is read unchecked (see FIX FinishStartHomeWaypointBound); a
	// tag whose type has no first trigger or house type, or whose house is
	// not found, is read through null (see FIX StartTagTypeNoTrigger); the
	// first tiberium kind is read without a count (see FIX
	// FinishStartNoTiberium). Named by behavior.
	static void Finish_Start();

	static void LockUserInput();
	static void UnlockUserInput();
	static void PauseFor(int seconds);
	static void EndPause();

	// (?) The display mode switched around a full-screen movie, named by
	// behavior (its log lines: "Toggle display mode to %d x %d", "...back
	// to shell"); a __fastcall with the flag in CL, kept here beside its
	// neighbours. With `game` set, the game window
	// (DSurface::WindowBounds) not already the options' ScreenWidth x
	// ScreenHeight (either side different) is set to it; without, the
	// window is set to ShellWidth x ShellHeight only when BOTH sides
	// differ (a quirk: a window of the shell's width but another height,
	// or the reverse, stays). The setting is Game::ChangeVideoMode
	// (0x560BF0), tail-called:
	// its answer is passed on in EAX, which no caller reads. The log calls
	// (0x4068E0) are compiled out and dropped. Called by
	// TActionClass::PlayMovie (0x6E16D0): false before the movie, true
	// after it.
	static void ToggleDisplayMode(bool game);

	// (?) The scenario's part of a saved game (thiscall, the stream the one
	// argument): the elapsed timer is stopped while it is written (the
	// ticks since its start join the ones gathered; its log line, 0x4068E0,
	// is compiled out and dropped), the object's image (ImageSize bytes,
	// Pack_Image), then the three lists AllowableUnits,
	// AllowableUnitMaximums and DropshipUnitCounts (each its count and 4
	// bytes per entry, a type as its id). A timer that ran is started again
	// from now afterwards. No write's answer is looked at. Named by
	// behavior; ScenarioClass::SaveGame's object writer calls it first.
	void Save(IStream * stream);

	// Not a game function: the image Save writes. The executable writes the
	// object's memory (0x3740 bytes); here the zeroed block gets each
	// declared field at its offset (a pointer as its low 32 bits; the lists
	// travel after the image and stay zero in it, as in the type classes'
	// images). Bytes of fields not declared yet stay zero (MERGE as fields
	// are added).
	static int const ImageSize = 0x3740;
	void Pack_Image(unsigned char * image) const;

	// YRpp's SaveGame (a __fastcall static, `name` in ECX, `description` in
	// EDX): the game saved as the structured storage file `name`. The name
	// is widened (MultiByteToWideChar, at most 64 units), the file made
	// (StgCreateDocfile, mode 0x1012: create, read-write, exclusive);
	// failing that, false. Its properties are written (SavegameInformation:
	// the internal version Savegame_Magic, `description`, version 1, the
	// current player's country's UIName, the CampaignIndex, the mission
	// number TechLevel, the executable "SUN.EXE", the session's game mode,
	// and the time now as the last save, start and play time; the write's
	// answer is dropped). Then the stream "CONTENTS" is made in it and a
	// save stream (CStreamClass, made through its class id and OleRun)
	// linked to it; the objects go through that stream (the object writer,
	// Game::Save_All), the save stream is unlinked (its last block flushed and
	// the stream committed), the stream let go and the file committed.
	// True when the object writer answered true and every step worked;
	// each failure lets go of what is held and answers false. `barGraph`
	// is not read.
	static bool SaveGame(char const * name, WideChar const * description, bool barGraph);

	// (?) The scenario's part of a saved game read back (thiscall, the
	// stream the one argument), Save's partner: a running elapsed timer is
	// folded first (as Save does), the image read over the object (its
	// answer not looked at; Unpack_Image), the no-init constructor run in
	// place (ConstructNoInit: note that it seeds the generator again), the
	// three lists made again and read (each count and its entries through
	// the reuse of two stack words, SavedLists::Reader), every
	// AllowableUnits entry handed to the swizzle manager, the timer's
	// caption looked up again from MissionTimerText (StringTable::LoadString,
	// or the empty string) and the elapsed timer started from now when it is
	// stopped, whether or not it ran when saved (quirk kept). The log line
	// (0x4068E0) is compiled out and dropped. Named by behavior; the saved
	// game's object reader (Game::Load_All) calls it.
	void Load(IStream * stream);

	// Not a game function: the image Load reads, Pack_Image's inverse:
	// each declared field from its offset (a pointer from its 32-bit id;
	// the list bytes are not read).
	void Unpack_Image(unsigned char const * image);
	// Not game functions: the fields declared for Set_Defaults, packed and
	// unpacked by the two above.
	void Pack_Defaults_Fields(unsigned char * image) const;
	void Unpack_Defaults_Fields(unsigned char const * image);

	// (?) The loading constructor (thiscall with a noinit_t argument), run
	// in place on a loaded scenario: the generator constructed again with
	// seed 0 (Randomizer's constructor: the table the image brought is
	// replaced, quirk kept), the pause timer started now on its clock with
	// no ticks left, the three lists made empty over the image's stale
	// words (the AllowableUnits one as a TypeList), and the timer caption
	// MissionTimerTextCSF looked up from MissionTimerText (the empty string
	// when there is no text). Named by behavior.
	void ConstructNoInit();

	// YRpp's LoadGame (a __fastcall static, `name` in ECX): the saved game
	// `name` read back. The name is widened (at most 64 units, the last
	// forced to end it, as in SaveGame) and the file opened (StgOpenStorage,
	// mode 0x12: read-write, exclusive) for its summary (SavegameInformation
	// ::Read); the session's GameMode takes its game type. The swizzle
	// manager is reset, the file opened again (mode 0x20: read, deny
	// write), its stream "CONTENTS" opened (mode 0x10), a save stream made
	// through its class id and OleRun and linked to it (the link's answer
	// not looked at). With the progress screen started (0 to 100), the
	// objects are read (Game::Load_All: its answer is dropped, quirk kept),
	// the stream unlinked, the swizzle manager reset again (every pointer
	// fixed), the game's state rebuilt after a load (Post_Load_Game), the
	// sidebar made again (TabClass::Init_IO, Activate(1),
	// SidebarClass::InitGUI), the tiberium growth and spread logic and the
	// radar set up again, the scenario started and the battlefield shown
	// (Game::ScenarioStarted, Unsorted::TacticalActive), the game's video
	// mode set (ToggleDisplayMode(true)) and the owner-drawn frame
	// unloaded. True once the stream is linked; false when either opening,
	// the summary or CONTENTS fails. The log lines (0x4068E0) are compiled
	// out and dropped.
	static bool LoadGame(char const * name);

	// (?) The scenario's game state emptied before a saved game is read
	// (__fastcall without arguments): the map, the logic layer, the current
	// selection, the waypoints and the campaigns are cleared (its log lines
	// name each step). Named by behavior; called by Game::Load_All first.
	static void Clear_Scenario();

	// (?) The game's state rebuilt after a saved game is read (__fastcall
	// without arguments): the house AI, the tiberium and veinhole state,
	// the smudge types and the radar made again for the theater, the
	// paused timer's ticks adjusted to the frame, the path finder's map
	// size, the storm, the sidebar redrawn and the window repainted. Named
	// by behavior; called by LoadGame after the objects are read.
	static void Post_Load_Game();

	// The game stopped and started again by the player (YRpp's names;
	// __fastcall statics without arguments, the scenario read through
	// Instance).
	//
	// PauseGame: the sound paused (Audio::Pause); the paused-game level
	// set (SessionClass::PausedLevels) has its target kept in
	// VolumeBeforePause and is turned up to full at once (0x4000); in
	// campaign and skirmish games (SessionClass GameMode 0 or 5) the
	// elapsed timer stops (the ticks since its start join the ones
	// gathered); the radar's movie paused (Game::PauseInGameMovie(1)); the
	// game's tool tips switched off (ToolTipManager::SetState(false), when
	// there is a manager); the band selection cancelled
	// (ScrollClass::CancelBand); cursor 0 set on the map (slot 19, not on
	// the radar); the mouse hidden (slot 3), the sidebar and the screen
	// redrawn in full (RedrawSidebar(2), Render) and the mouse shown again
	// (slot 4).
	//
	// ResumeGame: the map's last cursor back (slot 20); the elapsed timer
	// started again when it is stopped, in any game mode (a stop happens
	// only in campaign and skirmish); the tool tips switched back to the
	// options' Tooltips setting (when there is a manager); the
	// paused-game level set given VolumeBeforePause at once, which becomes
	// 0x4000 again; the radar's movie resumed (PauseInGameMovie(0)); the
	// sound resumed (Audio::Resume).
	//
	// The level set is used unchecked in the original; one not made yet
	// (the audio system's start is not converted) is passed over here.
	// Each also prints the elapsed ticks with the compiled-out debug print
	// (0x4068E0, "Paused ElapsedTimer = %ld" / "Resume ElapsedTimer =
	// %ld"), dropped here with the clock read only for it.
	static void PauseGame();
	static void ResumeGame();
	// (?) The paused-game level set's target before PauseGame turned it up
	// (0x4000 to begin with and after ResumeGame). Named by behavior.
	static int VolumeBeforePause; // 0x83D834

	// (?) Whether the input was locked when the first pause began.
	static bool InputWasLockedBeforePause; // 0xB054CC
	// (?) The frame after which the main loop unlocks the input by itself
	// (Game::MainLoop 0x55D360); 0 for none.
	static int InputUnlockFrame; // 0xB07784
	// YRpp's name: the scenario file's [Basic] NewINIFormat. Below 4 a
	// [Units] line gives its cell as one number (x + 128 * y); from 4 on
	// as two (UnitClass::ReadINI).
	static int NewINIFormat; // 0xA8ED7C
	// (?) The scenario name StartScenario takes (for a null or empty name
	// with a campaign) while DisplayClass::unknown_A8ED5D is set; 0x80
	// bytes up to the next global (0xA83EC8). Nothing converted writes it.
	// Named after its address.
	static char unknown_A83E48[0x80]; // 0xA83E48
	// YRpp's name (a guess there too): set by the main loop (0x55D360) when
	// it makes a campaign mission's first save, cleared when a campaign
	// mission starts (0x5AE100), set by the saved game's reader
	// (Game::Load_All) after a campaign game loads.
	static bool WasGameSaved; // 0xABCE08

	CDTimerClass ElapsedTimer;            // +0x614  on the SystemTimer clock: StartTime -1 while stopped, TimeLeft the ticks gathered so far
	CDTimerClass PauseTimer;              // +0x620  on the SystemTimer clock
	int PauseCount = 0;                   // +0x62C  YRpp unknown_62C: pauses outstanding (PauseFor / EndPause)
	bool IsGamePaused = false;            // +0x630
	bool UserInputLocked = false;         // +0x35A2
	char FileName[0x104] = {};            // +0x125C
	ScenarioVariable GlobalVariables[GlobalVariableCount];  // +0x1C88
	ScenarioVariable LocalVariables[LocalVariableCount];    // +0x248A
	// YRpp's names: four views of the map (Center_Views sets all four to
	// one cell).
	CellStruct View1{};                   // +0x348E
	CellStruct View2{};                   // +0x3492
	CellStruct View3{};                   // +0x3496
	CellStruct View4{};                   // +0x349A
	bool TrainCrate = false;              // +0x34A5
	bool TiberiumGrowthEnabled = false;   // +0x34A6
	bool VeinGrowthEnabled = false;       // +0x34A7
	bool IceGrowthEnabled = false;        // +0x34A8
	bool VariablesChanged = false;        // +0x34AA  a global or local variable was changed
	bool TimerInherit = false;            // +0x34AD  YRpp's name: the mission timer carries over to the next mission (EvadeClass::Do)
	bool TruckCrate = false;              // +0x34B1  YRpp's name: a destroyed CarriesCrate vehicle (not a train) leaves a crate
	bool IgnoreGlobalAITriggers = false;  // +0x34B4  YRpp's name: [Basic] IgnoreGlobalAITriggers (read at 0x689E90)
	int PlayerSideIndex = 0;              // +0x34B8  YRpp's name: the player's side (0 Allied, 1 Soviet, 2 Yuri); picks sidebar layout and message colour
	bool PickedUpAnyCrate = false;        // +0x34BE  YRpp's name: set by a crate whose overlay type has CrateTrigger
	int CampaignIndex = 0;                // +0x34CC  YRpp's name: the campaign being played (SaveGame writes it)
	// YRpp's names; TypeList<> there, a DynamicVectorClass and a word at
	// +0x18 that is not declared here (the type classes' lists likewise).
	DynamicVectorClass<TechnoTypeClass *> AllowableUnits; // +0x34D4
	DynamicVectorClass<int> AllowableUnitMaximums;        // +0x34F0
	DynamicVectorClass<int> DropshipUnitCounts;           // +0x350C
	// The campaign's carry-over of money (YRpp's names): the share of the
	// last mission's money the next one starts with, and its cap (-1 for
	// none).
	double CarryOverMoney = 0.0;          // +0x1C78
	int CarryOverCap = 0;                 // +0x1C80
	short Stage = 0;                      // +0x35A0  YRpp's name
	int AmbientOriginal = 0;              // +0x3528  the map's ambient light; map action SetAmbientLevel changes it
	int AmbientCurrent = 0;               // +0x352C  the ambient light right now
	int AmbientTarget = 0;                // +0x3530  the level the current ambient light moves toward
	LightingStruct NormalLighting;        // +0x3534
	int IonAmbient = 0;                   // +0x3548  the ambient light during a lightning storm
	LightingStruct IonLighting;           // +0x354C
	int NukeAmbient = 0;                  // +0x3560  during a nuke flash
	LightingStruct NukeLighting;          // +0x3564
	int NukeAmbientChangeRate = 0;        // +0x3578
	int DominatorAmbient = 0;             // +0x357C  during a psychic dominator
	LightingStruct DominatorLighting;     // +0x3580
	int DominatorAmbientChangeRate = 0;   // +0x3594

	// (?) The scenario's fields set back to their defaults before a map is
	// read (callers: the constructor 0x6832C0, Clear_Scenario 0x6851F0 and
	// 0x599650):
	// HomeCell and AltHomeCell 699, UniqueID 1,000,000, both difficulties
	// 1; the elapsed and pause timers started on the system clock and
	// stopped at once (the elapsed one gathering the ticks between its two
	// clock reads), PauseCount 0, not paused; the mission timer started at
	// the current frame with 0 left and stopped (0 left), its caption the
	// empty string and its label all zero; ShroudRegrowTimer, FogTimer,
	// IceTimer, unknown_timer_123c, AmbientTimer and unknown_timer_34C0
	// started at the current frame with 0 left (expired, not stopped);
	// Theater, the seven movies and ThemeIndex -1;
	// HumanPlayerHouseTypeIndex, CarryOverMoney, CarryOverCap and Percent
	// 0; the [Basic] flags false except the three growths and
	// TiberiumDeathToVisceroid (IsRandom, CampaignIndex and the unknown
	// bytes +0x34B5..+0x34B7, +0x3598 and +0x35A3 are left as they are);
	// StartingDropships 0; the ambient lights 100 and the four lightings
	// at their defaults (normal 100,100,100 ground 50 level 8; ion ambient
	// 87, 30,40,75; nuke ambient 200, 175,150,125 ground 100 level 100,
	// rate 1; dominator ambient 150, 85,20,30, rate 1); InitTime 10000;
	// Stage 0, the input unlocked; the three par times 3600; the par and
	// loading-screen texts and names empty and the briefing positions 0;
	// TeamsPresent false and NumCoopHumanStartSpots 4; the three unit
	// lists cleared. In a skirmish game (SessionClass GameMode 5) the
	// scenario Instance's (not this one's) Name becomes the string
	// table's "GUI:SkirmishGame".
	//
	// The timers' clock word (+0x04) gets an uninitialized stack word in
	// the original; it carries no data and is left as it is here. The
	// name's wcscpy is unbounded and goes through the Instance unchecked
	// (see FIX ScenarioDefaultsSkirmishName).
	void Set_Defaults();

	// (?) The scenario's share of the game's sync CRC (thiscall, the engine
	// the one argument; called from 0x67C70A): UIName's characters; the
	// seven movies, HumanPlayerHouseTypeIndex, Percent, ThemeIndex;
	// CarryOverMoney (a double); MultiplayerOnly, TimerInherit;
	// CarryOverCap / 100 (truncated); unknown_34A0; EndOfGame;
	// CampaignIndex; SkipScore, OneTimeOnly, SkipMapSelect, FillSilos,
	// IgnoreGlobalAITriggers, TruckCrate; Percent again; StartingDropships;
	// the time left of the mission, shroud-regrowth, fog, ice and
	// unknown_timer_123c countdowns (GetTimeLeft, inlined); the elapsed
	// ticks (TimeLeft, plus the system clock's ticks since StartTime when
	// running); both difficulties; Theater; NormalLighting's ground and
	// level; FreeRadar; IonAmbient and IonLighting's five words; the three
	// ambient lights. Ints and the double as their bytes, bools staged.
	// Named by behavior.
	void Compute_CRC(CRCEngine & crc) const;

	int HomeCell = 0;                    // +0x20C  YRpp: "CellStruct?"
	int AltHomeCell = 0;                  // +0x210
	int Difficulty2 = 0;                  // +0x610  YRpp: 2 - Difficulty1
	CDTimerClass ShroudRegrowTimer;       // +0x1218
	CDTimerClass FogTimer;                // +0x1224
	CDTimerClass IceTimer;                // +0x1230
	CDTimerClass unknown_timer_123c;      // +0x123C
	WideChar Name[0x2D] = {};             // +0x1360  the scenario's shown name
	char UIName[0x20] = {};               // +0x13BA  YRpp's name: the name's string table label
	WideChar UINameLoaded[0x2D] = {};     // +0x13DA  YRpp's name: UIName looked up in the string table (the constructor 0x6832C0 empties it)
	// The mission's movies: YRpp's Intro, Brief, Win, Lose, Action,
	// PostScore and PreMapSelect, typed const char * there; -1 (none) after
	// Set_Defaults, so kept as words here. Suffixed to stay clear of the
	// Action type.
	int IntroMovie = 0;                   // +0x1434
	int BriefMovie = 0;                   // +0x1438
	int WinMovie = 0;                     // +0x143C
	int LoseMovie = 0;                    // +0x1440
	int ActionMovie = 0;                  // +0x1444
	int PostScoreMovie = 0;               // +0x1448
	int PreMapSelectMovie = 0;            // +0x144C
	WideChar Briefing[0x400] = {};        // +0x1450  YRpp's name: the briefing text
	char BriefingCSF[0x20] = {};          // +0x1C50  YRpp's name: the briefing's string table label
	int ThemeIndex = 0;                   // +0x1C70
	int HumanPlayerHouseTypeIndex = 0;    // +0x1C74
	int Percent = 0;                      // +0x1C84
	int unknown_34A0 = 0;                 // +0x34A0
	bool FreeRadar = false;               // +0x34A4
	bool BridgeDestroyed = false;         // +0x34A9  YRpp: an RA1 leftover
	bool AmbientChanged = false;          // +0x34AB
	bool EndOfGame = false;               // +0x34AC
	bool SkipScore = false;               // +0x34AE
	bool OneTimeOnly = false;             // +0x34AF
	bool SkipMapSelect = false;           // +0x34B0
	bool FillSilos = false;               // +0x34B2
	bool TiberiumDeathToVisceroid = false; // +0x34B3
	bool MultiplayerOnly = false;         // +0x34BC
	bool IsRandom = false;                // +0x34BD  YRpp's name: a generated (random) map; the constructor clears it, Set_Defaults leaves it
	// YRpp unknown_3598 (a DWORD): its low byte is set while a modem
	// game's loading screen is up (Game::CallBack's modem part reads it,
	// game/game.cpp); the constructor clears that byte only.
	int unknown_3598 = 0;                 // +0x3598
	CDTimerClass unknown_timer_34C0;      // +0x34C0
	int StartingDropships = 0;            // +0x34D0
	int InitTime = 0;                     // +0x359C
	int ParTimeEasy = 0;                  // +0x35A4
	int ParTimeMedium = 0;                // +0x35A8
	int ParTimeDifficult = 0;             // +0x35AC
	char UnderParTitle[0x1F] = {};        // +0x35B0
	char UnderParMessage[0x1F] = {};      // +0x35CF
	char OverParTitle[0x1F] = {};         // +0x35EE
	char OverParMessage[0x1F] = {};       // +0x360D
	char LSLoadMessage[0x1F] = {};        // +0x362C
	char LSBrief[0x1F] = {};              // +0x364B
	int LS640BriefLocX = 0;               // +0x366C
	int LS640BriefLocY = 0;               // +0x3670
	int LS800BriefLocX = 0;               // +0x3674
	int LS800BriefLocY = 0;               // +0x3678
	char LS640BkgdName[0x40] = {};        // +0x367C
	char LS800BkgdName[0x40] = {};        // +0x36BC
	char LS800BkgdPal[0x40] = {};         // +0x36FC
};

// (?) The cell a waypoint holds when it is not set: a zero-initialized global
// at 0xB05458 that nothing in the pseudocode writes, so it stays (0, 0).
// Named by behavior.
extern CellStruct UndefinedWaypointCell;
