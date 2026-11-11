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
	CDTimerClass MissionTimer;            // +0x11E8  the countdown shown on screen (StartTime +0x11E8, TimeLeft +0x11F0)
	WideChar const * MissionTimerTextCSF = nullptr; // +0x11F4  the timer's caption as shown (the string table's value)
	char MissionTimerText[0x20] = {};     // +0x11F8  the caption's label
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

	char FileName[0x104] = {};            // +0x125C
	ScenarioVariable GlobalVariables[GlobalVariableCount];  // +0x1C88
	ScenarioVariable LocalVariables[LocalVariableCount];    // +0x248A
	bool TrainCrate = false;              // +0x34A5
	bool TiberiumGrowthEnabled = false;   // +0x34A6
	bool VeinGrowthEnabled = false;       // +0x34A7
	bool IceGrowthEnabled = false;        // +0x34A8
	bool VariablesChanged = false;        // +0x34AA  a global or local variable was changed
	int AmbientOriginal = 0;              // +0x3528  the map's ambient light; map action SetAmbientLevel changes it
	int AmbientCurrent = 0;               // +0x352C  the ambient light right now
	int AmbientTarget = 0;                // +0x3530  the level the current ambient light moves toward
};

// (?) The cell a waypoint holds when it is not set: a zero-initialized global
// at 0xB05458 that nothing in the pseudocode writes, so it stays (0, 0).
// Named by behavior.
extern CellStruct UndefinedWaypointCell;
