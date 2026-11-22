// The power bar (wave 15g): its scale and split, its update and its
// drawing, on the wave 10a world. Expected values from a Python model of
// the chopped double arithmetic (scratch model w15g_power.py: BarScale
// 400 / (power + drain + 400) of the rows, SplitBar's shares) and by hand
// for the steps. The radar's drawing (0x653100, converted in wave 18b)
// runs on the quiet radar of tests/w18u_radarspy.h, which records the
// calls. The radar's update (0x653850) is real
// since wave 18g and counted by its effect on VoxClass::DisableCount.
// VERIFIES 0x63F850
// VERIFIES 0x63F960
// VERIFIES 0x63FEA0
// VERIFIES 0x63FB20
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"
#include "w18u_radarspy.h"

#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/mainloop.h"
#include "graphics/sidebarpalette.h"
#include "power/powerclass.h"
#include "sidebar/sidebarclass.h"

#include <vector>

using namespace W10a;

namespace {

World * theWorld = nullptr;

// The player's two buildings: power 200 and drain 200 in all.
struct Plant
{
	Plant()
	{
		Generator.Power = 300;
		Consumer.Drain = 100;
		First.Type = &Generator;
		Second.Type = &Consumer;
		Items[0] = &First;
		Items[1] = &Second;
	}
	~Plant()
	{
		Retire(First);
		Retire(Second);
	}
	BuildingTypeClass Generator;
	BuildingTypeClass Consumer;
	FakeBuilding First;
	FakeBuilding Second;
	BuildingClass * Items[2];
};

void Stopped(CDTimerClass & timer, int left)
{
	timer.StartTime = -1;
	timer.TimeLeft = left;
}

void TestScale(HouseClass & player, Plant & plant)
{
	int const savedStrip = SidebarClass::StripHeight;
	SidebarClass::StripHeight = 300; // 101 rows
	PowerClass const & power = PowerClass::Instance;
	{
		LentArray<BuildingClass *> lent(player.Buildings, plant.Items, 0);
		CheckIs("scale: no buildings, one row", power.BarScale(), 1);
	}
	plant.Generator.Power = 300;
	plant.Consumer.Drain = 100;
	{
		LentArray<BuildingClass *> lent(player.Buildings, plant.Items, 2);
		// 400 / 800 of 101: 50.5 -> 50 used, 51 left.
		CheckIs("scale: half", power.BarScale(), 51);
		plant.Generator.Power = -500;
		plant.Consumer.Drain = -400;
		// 400 / -500: negative, none used.
		CheckIs("scale: negative, all rows", power.BarScale(), 101);
		plant.Generator.Power = 300;
		plant.Consumer.Drain = 100;

		// The split at that scale: output 250, drain 100 -> 100 up to 100,
		// 50 past it; shares 0.4, 0.2, 0.4 of 51 -> excess 10, surplus 20,
		// the drain 20 plus the fractions left (about 1.0) and 0.01 -> 21.
		player.PowerOutput = 250;
		player.PowerDrain = 100;
		int excess = -1;
		int surplus = -1;
		int drain = -1;
		CheckIs("split: the rows", power.SplitBar(&excess, &surplus, &drain), 101);
		Check("split: 10, 20, 21", excess == 10 && surplus == 20 && drain == 21);
		// Less output than drain: all drain.
		player.PowerOutput = 50;
		power.SplitBar(&excess, &surplus, &drain);
		Check("split: short of power", excess == 0 && surplus == 0 && drain == 51);
		// Nothing at all: all drain too.
		player.PowerOutput = 0;
		player.PowerDrain = 0;
		power.SplitBar(&excess, &surplus, &drain);
		Check("split: nothing", excess == 0 && surplus == 0 && drain == 51);
	}
	SidebarClass::StripHeight = savedStrip;
}

void TestUpdate(HouseClass & player, Plant & plant)
{
	PowerClass & power = PowerClass::Instance;
	TabClass & tab = TabClass::Instance;
	int const savedStrip = SidebarClass::StripHeight;
	SidebarClass::StripHeight = 30; // 11 rows; the buildings' scale 6
	LentArray<BuildingClass *> lent(player.Buildings, plant.Items, 2);
	player.PowerOutput = 250;
	player.PowerDrain = 100;
	// At scale 6 the split is excess 1, surplus 2, drain 3 (model).
	// The radar's update (0x653850) is real since wave 18g: each call ends
	// letting the voices speak again (VoxClass::Enable, the chrono screen
	// effect being off), one off DisableCount, which counts the calls.
	int const savedDisable = VoxClass::DisableCount;
	VoxClass::DisableCount = 100;
	auto const updates = [] { return 100 - VoxClass::DisableCount; };
	int const key = 0x41;
	Point2D const mouse{7, 8};

	// The sidebar hidden: only the radar, which gets the key (the options
	// button's 0x80F3 asks for special dialog 1). The constructor
	// (0x63F6B0, converted in wave 22u) leaves the output -1; 0 here, to see
	// that it is left alone.
	tab.IsSidebarActive = false;
	power.PowerOutput = 0;
	power.Update(key, mouse);
	Check("hidden: the radar only", updates() == 1 && power.PowerOutput == 0 && !power.PowerNeedRedraw);
	int const savedDialog = Game::SpecialDialog;
	Game::SpecialDialog = 0;
	int const options = 0x80F3;
	power.Update(options, mouse);
	Check("hidden: the key to the radar", updates() == 2 && Game::SpecialDialog == 1 && power.PowerOutput == 0);
	Game::SpecialDialog = savedDialog;
	VoxClass::DisableCount = 99;
	tab.IsSidebarActive = true;

	// A change of power: redrawn, blinking 10 times every 3 ticks, the
	// values kept (drain, output), and the drain run one step up; the bar's
	// timer then runs 1 / 6 * 5 -> 0 ticks.
	Stopped(power.unknown_timer_1520, 0);
	tab.SidebarNeedsRedraw = false;
	theWorld->Tactical.Redrawing = false;
	power.Update(key, mouse);
	Check("change: redrawn", power.PowerNeedRedraw && tab.SidebarNeedsRedraw && theWorld->Tactical.Redrawing);
	Check("change: blinking", power.unknown_151C == 10 && power.unknown_timer_1510.TimeLeft == 3
		&& power.unknown_timer_1510.StartTime != -1);
	Check("change: drain and output kept", power.PowerOutput == 100 && power.PowerDrain == 250);
	Check("change: the drain run up one", power.unknown_1534 == 1 && power.unknown_152C == 0 && power.unknown_1530 == 0
		&& power.unknown_bool_1538);
	Check("change: the bar's timer", power.unknown_timer_1520.TimeLeft == 0 && power.unknown_timer_1520.StartTime != -1);

	// Still moving: the next step, timer 2 / 6 * 5 -> 1 tick.
	power.PowerNeedRedraw = false;
	Stopped(power.unknown_timer_1520, 0);
	power.Update(key, mouse);
	Check("moving: redrawn, not restarted", power.PowerNeedRedraw && power.unknown_151C == 10);
	Check("moving: the drain run up again", power.unknown_1534 == 2 && power.unknown_timer_1520.TimeLeft == 1);

	// The bar's timer running: nothing moves.
	Stopped(power.unknown_timer_1520, 50);
	power.Update(key, mouse);
	Check("waiting: no step", power.unknown_1534 == 2 && power.unknown_bool_1538);

	// A drain run too long: one down, and the first run short of its share
	// (the excess, 0 of 1) one up.
	power.unknown_1534 = 5;
	Stopped(power.unknown_timer_1520, 0);
	power.Update(key, mouse);
	Check("down: drain one less, excess one more", power.unknown_1534 == 4 && power.unknown_152C == 1
		&& power.unknown_1530 == 0);
	// Drain 3, excess 1: the surplus moves up; then the timer is 5 / 6 * 5
	// -> 4 ticks.
	power.unknown_1534 = 3;
	Stopped(power.unknown_timer_1520, 0);
	power.Update(key, mouse);
	Check("surplus up", power.unknown_1530 == 1 && power.unknown_1534 == 3 && power.unknown_152C == 1
		&& power.unknown_timer_1520.TimeLeft == 4);

	// Settled: every run at its share; the step clears the moving flag.
	power.unknown_1530 = 2;
	Stopped(power.unknown_timer_1520, 0);
	power.Update(key, mouse);
	Check("settled: not moving", !power.unknown_bool_1538);
	// Not moving and no change: the blink steps down once its timer is out.
	power.PowerNeedRedraw = false;
	tab.SidebarNeedsRedraw = false;
	power.unknown_151C = 3;
	Stopped(power.unknown_timer_1510, 0);
	power.Update(key, mouse);
	Check("blink: one step down", power.unknown_151C == 2 && power.PowerNeedRedraw && tab.SidebarNeedsRedraw
		&& power.unknown_timer_1510.TimeLeft == 3 && power.unknown_timer_1510.StartTime != -1);
	Stopped(power.unknown_timer_1510, 40);
	power.Update(key, mouse);
	Check("blink: its timer running", power.unknown_151C == 2);
	Check("the radar every time", updates() == 9);
	VoxClass::DisableCount = savedDisable;
	SidebarClass::StripHeight = savedStrip;
}

void TestDraw()
{
	PowerClass & power = PowerClass::Instance;
	TabClass & tab = TabClass::Instance;
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite bar(1, 1, 5);
	spy.Watch(bar);
	Surface * const savedSidebar = DSurface::Sidebar;
	ConvertClass * const savedPal = FileSystem::SIDEBAR_PAL;
	SHPStruct * const savedShape = PowerClass::PowerBarShape;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedStrip = SidebarClass::StripHeight;
	DSurface::Sidebar = &spy.Screen;
	FileSystem::SIDEBAR_PAL = palette.Get();
	PowerClass::PowerBarShape = bar.Get();
	DSurface::SidebarBounds = RectangleStruct{0, 10, 168, 400};
	SidebarClass::StripHeight = 30; // 11 rows
	std::vector<int> radar;
	W18uRadar::Spy radarSpy([&](bool full) { radar.push_back(full ? 1 : 0); });

	// 11 rows: 5 empty (frame 0), the excess 1 (frame 1), the surplus 3
	// (frame 2), the drain 2 (frame 3), three pixels apart from y 10 + 0x45
	// = 79, at x 5 (the Allied side).
	power.unknown_152C = 1;
	power.unknown_1530 = 3;
	power.unknown_1534 = 2;
	power.unknown_151C = 3; // odd: no blink frame
	tab.IsSidebarActive = true;
	theWorld->Scenario.PlayerSideIndex = 0;
	SidebarClass::ActiveStripChanged = false;
	power.PowerNeedRedraw = true;
	power.Draw(false);
	std::vector<ShapeSpy::Drawn> const drawn = spy.Draws();
	int const frames[11] = {0, 0, 0, 0, 0, 1, 2, 2, 2, 3, 3};
	bool laid = drawn.size() == 11;
	for (std::size_t i = 0; laid && i < 11; ++i) {
		laid = drawn[i].Frame == frames[i] && drawn[i].Pixel.X == 5 && drawn[i].Pixel.Y == 79 + 3 * static_cast<int>(i);
	}
	Check("draw: the eleven rows", laid);
	Check("draw: flagged", !power.PowerNeedRedraw && SidebarClass::ActiveStripChanged);
	Check("draw: the radar after it", radar.size() == 1 && radar[0] == 0);

	// An even blink count: frame 4 takes the first run's first row (the
	// excess run of 1 then draws nothing more); the Soviet side at x 0.
	spy.Clear();
	power.unknown_151C = 4;
	theWorld->Scenario.PlayerSideIndex = 1;
	power.Draw(true);
	std::vector<ShapeSpy::Drawn> const blink = spy.Draws();
	int const blinkFrames[11] = {0, 0, 0, 0, 0, 4, 2, 2, 2, 3, 3};
	laid = blink.size() == 11;
	for (std::size_t i = 0; laid && i < 11; ++i) {
		laid = blink[i].Frame == blinkFrames[i] && blink[i].Pixel.X == 0 && blink[i].Pixel.Y == 79 + 3 * static_cast<int>(i);
	}
	Check("draw: the blink row", laid);
	Check("draw: full to the radar", radar.size() == 2 && radar[1] == 1);
	// With no excess run (6 empty rows) the blink row carries into the
	// surplus run: its first row is skipped instead.
	spy.Clear();
	power.unknown_152C = 0;
	power.Draw(true);
	std::vector<ShapeSpy::Drawn> const carried = spy.Draws();
	int const carriedFrames[11] = {0, 0, 0, 0, 0, 0, 4, 2, 2, 3, 3};
	laid = carried.size() == 11;
	for (std::size_t i = 0; laid && i < 11; ++i) {
		laid = carried[i].Frame == carriedFrames[i];
	}
	Check("draw: the blink row carried", laid);

	// Nothing asked, or the sidebar hidden: only the radar.
	spy.Clear();
	power.Draw(false);
	tab.IsSidebarActive = false;
	power.PowerNeedRedraw = true;
	power.Draw(true);
	Check("draw: nothing asked or hidden", spy.Count() == 0 && power.PowerNeedRedraw && radar.size() == 5);
	theWorld->Scenario.PlayerSideIndex = 0;

	DSurface::Sidebar = savedSidebar;
	FileSystem::SIDEBAR_PAL = savedPal;
	PowerClass::PowerBarShape = savedShape;
	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripHeight = savedStrip;
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	RulesToTheEnd();
	static HouseClass player;
	HouseClass::CurrentPlayer = &player;
	{
		Plant plant;
		TestScale(player, plant);
		TestUpdate(player, plant);
	}
	TestDraw();
	HouseClass::CurrentPlayer = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
