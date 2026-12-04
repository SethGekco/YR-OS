#pragma once

#include "core/basicstructures.h"
#include "radar/radarclass.h"
#include "runtime/timer.h"

// The power layer of the map object (YRpp PowerClass.h): the layer above
// RadarClass, below SidebarClass. Only the fields the converted functions
// use are declared (YRpp's names; the offsets are the Map object's).
struct SHPStruct;

class PowerClass : public RadarClass
{
public:
	// The one map object (MouseClass::Instance, map/mouseclass.h) seen as
	// its power layer.
	static PowerClass & Instance; // 0x87F7E8

	// The layer made (0x63F6B0; wave 22u): the radar layer's constructor
	// first; then the redraw flag clear, both timers started on the system
	// clock (SystemTimer::GetTime) with no time left (their clock words
	// not written), the blink count, the three runs and the moving flag
	// cleared and PowerOutput and PowerDrain -1. SidebarClass's
	// constructor (0x6A4E60) runs it.
	PowerClass();

	// The layer taken down: PowerClass has no body of its own, its
	// deleting form (0x6404B0, slot 4 of the vtable 0x7EFF54) runs the
	// radar layer's destructor (RadarClass::~RadarClass, 0x652C00) and
	// frees the object for bit 0 of its flag.
	~PowerClass();

	// The map's tip for gadget `id` as PowerClass has it (slot 33, +0x84;
	// YRpp's name, a virtual of DisplayClass there): for the power bar
	// (999) TXT_POWER_DRAIN filled with the player's PowerOutput and
	// PowerDrain (in PowerTipBuffer); anything else goes on to the radar
	// layer (RadarClass::GetToolTip).
	WideChar const * GetToolTip(unsigned id);

	// Slot 34 (+0x88) as PowerClass has it (YRpp DisplayClass::InitGUI):
	// the radar layer's first (RadarClass::InitGUI); then, with a tool
	// tip manager (ToolTipManager::GameInstance), the power bar's tip
	// (999, the text asked for): 8 pixels wide and the visible strip's
	// height (SidebarClass::StripHeight) high, at the sidebar's X (5 more
	// for the Allied side) and 0x45 below its top.
	void InitGUI();

	// (?) The power bar's tip GetToolTip formats (0x80 characters up to
	// the next variable). Named by behavior.
	static WideChar PowerTipBuffer[0x80]; // 0xAC4D30

	// (?) POWERP.SHP, the power bar's pieces (loaded by Init_For_House;
	// null until then), and whether it is a block of its own. Named by
	// behavior.
	static SHPStruct * PowerBarShape; // 0xAC4E74
	static bool PowerBarShapeOwned;   // 0xAC4E78

	// Slot 5 (+0x14) as PowerClass has it: a jump to the radar layer's
	// One_Time (RadarClass::One_Time).
	void One_Time();

	// Slot 7 (+0x1C) as PowerClass has it: the radar layer's Init_Clear
	// first; then PowerOutput and PowerDrain -1, both timers started on
	// the system clock (SystemTimer::GetTime) with no time left, the
	// blink count, the three runs and the moving flag cleared.
	// SidebarClass::Init_Clear calls it.
	void Init_Clear();

	// Slot 50 (+0xC8; YRpp DisposeOfArt) as PowerClass has it: the radar
	// layer's first, then PowerBarShape freed when it is its own block
	// (PowerBarShapeOwned cleared). Quirk kept: the pointer is not
	// cleared, so it dangles after a free.
	void DisposeOfArt();

	// Slot 53 (+0xD4; YRpp Init_For_House) as PowerClass has it: the radar
	// layer's first, then POWERP.SHP read whole into PowerBarShape
	// (FileSystem::LoadWholeFileEx, PowerBarShapeOwned).
	void Init_For_House();

	// Slot 16 (+0x40; YRpp GScreenClass::Draw) as PowerClass has it: the
	// power bar on the sidebar surface (DSurface::Sidebar), then the radar
	// layer's own (RadarClass::Draw with `full`). The bar is drawn only
	// with `full` or PowerNeedRedraw, and only while the map object's
	// sidebar is active (the byte 0x884B8D, the Map object's +0x53A5:
	// SidebarClass::IsSidebarActive); PowerNeedRedraw is then cleared and
	// SidebarClass::ActiveStripChanged set. Its pieces are frames of
	// PowerBarShape through FileSystem::SIDEBAR_PAL, 3 pixels apart from
	// 0x45 below the sidebar's top, at X 5 for the Allied side (0) and 0
	// otherwise, cut to the sidebar surface: frame 0 for each empty step
	// ((StripHeight + 3) / 3 less unknown_1534, unknown_1530 and
	// unknown_152C), one frame 4 when unknown_151C is positive and even,
	// then unknown_152C frames 1, unknown_1530 frames 2 and unknown_1534
	// frames 3; a frame 4 takes the place of the first frame of the first
	// of those runs that is positive.
	void Draw(bool full);

