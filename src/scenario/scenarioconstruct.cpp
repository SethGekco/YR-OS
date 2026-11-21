#include "scenario/scenarioclass.h"

#include "game/globals.h"
#include "runtime/systemtimer.h"
#include "trigger/tagclass.h"

// gamemd 0x6B8AE0 ScenarioFlags::Reset() (?)
void ScenarioFlags::Reset(unsigned & flags)
{
	flags = (flags & 0xFFF88088u) | 0x8088u;
}

namespace {

// A countdown started at `now` with nothing left (the start time and the
// ticks left; the clock word between them is not written).
void Start_Empty(CDTimerClass & timer, int now)
{
	timer.StartTime = now;
	timer.TimeLeft = 0;
}

// An empty list as VectorClass(0, null) and the DynamicVectorClass part
// make it: no items, nothing counted, growth 10 (the type's vtable stored
// last, TypeList's 0x7E4E18 or 0x7E4DD8). Here the member already exists:
// a block it held is given back.
template<class T>
void Make_Empty(DynamicVectorClass<T> & list)
{
	list.Clear();
	list.CapacityIncrement = 10; // +0x14
	list.Count = 0;       // +0x10
}

} // namespace

// gamemd 0x6832C0 ScenarioClass::ScenarioClass()
ScenarioClass::ScenarioClass(InitTag)
{
	Random = Randomizer(0); // 0x65C6D0 on +0x218
	ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x614; 0x6C8C40 on +0x618
	ElapsedTimer.TimeLeft = 0;                                        // +0x61C
	PauseTimer.StartTime = static_cast<int>(SystemTimer::GetTime());   // +0x620; on +0x624
	PauseTimer.TimeLeft = 0;                                          // +0x628
	MissionTimer.TimeLeft = 0;                          // +0x11F0
	MissionTimer.StartTime = Unsorted::CurrentFrame;    // +0x11E8; 0xA8ED84
	MissionTimerText[0] = 0;                            // +0x11F8
	Start_Empty(ShroudRegrowTimer, Unsorted::CurrentFrame);  // +0x1218
	Start_Empty(FogTimer, Unsorted::CurrentFrame);           // +0x1224
	Start_Empty(IceTimer, Unsorted::CurrentFrame);           // +0x1230
	Start_Empty(unknown_timer_123c, Unsorted::CurrentFrame); // +0x123C
	Start_Empty(AmbientTimer, Unsorted::CurrentFrame);       // +0x1248
	Start_Empty(unknown_timer_34C0, Unsorted::CurrentFrame); // +0x34C0
	Make_Empty(AllowableUnits);        // +0x34D4; 0x478790
	Make_Empty(AllowableUnitMaximums); // +0x34F0; 0x477BE0
	Make_Empty(DropshipUnitCounts);    // +0x350C; 0x477BE0
	Set_Defaults(); // 0x683610
	unknown_3598 &= ~0xFF; // +0x3598, a byte store
	IsRandom = false;      // +0x34BD
	ScenarioFlags::Reset(SpecialFlags); // 0x6B8AE0; +0x00
	TechLevel = 1;      // +0x1254
	CampaignIndex = -1; // +0x34CC
	NextScenario[0] = 0;    // +0x04
	AltNextScenario[0] = 0; // +0x108
	for (CellStruct & waypoint : Waypoints) { // +0x632, 702 of them
		waypoint = UndefinedWaypointCell;     // 0xB05458
	}
	Name[0] = 0;          // +0x1360; wcscpy (0x7CA489) of 0x887734
	UINameLoaded[0] = 0;  // +0x13DA
	FileName[0] = 0;      // +0x125C; strcpy of the empty string 0x889F64
	BriefingCSF[0] = 0;   // +0x1C50
	UIName[0] = 0;        // +0x13BA
	Briefing[0] = 0;      // +0x1450
	// The variables: each name emptied; a set one cleared and announced
	// (the index check against 50 / 100 is the inlined setter's).
	for (int i = 0; i < GlobalVariableCount; ++i) {
		ScenarioVariable & variable = GlobalVariables[i]; // +0x1C88
		variable.Name[0] = 0;
		if (variable.Value) {
			variable.Value = false;
			VariablesChanged = true; // +0x34AA
			TagClass::NotifyGlobalChanged(i); // 0x6E57F0
		}
	}
	for (int i = 0; i < LocalVariableCount; ++i) {
		ScenarioVariable & variable = LocalVariables[i]; // +0x248A
		variable.Name[0] = 0;
		if (variable.Value) {
			variable.Value = false;
			VariablesChanged = true; // +0x34AA
			TagClass::NotifyLocalChanged(i); // 0x6E5820
		}
	}
	View1 = CellStruct{0, 0}; // +0x348E
	View2 = CellStruct{0, 0}; // +0x3492
	View3 = CellStruct{0, 0}; // +0x3496
	View4 = CellStruct{0, 0}; // +0x349A
}
