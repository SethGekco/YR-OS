// VERIFIES 0x65B8F0
// VERIFIES 0x65B9C0
// VERIFIES 0x65BB50
// VERIFIES 0x65BD00
// VERIFIES 0x6CBEE0
// RadSiteClass's share of a cell (GetRadLevelAt) and the three passes over
// the site's square (Radiate, DecreaseRadiation, Deactivate), and
// SuperClass::AnimStage. The anchors are by hand: the base cell gets the
// whole level, a cell beyond the spread nothing, a cell one or two cells
// away about 300 or 100 of 500. The exact shares of the cells in between
// come from a model in this file that asks the executable's own root
// (Math::sqrt, table-driven) and chopped arithmetic (FPU) for the distance
// and the share, written out separately from the converted code.
// AnimStage's values are by hand.
#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The model: the share of `level` at (dx, dy) cells from the base cell of
// a site whose reach is `reach` leptons, on flat ground.
double Share(int dx, int dy, int reach, int level)
{
	double const x = 256.0 * dx;
	double const y = 256.0 * dy;
	int const distance = FPU::Ftol(Math::sqrt(x * x + 0.0 + y * y));
	if (distance > reach) {
		return 0.0;
	}
	return FPU::Chop_Multiply(FPU::Chop_Divide(double(reach - distance), double(reach)), double(level));
}

} // namespace

