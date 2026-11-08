// VERIFIES 0x723EA0
// VERIFIES 0x723EB0
// VERIFIES 0x723EA0 (ToggleClass::TurnOn) and 0x723EB0 (ToggleClass::TurnOff).
// Expected values read off the pseudocode.
#include "ui/toggleclass.h"

#include <cstdio>

namespace {

class CountingToggle : public ToggleClass
{
public:
	void MarkRedraw() override { ++Redraws; }
	int Redraws = 0;
};

} // namespace

int main()
{
	int failures = 0;
	CountingToggle toggle;
	toggle.IsOn = false;
	toggle.IsPressed = true;
	toggle.TurnOn();
	if (!toggle.IsOn || toggle.Redraws != 1) {
		std::printf("FAIL TurnOn\n");
		++failures;
	}
	toggle.TurnOn();
	if (!toggle.IsOn || toggle.Redraws != 2) {
		std::printf("FAIL TurnOn again still redraws\n");
		++failures;
	}
	toggle.TurnOff();
	if (toggle.IsOn || toggle.Redraws != 3) {
		std::printf("FAIL TurnOff\n");
		++failures;
	}
	if (!toggle.IsPressed) {
		std::printf("FAIL IsPressed untouched\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
