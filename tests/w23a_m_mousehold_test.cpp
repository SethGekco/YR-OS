// VERIFIES 0x622610
//
// Mouse_Release_Hold (0x622610): one hold on the mouse let go (the count
// at 0xAC48EC never below zero); when none is left and the mouse is not
// captured, it is captured again (slots 7 and 6). The answer is the count
// left. Expected values by hand from the pseudocode.
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<std::string> events;

class Probe : public WWMouseClass
{
public:
	void HideCursor() override {}
	void ShowCursor() override {}
	int GetX() const override { return 0; }
	int GetY() const override { return 0; }
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
	bool IsCaptured() const override
	{
		events.push_back("captured?");
		return Held;
	}
	void CaptureMouse() override
	{
		events.push_back("capture");
		Held = true;
	}
	bool Held = false;
};

bool Events(std::vector<std::string> const & expected)
{
	return events == expected;
}

} // namespace

int main()
{
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	int const savedHolds = MouseHolds;
	Probe mouse;
	WWMouseClass::Instance = &mouse;

	// The last hold: captured again.
	MouseHolds = 1;
	events.clear();
	Check("last hold: answer 0", Mouse_Release_Hold() == 0);
	Check("last hold: asked, then captured", Events({"captured?", "capture"}) && mouse.Held && MouseHolds == 0);

	// Already captured: asked, nothing more.
	events.clear();
	Check("captured: answer 0", Mouse_Release_Hold() == 0);
	Check("captured: asked only", Events({"captured?"}) && MouseHolds == 0);

	// No hold: the count stays 0; not captured: captured.
	mouse.Held = false;
	events.clear();
	Check("no hold: answer 0", Mouse_Release_Hold() == 0);
	Check("no hold: captured", Events({"captured?", "capture"}) && MouseHolds == 0);

	// Holds left: the mouse is not asked.
	MouseHolds = 3;
	mouse.Held = false;
	events.clear();
	Check("holds left: answer 2", Mouse_Release_Hold() == 2);
	Check("holds left: mouse not asked", events.empty() && !mouse.Held);

	// A negative count is kept (only a positive one is lowered); the mouse
	// is not asked.
	MouseHolds = -2;
	events.clear();
	Check("negative: kept", Mouse_Release_Hold() == -2 && events.empty());

	// No mouse: only the count.
	WWMouseClass::Instance = nullptr;
	MouseHolds = 1;
	Check("no mouse: answer 0", Mouse_Release_Hold() == 0 && MouseHolds == 0);

	WWMouseClass::Instance = savedMouse;
	MouseHolds = savedHolds;
	if (failures == 0) {
		std::printf("w23a_m_mousehold: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
