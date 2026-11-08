// VERIFIES 0x724520
// VERIFIES 0x724530
// VERIFIES 0x724540
// VERIFIES 0x724C00
// VERIFIES 0x642B10
// VERIFIES 0x642B20
// VERIFIES 0x69DFF0
// VERIFIES 0x724520 (ToolTipManager::SetTimerDelay), 0x724530
// (SaveTimerDelay), 0x724540 (RestoreTimeDelay), 0x724C00
// (IsToolTipShowing), 0x642B10 / 0x642B20 (ProgressScreenClass::SetSide /
// GetSide) and 0x69DFF0 (ShapeButtonClass::StopFlashing). Expected values
// read off the pseudocode.
#include "ui/progressscreenclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class TestButton : public ShapeButtonClass
{
public:
	void MarkRedraw() override {}
};

} // namespace

int main()
{
	ToolTipManager tips{};
	tips.SetTimerDelay(300);
	Check("delay set", tips.ToolTipDelay == 300);
	tips.SaveTimerDelay();
	Check("delay saved", tips.LastToolTipDelay == 300);
	tips.SetTimerDelay(10);
	Check("delay changed", tips.ToolTipDelay == 10 && tips.LastToolTipDelay == 300);
	tips.RestoreTimeDelay();
	Check("delay restored", tips.ToolTipDelay == 300);
	Check("no tooltip showing", !tips.IsToolTipShowing());
	ToolTip tip{};
	tips.CurrentToolTip = &tip;
	Check("tooltip showing", tips.IsToolTipShowing());

	ProgressScreenClass screen{};
	screen.SetSide(2);
	Check("side set", screen.PlayerSide == 2 && screen.GetSide() == 2);
	screen.SetSide(-1);
	Check("side -1", screen.GetSide() == -1);

	TestButton button;
	button.IsToFlash = true;
	button.FlashDelay = 0;
	button.FlashCounter = 4;
	Check("not flashing", !button.StopFlashing());
	Check("not flashing leaves the fields", button.IsToFlash && button.FlashCounter == 4);
	button.FlashDelay = 5;
	Check("flashing stopped", button.StopFlashing());
	Check("flash fields cleared", !button.IsToFlash && button.FlashDelay == 0 && button.FlashCounter == 0);
	Check("stopped twice", !button.StopFlashing());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
