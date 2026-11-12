// The chronosphere's screen effect (wave 12a).
// VERIFIES 0x53B460 (ChronoScreenEffect::Start)
// VERIFIES 0x53B560 (ChronoScreenEffect::Update)
//
// Expected values by hand from the disassembly. The DSurface constructor
// (0x4BA5A0) and GScreenClass::Render (0x4F4480) are pending seams: their
// handlers record what they were given and the state they saw; the
// DSurface handler makes a recording surface. The twist (0x53BBA0,
// converted in wave 12b and verified in w12m_twist_test.cpp) is seen by
// the unlocks of the snapshot and the twist it works out (a snapshot no
// taller than the strip it leaves out draws no pixel). The audio,
// announcer, pause and input callees are converted; their effects are read
// (the input manager's DoSomething, 0x54F720, converted in wave 12b, runs
// the message pump 0x5D4D50, a pending seam with a counting handler, twice).
#include "w10a_world.h"

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "drawing/drawing.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "super/chronoscreeneffect.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cmath>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::string order;
int deleted = 0;

// A surface that notes the size questions and the copy it is asked for.
struct Picture : Surface
{
	Picture(int width, int height) : Surface(width, height) {}
	~Picture() override { ++deleted; }
	void * Lock(int, int) override { return Pixels.empty() ? nullptr : Pixels.data(); }
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Surface::GetWidth() * 2; }
	int GetWidth() const override
	{
		order += 'W';
		return Surface::GetWidth();
	}
	int GetHeight() const override
	{
		order += 'H';
		return Surface::GetHeight();
	}
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		FillClip = &clip;
		FillArea = &rect;
		FillColor = color;
		++Fills;
		return true;
	}
	bool Fill(unsigned color) override
	{
		WholeColor = color;
		++Wholes;
		return true;
	}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		Source = source;
		First = unknown1;
		Second = unknown2;
		++Copies;
		return true;
	}
	Surface * Source = nullptr;
	bool First = true;
	bool Second = false;
	int Copies = 0;
	RectangleStruct const * FillClip = nullptr;
	RectangleStruct const * FillArea = nullptr;
	unsigned FillColor = 0;
	int Fills = 0;
	unsigned WholeColor = 1;
	int Wholes = 0;
	std::vector<unsigned short> Pixels;
	int Unlocks = 0;
};

// The float nearest 0.002 toward zero: one frame's twist speed (and
// angle), stored under the game's rounding.
float OneStep()
{
	float step = 0.002f;
	if (static_cast<double>(step) > 0.002) {
		step = std::nextafter(step, 0.0f);
	}
	return step;
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { ++Hidden; }
	int Hidden = 0;
};

struct Made
{
	int Width;
	int Height;
	bool System;
	bool Video;
};

} // namespace