	// (?) The bar's scale in steps: with h = (StripHeight + 3) / 3 steps
	// in all and P the summed Power and Drain of the player's buildings'
	// types (HouseClass::CurrentPlayer's Buildings), h less 400 / (P +
	// 400) * h (truncated, held to 0..h - 1): the more power is built, the
	// more of the bar is used. Named by behavior.
	int BarScale() const;

	// (?) How the bar's used steps (BarScale) split: the player's drain
	// (IHouse Power_Drain), the surplus up to 100 (Power_Output less the
	// drain, held to 0..100) and the surplus past 100, each as its share
	// of their sum (drain 1 and the rest 0 when the sum is not positive)
	// times the scale, truncated: `excess` and `surplus` get theirs, and
	// `drain` the sum of the three shares' fractions plus its own whole
	// part and 0.01, truncated (the rounding left over goes to the
	// drain). Answers the bar's height in steps, (StripHeight + 3) / 3.
	// The x87 work chops (runtime/fpu.h). Named by behavior.
	int SplitBar(int * excess, int * surplus, int * drain) const;

	// (?) The blink started: 10 blinks (unknown_151C), unknown_timer_1510
	// on the system clock for 3 ticks (its clock word an uninitialised
	// stack word in the executable, 0 here). Update holds this in line.
	// No caller in the executable. Named by behavior.
	void StartBlink();

	// (?) The bar's step delay: the runs' sum (unknown_1534 + unknown_1530
	// + unknown_152C, at most BarScale) over BarScale times 5, truncated
	// (fild / fidiv / fmul 5.0, chopped). Update holds this in line. No
	// caller in the executable. Named by behavior.
	int StepDelay() const;

	// (?) The bar's height in steps, (SidebarClass::StripHeight + 3) / 3.
	// No caller in the executable. Named by behavior.
	static int BarHeight();

	// (?) One run shrunk toward a new split (SplitBar): the first of the
	// excess, drain and surplus runs above its share loses one. Update's
	// evening out after a step up holds this in line. No caller in the
	// executable. Named by behavior.
	void ShrinkLongRun();

	// (?) One run grown toward a new split (SplitBar): the first of the
	// drain, excess and surplus runs below its share gains one. Update's
	// evening out after a step down holds this in line. No caller in the
	// executable. Named by behavior.
	void GrowShortRun();

	// Slot 10 (+0x28; YRpp GScreenClass::Update) as PowerClass has it: the
	// power bar's animation, then the radar layer's (RadarClass::Update).
	// Only while the map object's sidebar is active: while not moving
	// (unknown_bool_1538 clear) a positive blink count (unknown_151C)
	// steps down once unknown_timer_1510 (system clock) has run out, with
	// a redraw (PowerNeedRedraw, SidebarClass::SidebarNeedsRedraw, the
	// sidebar redrawn in mode 0) and the timer started for 3 ticks. When
	// the player's drain and output differ from the last seen (PowerOutput
	// and PowerDrain hold drain and output, in that order) or the bar is
	// moving, the redraw is asked; a changed value also starts the
	// movement and 10 blinks (the timer for 3 ticks); the values are kept.
	// Then, once unknown_timer_1520 has run out, the first of the drain,
	// excess and surplus runs (unknown_1534, unknown_152C, unknown_1530)
	// that differs from SplitBar's moves one step toward it (the bar is
	// moving while one did), and the runs are evened out against a new
	// split: after a step down the first of drain, excess, surplus below
	// its share grows by one, after a step up the first of excess, drain,
	// surplus above its share shrinks by one. While moving, the timer
	// starts for (the runs' sum, at most the scale) / scale * 5 ticks.
	void Update(int const & key, Point2D const & mouse);

	bool PowerNeedRedraw = false; // +0x150C
	CDTimerClass unknown_timer_1510; // +0x1510  on the system clock: the blink step
	int unknown_151C = 0;         // +0x151C  the blink count (?)
	CDTimerClass unknown_timer_1520; // +0x1520  on the system clock: the bar's step
	int unknown_152C = 0;         // +0x152C  the excess run (?)
	int unknown_1530 = 0;         // +0x1530  the surplus run (?)
	int unknown_1534 = 0;         // +0x1534  the drain run (?)
	bool unknown_bool_1538 = false; // +0x1538  the bar is moving (?)
	int PowerOutput = 0;          // +0x153C  YRpp's name; holds the player's Power_Drain as last seen
	int PowerDrain = 0;           // +0x1540  YRpp's name; holds the player's Power_Output as last seen
};