int main()
{
	auto rulesPtr = std::make_unique<RulesClass>();
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = rulesPtr.get();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;

	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{short(i % 512), short(i / 512)};
		cells[i] = &storage[i];
	}
	CellClass ** const savedItems = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = int(cells.size());
	auto at = [&](int x, int y) -> CellClass & { return storage[y * 512 + x]; };
	auto clear = [&]() {
		for (CellClass & cell : storage) {
			cell.RadLevel = 0.0;
		}
	};

	// The site dies before the map is put back: its destructor (0x65B2F0)
	// clears its base cell's site.
	std::unique_ptr<RadSiteClass> sitePtr = std::make_unique<RadSiteClass>();
	RadSiteClass & site = *sitePtr;
	site.BaseCell = CellStruct{10, 3};
	site.SetSpread(2); // 640 leptons
	site.RadLevel = 500;
	site.LevelSteps = 10;
	Check("the reach of two cells", site.SpreadInLeptons == 640);

	// 0x65B8F0
	{
		CellStruct const base{10, 3};
		Check("GetRadLevelAt: the base cell gets the whole level", site.GetRadLevelAt(&base) == 500.0);
		CellStruct const beside{11, 3};
		double const one = site.GetRadLevelAt(&beside);
		Check("GetRadLevelAt: one cell away, about 300", std::fabs(one - 300.0) < 2.0 && one == Share(1, 0, 640, 500));
		CellStruct const two{10, 5};
		double const far = site.GetRadLevelAt(&two);
		Check("GetRadLevelAt: two cells away, about 100", std::fabs(far - 100.0) < 2.0 && far == Share(0, 2, 640, 500));
		CellStruct const diagonal{9, 2};
		double const slanted = site.GetRadLevelAt(&diagonal);
		// 640 - 362 leptons of 640: about 217.
		Check("GetRadLevelAt: one cell diagonally, about 217", std::fabs(slanted - 217.0) < 2.0
			&& slanted == Share(-1, -1, 640, 500));
		CellStruct const corner{12, 5};
		Check("GetRadLevelAt: the square's corner is out of reach", site.GetRadLevelAt(&corner) == 0.0);
		CellStruct const three{13, 3};
		Check("GetRadLevelAt: three cells away, nothing", site.GetRadLevelAt(&three) == 0.0);
		// The same on both sides.
		CellStruct const left{9, 3};
		CellStruct const up{10, 2};
		Check("GetRadLevelAt: the same in every direction", site.GetRadLevelAt(&left) == one
			&& site.GetRadLevelAt(&up) == one);
	}

	// 0x65B9C0: every cell of the square gains its share; nothing outside.
	{
		clear();
		at(11, 3).RadLevel = 7.0;
		at(13, 3).RadLevel = 3.25;
		at(7, 3).RadLevel = 3.25;
		at(10, 0).RadLevel = 3.25;
		at(10, 6).RadLevel = 3.25;
		site.Radiate();
		Check("Radiate: the base cell", at(10, 3).RadLevel == 500.0);
		Check("Radiate: added to what is there", at(11, 3).RadLevel == FPU::Chop_Add(Share(1, 0, 640, 500), 7.0));
		bool square = true;
		for (int y = 1; y <= 5; ++y) {
			for (int x = 8; x <= 12; ++x) {
				if (x == 11 && y == 3) {
					continue;
				}
				square = square && at(x, y).RadLevel == Share(x - 10, y - 3, 640, 500);
			}
		}
		Check("Radiate: every cell of the square has its share", square);
		Check("Radiate: the corners are in the square and get nothing", at(8, 1).RadLevel == 0.0
			&& at(12, 5).RadLevel == 0.0 && at(8, 5).RadLevel == 0.0 && at(12, 1).RadLevel == 0.0);
		Check("Radiate: nothing outside the square", at(13, 3).RadLevel == 3.25 && at(7, 3).RadLevel == 3.25
			&& at(10, 0).RadLevel == 3.25 && at(10, 6).RadLevel == 3.25);
		site.Radiate();
		Check("Radiate: a second pass adds again", at(10, 3).RadLevel == 1000.0);
	}

	// 0x65BD00: one step (a tenth of the share) comes off, not below zero.
	{
		clear();
		site.Radiate();
		at(12, 3).RadLevel = 1.0;   // less than its step of about 10
		at(13, 3).RadLevel = 3.25;
		site.DecreaseRadiation();
		Check("DecreaseRadiation: the base cell loses a tenth", at(10, 3).RadLevel == 450.0);
		double const one = Share(1, 0, 640, 500);
		Check("DecreaseRadiation: a neighbor loses a tenth of its share",
			at(11, 3).RadLevel == FPU::Chop_Subtract(one, FPU::Chop_Divide(one, 10.0))
			&& std::fabs(at(11, 3).RadLevel - 270.0) < 2.0);
		Check("DecreaseRadiation: never below zero", at(12, 3).RadLevel == 0.0);
		Check("DecreaseRadiation: nothing outside the square", at(13, 3).RadLevel == 3.25);
		for (int i = 0; i < 9; ++i) {
			site.DecreaseRadiation();
		}
		Check("DecreaseRadiation: ten steps take the base cell's share", at(10, 3).RadLevel == 0.0);
	}

	// 0x65BB50: what is left comes off at once: the step times the steps
	// left, RadTimeLeft / RadLevelDelay + 1 (an integer division).
	{
		rulesPtr->RadLevelDelay = 90;
		clear();
		site.Radiate();
		at(13, 3).RadLevel = 3.25;
		site.RadTimeLeft = 200; // 200 / 90 = 2, so three steps
		site.Deactivate();
		Check("Deactivate: three steps off the base cell", at(10, 3).RadLevel == 350.0);
		double const one = Share(1, 0, 640, 500);
		Check("Deactivate: three steps off a neighbor",
			at(11, 3).RadLevel == FPU::Chop_Subtract(one, FPU::Chop_Multiply(FPU::Chop_Divide(one, 10.0), 3.0))
			&& std::fabs(at(11, 3).RadLevel - 210.0) < 2.0);
		Check("Deactivate: nothing outside the square", at(13, 3).RadLevel == 3.25);

		// The whole time left: 900 / 90 + 1 = 11 steps, more than there is.
		clear();
		site.Radiate();
		site.RadTimeLeft = 900;
		site.Deactivate();
		Check("Deactivate: more steps than there is level leave zero", at(10, 3).RadLevel == 0.0
			&& at(11, 3).RadLevel == 0.0);

		// No time left: one step.
		clear();
		site.Radiate();
		site.RadTimeLeft = 0;
		site.Deactivate();
		Check("Deactivate: no time left is one step", at(10, 3).RadLevel == 450.0);
		site.RadTimeLeft = 89;
		site.Deactivate();
		Check("Deactivate: less than one delay is one step", at(10, 3).RadLevel == 400.0);

		// A zero delay divides by zero in the executable; with the fixes,
		// one step.
		if constexpr (Fixes::Enabled) {
			rulesPtr->RadLevelDelay = 0;
			site.RadTimeLeft = 200;
			site.Deactivate();
			Check("Deactivate: a zero delay is one step", at(10, 3).RadLevel == 350.0);
		}
	}

	// A site without spread covers its own cell only.
	{
		clear();
		RadSiteClass spot;
		spot.BaseCell = CellStruct{20, 4};
		spot.SetSpread(0); // 128 leptons
		spot.RadLevel = 80;
		spot.LevelSteps = 4;
		spot.Radiate();
		Check("Radiate without spread: the cell itself", at(20, 4).RadLevel == 80.0 && at(21, 4).RadLevel == 0.0
			&& at(19, 4).RadLevel == 0.0 && at(20, 3).RadLevel == 0.0 && at(20, 5).RadLevel == 0.0);
		spot.DecreaseRadiation();
		Check("DecreaseRadiation without spread", at(20, 4).RadLevel == 60.0);
	}

	// 0x6CBEE0: 54 stages over the recharge time, the last shown only when
	// the weapon is ready.
	{
		SuperWeaponTypeClass type;
		type.RechargeTime = 1000;
		SuperClass super{};
		super.Type = &type;
		super.CustomChargeTime = -1;
		super.RechargeTimer.StartTime = -1; // stopped: TimeLeft is what is left
		super.RechargeTimer.TimeLeft = 500;
		Check("AnimStage: a weapon the house does not have", super.AnimStage() == 0);
		super.IsPresent = true;
		Check("AnimStage: half charged", super.AnimStage() == 27);
		super.RechargeTimer.TimeLeft = 1000;
		Check("AnimStage: not charged", super.AnimStage() == 0);
		super.RechargeTimer.TimeLeft = 20;   // 0.98 * 54 = 52.92
		Check("AnimStage: 52.92 is stage 52", super.AnimStage() == 52);
		super.RechargeTimer.TimeLeft = 18;   // 0.982 * 54 = 53.028
		Check("AnimStage: 53.028 is stage 53", super.AnimStage() == 53);
		super.RechargeTimer.TimeLeft = 0;    // 54, cut to 53 while not ready
		Check("AnimStage: charged but not ready stops at 53", super.AnimStage() == 53);
		super.IsReady = true;
		Check("AnimStage: ready", super.AnimStage() == 54);
		super.RechargeTimer.TimeLeft = 500;
		Check("AnimStage: ready, whatever the timer says", super.AnimStage() == 54);
		super.IsReady = false;

		// A running timer: 600 frames from frame 900, at frame 1000.
		super.RechargeTimer.StartTime = 900;
		super.RechargeTimer.TimeLeft = 600;
		Check("AnimStage: a running timer", super.AnimStage() == 27);
		Unsorted::CurrentFrame = 1500;
		Check("AnimStage: a timer that ran out", super.AnimStage() == 53);
		Unsorted::CurrentFrame = 1000;
		super.RechargeTimer.StartTime = -1;

		// The weapon's own charge time instead of the type's.
		super.CustomChargeTime = 200;
		super.RechargeTimer.TimeLeft = 100;
		Check("AnimStage: a custom charge time", super.AnimStage() == 27);
		super.CustomChargeTime = -1;

		// No recharge time: 0 / 0, which the conversion turns into 0.
		type.RechargeTime = 0;
		super.RechargeTimer.TimeLeft = 0;
		Check("AnimStage: no recharge time", super.AnimStage() == 0);
		super.RechargeTimer.TimeLeft = 10;
		Check("AnimStage: no recharge time, time left", super.AnimStage() == 0);
		type.RechargeTime = 1000;

		// Charge and drain: ready does not show the last stage, and while
		// draining the bar runs backwards over RechargeTime *
		// ChargeToDrainRatio frames.
		type.UseChargeDrain = true;
		rulesPtr->ChargeToDrainRatio = 0.5;
		super.IsReady = true;
		super.ChargeDrainState = 1;
		super.RechargeTimer.TimeLeft = 500;
		Check("AnimStage: charging, half way", super.AnimStage() == 27);
		super.RechargeTimer.TimeLeft = 0;
		Check("AnimStage: charging, done, stops at 53", super.AnimStage() == 53);
		super.ChargeDrainState = 2;
		super.RechargeTimer.TimeLeft = 500;  // nothing drained of 500
		Check("AnimStage: draining starts full", super.AnimStage() == 53);
		super.RechargeTimer.TimeLeft = 250;  // half drained
		Check("AnimStage: draining, half way", super.AnimStage() == 27);
		super.RechargeTimer.TimeLeft = 0;
		Check("AnimStage: drained", super.AnimStage() == 0);
		super.ChargeDrainState = 0;
		super.RechargeTimer.TimeLeft = 500;
		Check("AnimStage: charge and drain, state 0", super.AnimStage() == 27);
	}

	sitePtr.reset();
	MapClass::Instance.Cells.Items = savedItems;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
