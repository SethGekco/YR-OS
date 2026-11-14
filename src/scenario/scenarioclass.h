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

class CellClass;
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

class ScenarioClass
{
public:
	static int const WaypointCount = 702;
	static int const GlobalVariableCount = 50;
	static int const LocalVariableCount = 100;

	// The one scenario; YRpp's ScenarioClass::Instance.
	static ScenarioClass * Instance;  // 0xA8B230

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

	CDTimerClass ElapsedTimer;            // +0x614  on the SystemTimer clock: StartTime -1 while stopped, TimeLeft the ticks gathered so far
	CDTimerClass PauseTimer;              // +0x620  on the SystemTimer clock
	int PauseCount = 0;                   // +0x62C  YRpp unknown_62C: pauses outstanding (PauseFor / EndPause)
	bool IsGamePaused = false;            // +0x630
	bool UserInputLocked = false;         // +0x35A2
	char FileName[0x104] = {};            // +0x125C
	ScenarioVariable GlobalVariables[GlobalVariableCount];  // +0x1C88
	ScenarioVariable LocalVariables[LocalVariableCount];    // +0x248A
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
};

// (?) The cell a waypoint holds when it is not set: a zero-initialized global
// at 0xB05458 that nothing in the pseudocode writes, so it stays (0, 0).
// Named by behavior.
extern CellStruct UndefinedWaypointCell;
