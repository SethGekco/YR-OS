// The chronosphere's screen effect (wave 12a).
// VERIFIES 0x53B460 (ChronoScreenEffect::Start)
// VERIFIES 0x53B560 (ChronoScreenEffect::Update)
//
// Expected values by hand from the disassembly. GScreenClass::Render
// (0x4F4480, converted in wave 14a) runs for real: the tactical passes
// (0x6D3D10, converted in wave 19g) run on the stage of tests/w19g_view.h,
// whose notes (a redraw's fogged objects in pass 1, the laser draws of
// pass 2: the probe's line, 0x5509F0, real since wave 20a, which the
// snapshot tells the stage of) are recorded with the surface they were
// drawn on, and whose
// probe beam counts the rad beams' frames (RadBeam::DrawAll, 0x6591B0,
// real since wave 19b);
// pass 2 locks and unlocks the surface it draws on; the tab layer (0x6D0A20, converted in wave
// 15g) runs on the w15g_tabstage.h stage, whose radar seam, reached once a
// render, counts the renders. Its last step (the map
// object's slot 17, 0x4F45B0, converted in wave 14b) shows nothing while
// the snapshot is drawn: the window's client rectangle, which showing the
// screen asks first, is never asked. The DSurface constructor (0x4BA5A0) is converted
// (wave 13a): the snapshot is made through a fake DirectDraw object that
// keeps the surfaces' pixels. The twist (0x53BBA0,
// converted in wave 12b and verified in w12m_twist_test.cpp) is seen by
// the unlocks of the snapshot and the twist it works out (a snapshot no
// taller than the strip it leaves out draws no pixel). The audio,
// announcer, pause and input callees are converted; their effects are read
// (the input manager's DoSomething, 0x54F720, converted in wave 12b, runs
// the message pump 0x5D4D50, converted in wave 14b, twice; with a window
// each run peeks once through the reader 0x53E770, converted in wave 15a:
// its PeekMessageA, put in by tests/w15a_peek.h, counted).
#include "w10a_world.h"
#include "w15a_peek.h"
#include "w15g_tabstage.h"
#include "w19g_view.h"

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/ddraw.h"
#include "platform/windowops.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::string order;
int deleted = 0;
// How often the screen is shown (slot 17's first question, the window's
// client rectangle).
int ScreenShows = 0;

// A surface that notes the size questions and the copy it is asked for.
// (It tells the view stage of the lines it is asked to draw: the probe
// laser's, tests/w19g_view.h.)
struct Picture : W19gView::SeesLasers<Surface>
{
	Picture(int width, int height) : W19gView::SeesLasers<Surface>(width, height) {}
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

// A DirectDraw surface whose pixels are kept (16 bits, the pitch the
// width's, each pixel 0x5555 to start with); its releases are counted.
struct Video : Platform::IDirectDrawSurface
{
	Video(Platform::DDSurfaceDesc const & asked)
		: Width(asked.Width), Height(asked.Height), Caps(asked.Caps), Pixels(asked.Width * asked.Height, 0x5555)
	{
	}
	unsigned Release() override { return static_cast<unsigned>(++Releases); }
	int Blt(Platform::DDRect *, Platform::IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override
	{
		++Blts;
		return Platform::DD_OK;
	}
	int GetBltStatus(unsigned) override { return Platform::DD_OK; }
	int GetSurfaceDesc(Platform::DDSurfaceDesc * desc) override
	{
		Describe(*desc);
		return Platform::DD_OK;
	}
	int IsLost() override { return Platform::DD_OK; }
	int Lock(Platform::DDRect *, Platform::DDSurfaceDesc * desc, unsigned, void *) override
	{
		Describe(*desc);
		desc->Surface = Pixels.data();
		return Platform::DD_OK;
	}
	int Restore() override { return Platform::DD_OK; }
	int SetClipper(Platform::IDirectDrawClipper *) override { return Platform::DD_OK; }
	int Unlock(void *) override { return Platform::DD_OK; }
	void Describe(Platform::DDSurfaceDesc & desc) const
	{
		desc.Width = Width;
		desc.Height = Height;
		desc.Pitch = static_cast<int>(Width * 2);
		desc.PixelFormat.RGBBitCount = 16;
		desc.Caps = Caps;
	}
	unsigned Width;
	unsigned Height;
	unsigned Caps;
	std::vector<unsigned short> Pixels;
	int Releases = 0;
	int Blts = 0;
};

// The DirectDraw object: the descriptions it was asked for and the
// surfaces it made.
struct Draw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Asked.push_back(*desc);
		Made.push_back(new Video(*desc));
		*surface = Made.back();
		return Platform::DD_OK;
	}
	std::vector<Platform::DDSurfaceDesc> Asked;
	std::vector<Video *> Made;
};

} // namespace

