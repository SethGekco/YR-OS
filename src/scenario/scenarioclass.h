#pragma once

#include "core/basicstructures.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "runtime/timer.h"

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

	// The cells' lighting brought up to date (0x4AE4C0, a __fastcall
	// static, still a seam): every cell of the map, in the cell walk's
	// order, recomputes its own (CellClass::UpdateCellLighting).
	static void UpdateCellLighting();

	// (?) The value of global variable `index` (0 to 49) into `*value`;
	// false, and `*value` untouched, for an index outside that range.
	bool GetGlobalVariable(int index, bool * value) const;

	// (?) The same for local variable `index` (0 to 99).
	bool GetLocalVariable(int index, bool * value) const;

	// (?) The world coordinates of the cell waypoint `index` holds, lifted
	// by a bridge's height when the cell carries a bridge (cell flags
	// 0x100 or 0x400). The index is not checked.
	CoordStruct * GetWaypointCoords3D(CoordStruct * result, int index) const;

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
	int HouseIndices[16] = {};            // +0x1180  starting position -> index into HouseClass::Array
	// YRpp's name: the map's houses are played in teams (multiplayer
	// alliances are then left alone, HouseClass::AllyAIHouses).
	bool TeamsPresent = false;            // +0x11E0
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
	static void LockUserInput();
	static void UnlockUserInput();
	static void PauseFor(int seconds);
	static void EndPause();

	// (?) Whether the input was locked when the first pause began.
	static bool InputWasLockedBeforePause; // 0xB054CC
	// (?) The frame after which the main loop unlocks the input by itself
	// (Game::MainLoop 0x55D360); 0 for none.
	static int InputUnlockFrame; // 0xB07784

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
	int PlayerSideIndex = 0;              // +0x34B8  YRpp's name: the player's side (0 Allied, 1 Soviet, 2 Yuri); picks sidebar layout and message colour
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
