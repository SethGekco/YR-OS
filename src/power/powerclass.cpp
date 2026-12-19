#include "power/powerclass.h"

#include "house/houseclass.h"
#include "platform/wprintf.h"
#include "radar/radarclass.h"
#include "text/stringtable.h"

#include <cstdarg>

WideChar PowerClass::PowerTipBuffer[0x80] = {}; // 0xAC4D30

namespace {

// swprintf (0x7CA564) into PowerTipBuffer; unbounded in the original, cut
// at the buffer's end here.
void FormatPowerTip(WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(PowerClass::PowerTipBuffer, 0x80, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x640450 PowerClass::GetToolTip(unsigned int)
WideChar const * PowerClass::GetToolTip(unsigned id)
{
	if (id != 999) {
		return RadarClass::GetToolTip(id); // 0x658770 on `this`
	}
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	FormatPowerTip(StringTable::LoadString("TXT_POWER_DRAIN", nullptr, "D:\\ra2mdpost\\Power.CPP", 0x29E), // 0x836DA8, 0x836DB8
		player->PowerOutput, player->PowerDrain); // +0x53A4, +0x53A8
	return PowerTipBuffer;
}

#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/tooltipmanager.h"

// gamemd 0x6403A0 PowerClass::InitGUI()
void PowerClass::InitGUI()
{
	(void)this;
	RadarClass::Instance.InitGUI(); // 0x654320 on the map object
	if (ToolTipManager::GameInstance == nullptr) { // 0x887368
		return;
	}
	ToolTip tip;
	tip.GadgetID = 999; // 0x3E7
	int const shift = ScenarioClass::Instance->PlayerSideIndex == 0 ? 5 : 0; // 0xA8B230; +0x34B8
	tip.Bounds = RectangleStruct{DSurface::SidebarBounds.X + shift, DSurface::SidebarBounds.Y + 0x45, 8,
		SidebarClass::StripHeight}; // 0x886F90, 0x886F94; 0xB0B504
	tip.Text = nullptr;
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(999); // 0x724730
	ToolTipManager::GameInstance->Add(tip);    // 0x724580
}

#include "drawing/shapedraw.h"
#include "graphics/sidebarpalette.h"

SHPStruct * PowerClass::PowerBarShape = nullptr; // 0xAC4E74

namespace {

// One piece of the power bar: frame `frame` of PowerClass::PowerBarShape at
// (x, y) on the sidebar surface, cut to `bounds` (CC_Draw_Shape 0x4AED70,
// flags 0x400, brightness 1000).
void DrawPowerPiece(int frame, int x, int y, RectangleStruct const & bounds)
{
	Point2D const where{x, y};
	CC_Draw_Shape(DSurface::Sidebar, FileSystem::SIDEBAR_PAL, PowerClass::PowerBarShape, frame, &where, &bounds, // 0x887300, 0x87F6CC
		0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

} // namespace

// gamemd 0x63FB20 PowerClass::Draw(bool)
void PowerClass::Draw(bool full)
{
	// 0x884B8D is the map object's +0x53A5, its sidebar layer's
	// IsSidebarActive, read by its address.
	if ((full || PowerNeedRedraw) && TabClass::Instance.IsSidebarActive) { // +0x150C
		PowerNeedRedraw = false;
		SidebarClass::ActiveStripChanged = true; // 0xB0B518
		int const x = ScenarioClass::Instance->PlayerSideIndex == 0 ? 5 : 0; // 0xA8B230; +0x34B8
		int y = DSurface::SidebarBounds.Y + 0x45; // 0x886F94
		RectangleStruct bounds;
		DSurface::Sidebar->GetRect(&bounds); // slot 30
		int empty = (SidebarClass::StripHeight + 3) / 3 - unknown_1534 - unknown_1530 - unknown_152C; // 0xB0B504
		if (empty > 0) {
			do {
				DrawPowerPiece(0, x, y, bounds);
				y += 3;
				--empty;
			} while (empty != 0);
		}
		// The frame 4 stands in for the first frame of the first positive
		// run below: the count carries over until a run resets it.
		int i = 0;
		if (unknown_151C > 0 && unknown_151C % 2 == 0) { // +0x151C
			DrawPowerPiece(4, x, y, bounds);
			y += 3;
			i = 1;
		}
		if (unknown_152C > 0) { // +0x152C
			for (; i < unknown_152C; ++i) {
				DrawPowerPiece(1, x, y, bounds);
				y += 3;
			}
			i = 0;
		}
		if (unknown_1530 > 0) { // +0x1530
			for (; i < unknown_1530; ++i) {
				DrawPowerPiece(2, x, y, bounds);
				y += 3;
			}
			i = 0;
		}
		if (unknown_1534 > 0) { // +0x1534
			for (; i < unknown_1534; ++i) {
				DrawPowerPiece(3, x, y, bounds);
				y += 3;
			}
		}
	}
	RadarClass::Draw(full); // 0x653100 on `this`
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"

// gamemd 0x63F850 PowerClass::BarScale() const (?)
int PowerClass::BarScale() const
{
	int const height = (SidebarClass::StripHeight + 3) / 3; // 0xB0B504
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	int drain = 0;
	int power = 0;
	for (int i = 0; i < player->Buildings.Count; ++i) { // +0x78, +0x6C
		BuildingTypeClass const * const type = player->Buildings.Items[i]->Type; // +0x520
		drain += type->Drain; // +0xEE4
		power += type->Power; // +0xEE0
	}
	double const share = FPU::Chop_Divide(400.0, FPU::Chop_Add(static_cast<double>(power + drain), 400.0)); // 0x7ED8C8
	int used = FPU::Ftol(FPU::Chop_Multiply(share, static_cast<double>(height)));
	if (used <= 0) {
		used = 0;
	}
	if (used >= height - 1) {
		used = height - 1;
	}
	return height - used;
}

// gamemd 0x63F8F0 PowerClass::StepDelay() const (?)
int PowerClass::StepDelay() const
{
	int const scale = BarScale(); // 0x63F850
	int runs = unknown_1534 + unknown_1530 + unknown_152C; // +0x1534, +0x1530, +0x152C
	if (runs > scale) {
		runs = scale;
	}
	// fild runs, fidiv scale, fmul 5.0 (0x7E3568), _ftol. BarScale is
	// never below 1.
	return FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(runs), static_cast<double>(scale)), 5.0));
}

// gamemd 0x63F940 PowerClass::BarHeight() (?)
int PowerClass::BarHeight()
{
	return (SidebarClass::StripHeight + 3) / 3; // 0xB0B504
}

// gamemd 0x63F960 PowerClass::SplitBar(int *, int *, int *) const (?)
int PowerClass::SplitBar(int * excess, int * surplus, int * drain) const
{
	int const height = (SidebarClass::StripHeight + 3) / 3; // 0xB0B504
	int const scale = BarScale(); // 0x63F850
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C; IHouse at +0x24
	long const used = player->Power_Drain();   // slot 9 (+0x24)
	long const made = player->Power_Output();  // slot 8 (+0x20)
	double const spare = static_cast<double>(static_cast<int>(made - used));
	double upTo100 = 0.0;
	double past100 = 0.0;
	if (!(spare < 0.0)) { // 0x7E2800
		upTo100 = spare < 100.0 ? spare : 100.0; // 0x7E2AC0
		past100 = FPU::Chop_Subtract(spare, upTo100);
	}
	double drainShare = 1.0;
	double pastShare = 0.0;
	double upToShare = 0.0;
	double const total = FPU::Chop_Add(FPU::Chop_Add(static_cast<double>(player->Power_Drain()), upTo100), past100);
	if (total > 0.0) {
		drainShare = FPU::Chop_Divide(static_cast<double>(player->Power_Drain()), total);
		pastShare = FPU::Chop_Divide(past100, total);
		upToShare = FPU::Chop_Divide(upTo100, total);
	}
	double const steps = scale;
	double const drainSteps = FPU::Chop_Multiply(steps, drainShare);
	*drain = FPU::Ftol(drainSteps); // replaced below
	double const upToSteps = FPU::Chop_Multiply(steps, upToShare);
	*surplus = FPU::Ftol(upToSteps);
	double const pastSteps = FPU::Chop_Multiply(steps, pastShare);
	int const pastWhole = FPU::Ftol(pastSteps);
	*excess = pastWhole;
	// The fractions left over, in the executable's order, then the drain's
	// whole part and 0.01 (0x7E3808).
	double const drainWhole = static_cast<double>(*drain);
	double rest = FPU::Chop_Add(FPU::Chop_Subtract(upToSteps, static_cast<double>(*surplus)),
		FPU::Chop_Subtract(pastSteps, static_cast<double>(pastWhole)));
	rest = FPU::Chop_Add(rest, FPU::Chop_Subtract(drainSteps, drainWhole));
	rest = FPU::Chop_Add(rest, drainWhole);
	*drain = FPU::Ftol(FPU::Chop_Add(rest, 0.01));
	return height;
}

namespace {

// Not a game function: GetTimeLeft for a timer on the system clock, in line
// in the original (time left, 0 once used up; TimeLeft for a stopped
// timer).
int SystemTimeLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// Not a game function: a system-clock timer started (in line). The clock
// word gets an uninitialized stack word in the original; 0 here.
void StartSystemTimer(CDTimerClass & timer, int duration)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.Clock = 0;
	timer.TimeLeft = duration;
}

} // namespace

// gamemd 0x63FDC0 PowerClass::ShrinkLongRun() (?)
void PowerClass::ShrinkLongRun()
{
	int excess = 0;
	int surplus = 0;
	int drain = 0;
	SplitBar(&excess, &surplus, &drain); // 0x63F960
	if (unknown_152C > excess) {        // +0x152C
		--unknown_152C;
	} else if (unknown_1534 > drain) {  // +0x1534
		--unknown_1534;
	} else if (unknown_1530 > surplus) { // +0x1530
		--unknown_1530;
	}
}

// gamemd 0x63FE30 PowerClass::GrowShortRun() (?)
void PowerClass::GrowShortRun()
{
	int excess = 0;
	int surplus = 0;
	int drain = 0;
	SplitBar(&excess, &surplus, &drain); // 0x63F960
	if (unknown_1534 < drain) {         // +0x1534
		++unknown_1534;
	} else if (unknown_152C < excess) { // +0x152C
		++unknown_152C;
	} else if (unknown_1530 < surplus) { // +0x1530
		++unknown_1530;
	}
}

// gamemd 0x63F810 PowerClass::StartBlink() (?)
void PowerClass::StartBlink()
{
	unknown_151C = 10;                     // +0x151C
	StartSystemTimer(unknown_timer_1510, 3); // +0x1510
}

// gamemd 0x63FEA0 PowerClass::Update(int const &, Point2D const &)
void PowerClass::Update(int const & key, Point2D const & mouse)
{
	if (TabClass::Instance.IsSidebarActive) { // 0x884B8D, the map object's +0x53A5 read by its address
		if (!unknown_bool_1538 && unknown_151C > 0 && SystemTimeLeft(unknown_timer_1510) == 0) { // +0x1538, +0x151C, +0x1510
			PowerNeedRedraw = true; // +0x150C
			--unknown_151C;
			TabClass::Instance.SidebarNeedsRedraw = true; // 0x884B8E
			MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
			StartSystemTimer(unknown_timer_1510, 3);
		}
		HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C, read anew for each call
		if (player->Power_Drain() != PowerOutput || player->Power_Output() != PowerDrain || unknown_bool_1538) { // +0x153C, +0x1540
			PowerNeedRedraw = true;
			TabClass::Instance.SidebarNeedsRedraw = true;
			MapClass::Instance.RedrawSidebar(0);
			if (player->Power_Drain() != PowerOutput || player->Power_Output() != PowerDrain) {
				unknown_bool_1538 = true;
				unknown_151C = 10;
				StartSystemTimer(unknown_timer_1510, 3);
			}
			PowerOutput = player->Power_Drain();
			PowerDrain = player->Power_Output();
			int excess = 0;
			int surplus = 0;
			int drain = 0;
			SplitBar(&excess, &surplus, &drain); // 0x63F960
			if (SystemTimeLeft(unknown_timer_1520) == 0) { // +0x1520
				// After a step down the first run short of its new share
				// grows; after a step up the first one over it shrinks.
				auto evenAfterDown = [this]() {
					int e = 0;
					int s = 0;
					int d = 0;
					SplitBar(&e, &s, &d);
					if (unknown_1534 < d) {
						++unknown_1534;
					} else if (unknown_152C < e) {
						++unknown_152C;
					} else if (unknown_1530 < s) {
						++unknown_1530;
					}
				};
				auto evenAfterUp = [this]() {
					int e = 0;
					int s = 0;
					int d = 0;
					SplitBar(&e, &s, &d);
					if (unknown_152C > e) {
						--unknown_152C;
					} else if (unknown_1534 > d) {
						--unknown_1534;
					} else if (unknown_1530 > s) {
						--unknown_1530;
					}
				};
				auto step = [&](int & run, int target) {
					unknown_bool_1538 = true;
					if (run > target) {
						--run;
						evenAfterDown();
					} else {
						++run;
						evenAfterUp();
					}
				};
				unknown_bool_1538 = false;
				if (unknown_1534 != drain) { // +0x1534
					step(unknown_1534, drain);
				} else if (unknown_152C != excess) { // +0x152C
					step(unknown_152C, excess);
				} else if (unknown_1530 != surplus) { // +0x1530
					step(unknown_1530, surplus);
				}
				if (unknown_bool_1538) {
					int const scale = BarScale();
					int runs = unknown_1530 + unknown_152C + unknown_1534;
					if (runs > scale) {
						runs = scale;
					}
					int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
					// runs / scale * 5 (0x7E3568), fild / fidiv / fmul.
					int const ticks = FPU::Ftol(FPU::Chop_Multiply(
						FPU::Chop_Divide(static_cast<double>(runs), static_cast<double>(scale)), 5.0));
					unknown_timer_1520.StartTime = now;
					unknown_timer_1520.Clock = 0; // a stack word in the original
					unknown_timer_1520.TimeLeft = ticks;
				}
			}
		}
	}
	RadarClass::Update(key, mouse); // 0x653850 on `this`
}

#include "file/filesystem.h"
#include "runtime/systemtimer.h"

#include <new>

bool PowerClass::PowerBarShapeOwned = false; // 0xAC4E78

// gamemd 0x63F7B0 PowerClass::One_Time()
void PowerClass::One_Time()
{
	RadarClass::One_Time(); // a jump to 0x652CF0, on `this`
}

// gamemd 0x63F6B0 PowerClass::PowerClass()
PowerClass::PowerClass()
	: RadarClass() // 0x652960
{
	PowerNeedRedraw = false; // +0x150C
	unknown_timer_1510.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1510; 0x6C8C40
	unknown_timer_1510.TimeLeft = 0; // +0x1518
	unknown_151C = 0;                // +0x151C
	unknown_timer_1520.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1520
	unknown_timer_1520.TimeLeft = 0; // +0x1528
	PowerOutput = -1;          // +0x153C
	PowerDrain = -1;           // +0x1540
	unknown_152C = 0;          // +0x152C
	unknown_1530 = 0;          // +0x1530
	unknown_1534 = 0;          // +0x1534
	unknown_bool_1538 = false; // +0x1538
	// Then the vtable (0x7EFF54).
}

// gamemd 0x6404B0 PowerClass::~PowerClass() (deleting)
PowerClass::~PowerClass()
{
	// The deleting form calls the radar layer's destructor (0x652C00) and
	// frees the object (0x7C8B3D) when bit 0 of its flag is set: `delete`
	// of a PowerClass here. The layer's own fields need nothing (the two
	// timers have no destructor); the base's destructor runs after this
	// empty body.
}

// gamemd 0x63F730 PowerClass::Init_Clear()
void PowerClass::Init_Clear()
{
	RadarClass::Init_Clear(); // 0x652DE0 on `this`
	PowerOutput = -1; // +0x153C
	PowerDrain = -1;  // +0x1540
	// Each timer is copied from a stack timer started on the system clock
	// with no time left; its clock word takes the stack timer's clock
	// word, an uninitialized stack word in the original, which nothing
	// reads: left as it was here.
	unknown_timer_1510.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1510; 0x6C8C40
	unknown_timer_1510.TimeLeft = 0;                                        // +0x1518
	unknown_151C = 0;                                                       // +0x151C
	unknown_timer_1520.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1520
	unknown_152C = 0;          // +0x152C
	unknown_1530 = 0;          // +0x1530
	unknown_1534 = 0;          // +0x1534
	unknown_bool_1538 = false; // +0x1538
	unknown_timer_1520.TimeLeft = 0; // +0x1528
}

// gamemd 0x63F7E0 PowerClass::DisposeOfArt()
void PowerClass::DisposeOfArt()
{
	RadarClass::DisposeOfArt(); // 0x652D90 on `this`
	if (PowerBarShapeOwned) { // 0xAC4E78
		::operator delete(PowerBarShape); // 0xAC4E74; 0x7C8B3D
		PowerBarShapeOwned = false;
		// Quirk kept: PowerBarShape still names the freed block.
	}
}

// gamemd 0x63F7C0 PowerClass::Init_For_House()
void PowerClass::Init_For_House()
{
	RadarClass::Init_For_House(); // 0x652E90 on `this`
	PowerBarShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("POWERP.SHP", PowerBarShapeOwned)); // 0x836D9C; 0x4A38D0
}
