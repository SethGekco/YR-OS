// VERIFIES 0x69E050
// VERIFIES 0x69E060
// VERIFIES 0x69DEA0
// VERIFIES 0x69DFC0
// VERIFIES 0x69E010
// VERIFIES 0x6CFCC0
// VERIFIES 0x6CFD40
// VERIFIES 0x724510
// VERIFIES 0x724550
// VERIFIES 0x724560
// VERIFIES 0x724570
// VERIFIES 0x7BCAE0
// VERIFIES 0x7BCAF0
// VERIFIES 0x69E050 (ShapeButtonClass::IsFlashing), 0x69E060 (ToFlash),
// 0x69DEA0 (SetLoadedStatus), 0x69DFC0 (StartFlashing), 0x69E010 (AI),
// 0x6CFCC0 (FindIndex), 0x6CFD40 (GetButton); 0x724510
// (ToolTipManager::GetTimerDelay), 0x724550 (GetLifeTime), 0x724560
// (SetLifeTime), 0x724570 (GetToolTipCount); 0x7BCAE0
// (ZBuffer::ReleaseSurface), 0x7BCAF0 (Blitter). Expected values worked
// out by hand from the pseudocode.
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int surfacesDeleted = 0;

class RecordingSurface : public Surface
{
public:
	~RecordingSurface() override { ++surfacesDeleted; }
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

} // namespace

int main()
{
	// --- ShapeButtonClass ---
	ShapeButtonClass button{};
	Check("not flashing", !button.IsFlashing() && !button.ToFlash());
	Check("start flashing", button.StartFlashing(3, 2, true));
	Check("flash state", button.IsFlashing() && button.ToFlash() && button.FlashDelay == 3 && button.FlashCounter == 5);
	Check("start again refused", !button.StartFlashing(1, 1, false) && button.FlashDelay == 3);
	// Five frames to the first flip, three to the next.
	int flips = 0;
	for (int i = 0; i < 4; ++i) {
		if (button.AI()) {
			++flips;
		}
	}
	Check("no flip yet", flips == 0 && button.FlashCounter == 1 && button.ToFlash());
	Check("first flip", button.AI() && !button.ToFlash() && button.FlashCounter == 3);
	Check("second flip after the delay", !button.AI() && !button.AI() && button.AI() && button.ToFlash());
	// Disabled: AI stops the flash.
	button.Disabled = true;
	Check("disabled stops", button.AI() && !button.IsFlashing() && !button.ToFlash() && button.FlashCounter == 0);
	Check("disabled and idle", !button.AI());
	button.Disabled = false;
	Check("idle AI", !button.AI());
	Check("stop when not flashing", !button.StopFlashing());
	button.StartFlashing(2, 0, false);
	Check("stop flashing", button.StopFlashing() && !button.IsFlashing());
	button.SetLoadedStatus(true);
	Check("loaded status", button.IsShapeLoaded);
	button.SetLoadedStatus(false);
	Check("loaded status cleared", !button.IsShapeLoaded);

	Check("FindIndex first", ShapeButtonClass::FindIndex("Team01") == 0);
	Check("FindIndex last", ShapeButtonClass::FindIndex("Cheer") == 10);
	Check("FindIndex middle", ShapeButtonClass::FindIndex("Guard") == 6 && ShapeButtonClass::FindIndex("PlanningMode") == 9);
	Check("FindIndex is exact", ShapeButtonClass::FindIndex("guard") == -1 && ShapeButtonClass::FindIndex("") == -1);
	ShapeButtonClass::ButtonSlots[0] = 24;
	ShapeButtonClass::ButtonSlots[1] = 25;
	ShapeButtonClass::ButtonSlots[2] = -1;
	ShapeButtonClass::ButtonSlots[3] = 0;
	Check("GetButton", ShapeButtonClass::GetButton(0) == &ShapeButtonClass::Buttons[24]
		&& ShapeButtonClass::GetButton(3) == &ShapeButtonClass::Buttons[0]);
	Check("GetButton out of range", ShapeButtonClass::GetButton(1) == nullptr && ShapeButtonClass::GetButton(2) == nullptr);

	// --- ToolTipManager ---
	ToolTipManager tips{};
	tips.SetTimerDelay(250);
	Check("GetTimerDelay", tips.GetTimerDelay() == 250);
	tips.SetLifeTime(4000);
	Check("life time", tips.GetLifeTime() == 4000 && tips.ToolTipLifeTime == 4000);
	Check("no tips", tips.GetToolTipCount() == 0);
	ToolTip tip{};
	ToolTip * items[2] = {&tip, &tip};
	tips.ToolTips.SetCapacity(2, items);
	tips.ToolTips.Count = 2;
	Check("two tips", tips.GetToolTipCount() == 2);
	tips.ToolTips.SetCapacity(0);

	// --- ZBuffer ---
	{
		ZBuffer buffer{};
		RecordingSurface * surface = new RecordingSurface;
		buffer.Surface = surface;
		buffer.ReleaseSurface();
		Check("ReleaseSurface deletes", surfacesDeleted == 1);
		buffer.Surface = nullptr;
		buffer.ReleaseSurface();
		Check("ReleaseSurface without a surface", surfacesDeleted == 1);
	}
	{
		// Blitter: aligned start, even count.
		alignas(4) unsigned short words[8];
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words, 4, 0xABCD);
		Check("blit aligned even", words[0] == 0xABCD && words[3] == 0xABCD && words[4] == 0);
		// Aligned start, odd count: the last word is written after pairs.
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words, 5, 0x1111);
		Check("blit aligned odd", words[4] == 0x1111 && words[5] == 0);
		// Aligned, count 1: no pair, so the odd word is skipped (quirk).
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words, 1, 0x2222);
		Check("blit single word skipped", words[0] == 0);
		// Unaligned start: a leading word, then pairs.
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words + 1, 4, 0x3333);
		Check("blit unaligned", words[0] == 0 && words[1] == 0x3333 && words[4] == 0x3333 && words[5] == 0);
		// Unaligned, count 2: leading word, no pair, trailing skipped.
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words + 1, 2, 0x4444);
		Check("blit unaligned pair short", words[1] == 0x4444 && words[2] == 0);
		// Zero count writes nothing.
		std::memset(words, 0, sizeof(words));
		ZBuffer::Blitter(words + 1, 0, 0x5555);
		Check("blit nothing", words[1] == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