int main()
{
	static World world;
	static Mouse mouse;
	static InputManagerClass input;
	WWMouseClass::Instance = &mouse;
	InputManagerClass::Instance = &input;
	int inputs = 0;
	Pending::Handler pump(0x5D4D50, [&inputs]() { ++inputs; });
	std::vector<Made> made;
	bool fail = false;
	Pending::Handler surfaces(0x4BA5A0, [&made, &fail](int width, int height, bool system, bool video) -> Surface * {
		made.push_back(Made{width, height, system, video});
		return fail ? nullptr : new Picture(width, height);
	});
	Picture composite(300, 200);
	DSurface::Composite = &composite;

	// No duration: nothing.
	ChronoScreenEffect::Start(0);
	ChronoScreenEffect::Start(-5);
	Check("start: nothing for no duration", made.empty() && ChronoScreenEffect::Status == 0 && order.empty()
		&& mouse.Hidden == 0);

	// A running start.
	ChronoScreenEffect::Snapshot = new Picture(1, 1);
	ChronoScreenEffect::TwistAngle = 1.5f;
	ChronoScreenEffect::TwistSpeed = 0.25f;
	ChronoScreenEffect::Sound.Unused = 0x55;
	ChronoScreenEffect::Sound.AudioIndex = nullptr;
	VocClass::VoicesEnabled = true;
	world.Scenario.UserInputLocked = false;
	int const disabled = VoxClass::DisableCount;
	order.clear();
	ChronoScreenEffect::Start(77);
	Check("start: the old snapshot is deleted", deleted == 1);
	Check("start: a surface of the composite's size, height asked first, in system memory", made.size() == 1
		&& made[0].Width == 300 && made[0].Height == 200 && made[0].System && !made[0].Video && order == "HW");
	Picture * const snapshot = static_cast<Picture *>(ChronoScreenEffect::Snapshot);
	Check("start: it copies the composite surface", snapshot != nullptr && snapshot->Copies == 1
		&& snapshot->Source == &composite && !snapshot->First && snapshot->Second);
	Check("start: the twist from 0", ChronoScreenEffect::TwistAngle == 0.0f && ChronoScreenEffect::TwistSpeed == 0.0f);
	Check("start: the durations and the status", ChronoScreenEffect::Duration == 77 && ChronoScreenEffect::FullDuration == 77
		&& ChronoScreenEffect::Status == 1 && ChronoScreenEffect::Active());
	Check("start: the sound handle made anew, its last word kept", ChronoScreenEffect::Sound.AudioIndex == &AudioIDXData::Instance
		&& ChronoScreenEffect::Sound.Event == nullptr && ChronoScreenEffect::Sound.Unused == 0x55);
	Check("start: voices off", !VocClass::VoicesEnabled);
	Check("start: the input lock remembered, the input locked", !ChronoScreenEffect::InputWasLocked
		&& world.Scenario.UserInputLocked && mouse.Hidden == 1 && inputs == 2);
	CheckIs("start: the announcer disabled", VoxClass::DisableCount, disabled + 1);

	// Started again while locked: remembered as locked; the surface that
	// could not be made is not copied into.
	fail = true;
	ChronoScreenEffect::Start(10);
	Check("start again: the snapshot deleted, none made", deleted == 2 && made.size() == 2
		&& ChronoScreenEffect::Snapshot == nullptr && ChronoScreenEffect::Duration == 10);
	Check("start again: the lock was on", ChronoScreenEffect::InputWasLocked);

	// --- Update ---
	int renders = 0;
	bool renderSaw = false;
	Picture * snap = new Picture(4, 4);
	// Both surfaces lock, so the twist is worked out; the snapshot is no
	// taller than the strip the twist leaves out (32), so no pixel moves.
	snap->Pixels.assign(16, 0);
	composite.Pixels.assign(300 * 200, 0);
	ChronoScreenEffect::FullDuration = 3;
	float const step = OneStep();
	Pending::Handler render(0x4F4480, [&](MapClass * map) {
		++renders;
		renderSaw = map == &MapClass::Instance && DSurface::Composite == snap && ChronoScreenEffect::Status == 0
			&& ChronoScreenEffect::DrawingSnapshot && ChronoScreenEffect::SavedComposite == &composite;
	});
	DSurface::Composite = &composite;
	ChronoScreenEffect::Snapshot = snap;
	world.Scenario.UserInputLocked = false;
	ChronoScreenEffect::InputWasLocked = false;

	// Nothing while off.
	ChronoScreenEffect::Status = 0;
	ChronoScreenEffect::Duration = 5;
	ChronoScreenEffect::Update();
	Check("update: nothing while off", snap->Unlocks == 0 && ChronoScreenEffect::Duration == 5);

	// Phase 1: the twist, then phase 2 for 45 frames.
	ChronoScreenEffect::Status = 1;
	ChronoScreenEffect::Duration = 2;
	ChronoScreenEffect::Update();
	// Forward: FullDuration - Duration = 1 step of the twist.
	Check("update 1: twisted forward, a frame less", snap->Unlocks == 1 && composite.Unlocks == 1
		&& ChronoScreenEffect::TwistSpeed == step && ChronoScreenEffect::TwistAngle == step
		&& ChronoScreenEffect::Duration == 1 && ChronoScreenEffect::Status == 1);
	ChronoScreenEffect::Update();
	Check("update 1: then phase 2 for 45 frames", snap->Unlocks == 2 && ChronoScreenEffect::TwistSpeed == 2 * step
		&& ChronoScreenEffect::Status == 2 && ChronoScreenEffect::Duration == 45);

	// Phase 2: white (5-6-5 shifts: 0x1F | 0x3F << 5 | 0x1F << 11) over the
	// view; one frame before the end the game pauses.
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	ChronoScreenEffect::Duration = 2;
	ChronoScreenEffect::FullDuration = 30;
	world.Scenario.PauseCount = 0;
	int const redraws = MapClass::Instance.Redraws;
	ChronoScreenEffect::Update();
	Check("update 2: the view filled white", composite.Fills == 1 && composite.FillColor == 0xFFFFu
		&& composite.FillClip == &DSurface::ViewBounds && composite.FillArea == &DSurface::ViewBounds);
	Check("update 2: the game paused a frame before the end", world.Scenario.PauseCount == 1
		&& ChronoScreenEffect::Duration == 1 && ChronoScreenEffect::Status == 2 && renders == 0);
	ChronoScreenEffect::Update();
	Check("update 2: at the end the snapshot filled black and the view drawn into it", snap->Wholes == 1
		&& snap->WholeColor == 0 && renders == 1 && renderSaw);
	Check("update 2: the composite back, phase 3 for the full duration", DSurface::Composite == &composite
		&& !ChronoScreenEffect::DrawingSnapshot && ChronoScreenEffect::Status == 3 && ChronoScreenEffect::Duration == 30
		&& composite.Fills == 2 && snap->Unlocks == 2);
	Check("update 2: the sidebar redrawn, voices off again", MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 1)
		&& !VocClass::VoicesEnabled && world.Scenario.PauseCount == 1);

	// Phase 3: the twist back; at the end everything is undone.
	ChronoScreenEffect::Duration = 2;
	int const disabledNow = VoxClass::DisableCount;
	int const copies = composite.Copies;
	ChronoScreenEffect::Update();
	// Back: Duration (2) steps of the twist.
	Check("update 3: twisted back, a frame less", snap->Unlocks == 3 && ChronoScreenEffect::TwistSpeed == 2 * step
		&& ChronoScreenEffect::Duration == 1 && ChronoScreenEffect::Status == 3);
	int const deletedBefore = deleted;
	ChronoScreenEffect::Update();
	Check("update 3: the pause over, the input unlocked", world.Scenario.PauseCount == 0 && !world.Scenario.UserInputLocked);
	Check("update 3: the sound handle destroyed, voices on, the announcer enabled", ChronoScreenEffect::Sound.AudioIndex == nullptr
		&& VocClass::VoicesEnabled && VoxClass::DisableCount == (disabledNow > 0 ? disabledNow - 1 : 0));
	Check("update 3: the snapshot copied onto the composite surface and deleted", composite.Copies == copies + 1
		&& composite.Source == snap && !composite.First && composite.Second && deleted == deletedBefore + 1
		&& ChronoScreenEffect::Snapshot == nullptr);
	Check("update 3: off, the sidebar redrawn", ChronoScreenEffect::Status == 0
		&& MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 2));

	// Phase 3 ending without a snapshot, the input locked when it began:
	// no copy, the input stays locked.
	world.Scenario.UserInputLocked = true;
	ChronoScreenEffect::InputWasLocked = true;
	ChronoScreenEffect::Status = 3;
	ChronoScreenEffect::Duration = 1;
	ChronoScreenEffect::Update();
	Check("update 3 again: no snapshot, nothing copied, the input still locked", composite.Copies == copies + 1
		&& world.Scenario.UserInputLocked && ChronoScreenEffect::Status == 0);
	world.Scenario.UserInputLocked = false;

	ChronoScreenEffect::Status = 0;
	VoxClass::DisableCount = disabled;
	VocClass::VoicesEnabled = true;
	DSurface::Composite = nullptr;
	WWMouseClass::Instance = nullptr;
	InputManagerClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