int main()
{
	static World world;
	static Mouse mouse;
	static InputManagerClass input;
	WWMouseClass::Instance = &mouse;
	InputManagerClass::Instance = &input;
	// The message pump (0x5D4D50, converted in wave 14b) runs only with a
	// window; each run peeks once (0x53E770, converted in wave 15a: its
	// PeekMessageA through tests/w15a_peek.h, answered: no message), which
	// `inputs` counts (a removing read would count 100).
	int inputs = 0;
	void * const pumpWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	W15aPeek::Queue pump([&inputs](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		inputs += remove == 0 ? 1 : 100;
		return 0;
	});
	// The snapshot is a DSurface (0x4BA5A0, converted in wave 13a) made
	// through this DirectDraw object; with the focus flag its copy from
	// the composite surface (DSurface's slot 1, verified in
	// w13s_dsurface_test.cpp, and the software blit) is read in its
	// pixels.
	static Draw draw;
	Platform::DirectDraw = &draw;
	DSurface::IsFocused = true;
	Picture composite(300, 200);
	// A pattern with one 0 (the first pixel): a plain copy, not a
	// transparent one, writes it too.
	composite.Pixels.resize(300 * 200);
	for (std::size_t i = 0; i < composite.Pixels.size(); ++i) {
		composite.Pixels[i] = static_cast<unsigned short>(i * 7);
	}
	DSurface::Composite = &composite;

	// No duration: nothing.
	ChronoScreenEffect::Start(0);
	ChronoScreenEffect::Start(-5);
	Check("start: nothing for no duration", draw.Asked.empty() && ChronoScreenEffect::Status == 0 && order.empty()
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
	Check("start: a surface of the composite's size, height asked first, in system memory", draw.Asked.size() == 1
		&& draw.Asked[0].Size == 0x6C && draw.Asked[0].Flags == 7 && draw.Asked[0].Width == 300
		&& draw.Asked[0].Height == 200 && draw.Asked[0].Caps == Platform::DDSCAPS_SYSTEMMEMORY && order == "HW");
	auto * const snapshot = dynamic_cast<DSurface *>(ChronoScreenEffect::Snapshot);
	Check("start: the snapshot is that surface", snapshot != nullptr && snapshot->VideoSurfacePtr == draw.Made[0]);
	Check("start: it copies the composite surface, every pixel", draw.Made[0]->Pixels == composite.Pixels
		&& draw.Made[0]->Blts == 0);
	Check("start: the twist from 0", ChronoScreenEffect::TwistAngle == 0.0f && ChronoScreenEffect::TwistSpeed == 0.0f);
	Check("start: the durations and the status", ChronoScreenEffect::Duration == 77 && ChronoScreenEffect::FullDuration == 77
		&& ChronoScreenEffect::Status == 1 && ChronoScreenEffect::Active());
	Check("start: the sound handle made anew, its last word kept", ChronoScreenEffect::Sound.AudioIndex == &AudioIDXData::Instance
		&& ChronoScreenEffect::Sound.Event == nullptr && ChronoScreenEffect::Sound.Unused == 0x55);
	Check("start: voices off", !VocClass::VoicesEnabled);
	Check("start: the input lock remembered, the input locked", !ChronoScreenEffect::InputWasLocked
		&& world.Scenario.UserInputLocked && mouse.Hidden == 1 && inputs == 2);
	CheckIs("start: the announcer disabled", VoxClass::DisableCount, disabled + 1);

	// Started again while locked: remembered as locked; the old snapshot
	// deleted (its DirectDraw surface released), a new one made. (The
	// out-of-memory null the original copies into without a test, kept
	// as nothing copied, cannot happen here.)
	ChronoScreenEffect::Start(10);
	Check("start again: the snapshot deleted, another made", draw.Made[0]->Releases == 1 && draw.Asked.size() == 2
		&& dynamic_cast<DSurface *>(ChronoScreenEffect::Snapshot) != nullptr
		&& static_cast<DSurface *>(ChronoScreenEffect::Snapshot)->VideoSurfacePtr == draw.Made[1]
		&& ChronoScreenEffect::Duration == 10);
	Check("start again: the lock was on", ChronoScreenEffect::InputWasLocked);
	Platform::DirectDraw = nullptr;
	Game::hWnd = pumpWindow;
	DSurface::IsFocused = false;
	composite.Unlocks = 0;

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
	// The tactical passes' notes, each with the surface drawn on (Temp):
	// the snapshot, the tile surface (pass 1 draws the battlefield there)
	// or another.
	std::vector<std::string> notes;
	W19gView::Stage stage([&](std::string const & what) {
		notes.push_back(what + (DSurface::Temp == snap ? " snap" : DSurface::Temp == Game::TileSurface ? " tiles" : " other"));
	});
	bool tabSaw = false;
	// The tab layer (TabClass::Draw, converted in wave 15g) runs on the
	// w15g_tabstage.h stage; its radar seam, reached through the sidebar
	// layer (which draws with the sidebar surface as Temp), sees its `full`.
	W15gTabStage tab([&](bool full) {
		tabSaw = full && notes.size() == 1;
		++renders;
		renderSaw = DSurface::Composite == snap && DSurface::Temp == DSurface::Sidebar
			&& ChronoScreenEffect::Status == 0 && ChronoScreenEffect::DrawingSnapshot
			&& ChronoScreenEffect::SavedComposite == &composite && MapClass::Instance.RedrawBitfield == 0;
	});
	ScreenShows = 0;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) {
		++ScreenShows;
		return 0;
	};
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
	int const beamFrames = stage.BeamFrames();
	ChronoScreenEffect::Update();
	Check("update 2: the view filled white", composite.Fills == 1 && composite.FillColor == 0xFFFFu
		&& composite.FillClip == &DSurface::ViewBounds && composite.FillArea == &DSurface::ViewBounds);
	Check("update 2: the game paused a frame before the end", world.Scenario.PauseCount == 1
		&& ChronoScreenEffect::Duration == 1 && ChronoScreenEffect::Status == 2 && renders == 0);
	// The fogged objects are drawn (and noted) only with a game window
	// (FoggedObjectClass::DrawIn, real since wave 19a): one is lent for
	// the drawing update.
	void * const drawWindow = Game::hWnd;
	int drawWindowStandIn = 0;
	Game::hWnd = &drawWindowStandIn;
	ChronoScreenEffect::Update();
	Game::hWnd = drawWindow;
	Check("update 2: at the end the snapshot filled black and the view drawn into it", snap->Wholes == 1
		&& snap->WholeColor == 0 && renders == 1 && renderSaw && ScreenShows == 0);
	// A full redraw: pass 1 draws the whole view (its fogged objects on the
	// tile surface), the tab layer, then pass 2 on the snapshot: locked
	// for the pass, locked again and unlocked by the pixel effects (detail
	// level 2, a 16-bit surface), unlocked at the end: two unlocks more.
	Check("update 2: the three tactical passes and the tab layer drawn into the snapshot, a full redraw",
		notes == std::vector<std::string>{"fogged tiles", "lasers snap"} && tabSaw
		&& DSurface::Temp != snap);
	// The rad beams' frame once, after the lasers (the pass draws both on
	// the snapshot).
	Check("update 2: the rad beams drawn once, after the lasers", stage.BeamFrames() == beamFrames + 1
		&& stage.BeamFramesAtLasers() == beamFrames);
	Check("update 2: the composite back, phase 3 for the full duration", DSurface::Composite == &composite
		&& !ChronoScreenEffect::DrawingSnapshot && ChronoScreenEffect::Status == 3 && ChronoScreenEffect::Duration == 30
		&& composite.Fills == 2 && snap->Unlocks == 4);
	Check("update 2: the sidebar redrawn, voices off again", MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 1)
		&& !VocClass::VoicesEnabled && world.Scenario.PauseCount == 1);

	// Phase 3: the twist back; at the end everything is undone.
	ChronoScreenEffect::Duration = 2;
	int const disabledNow = VoxClass::DisableCount;
	int const copies = composite.Copies;
	ChronoScreenEffect::Update();
	// Back: Duration (2) steps of the twist.
	Check("update 3: twisted back, a frame less", snap->Unlocks == 5 && ChronoScreenEffect::TwistSpeed == 2 * step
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
	// the executable copies the null snapshot (a fault); only the fix
	// copies nothing (FIX ChronoUpdateNoSnapshot). The input stays locked.
	if constexpr (Fixes::Enabled) {
		world.Scenario.UserInputLocked = true;
		ChronoScreenEffect::InputWasLocked = true;
		ChronoScreenEffect::Status = 3;
		ChronoScreenEffect::Duration = 1;
		ChronoScreenEffect::Update();
		Check("update 3 again: no snapshot, nothing copied, the input still locked", composite.Copies == copies + 1
			&& world.Scenario.UserInputLocked && ChronoScreenEffect::Status == 0);
		world.Scenario.UserInputLocked = false;
	}

	ChronoScreenEffect::Status = 0;
	VoxClass::DisableCount = disabled;
	VocClass::VoicesEnabled = true;
	DSurface::Composite = nullptr;
	Platform::ClientRectHandler = nullptr;
	WWMouseClass::Instance = nullptr;
	InputManagerClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
