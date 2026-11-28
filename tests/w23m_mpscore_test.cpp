// Wave 23b (middle range): MPScore::Presentation (mpgamemode/mpscore.cpp),
// the closing score screen: its art, the frame drawn round the hidden
// surface and shown, the score dialog run, the frame again and the art
// let go. The dialog is staged by W23dStage (a network game's wait is
// only the message pump), the dialog's own procedure (0x5C9B10) is a
// pending handler, and the screen copy stops at GetClientRect, whose calls
// are counted. The frame (0x72EAD0, OwnerDraw::DrawScoreFrame, converted
// by the upper range) is real and is seen by its margins: at a render
// width of 1024 it fills the eight margins twice (its own and DrawFrame's)
// on the hidden surface, here a surface that records each fill and the
// bounds it was given; the frame counts as loaded, with no shapes.
// Expected values by hand from the disassembly.
// VERIFIES 0x5C9720
#include "w24u_b_standins.h" // the input manager the game always has (FIX UIFocusNoInputManager)
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "mpgamemode/mpscore.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::string Order;
std::vector<RectangleStruct> Frames;

// The hidden surface: each fill noted ('f') with the bounds it was given.
struct FillRecorder : Surface
{
	FillRecorder() : Surface(1024, 768) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectEx(RectangleStruct const &, RectangleStruct const & bounds, unsigned) override
	{
		Order += 'f';
		Frames.push_back(bounds);
		return true;
	}
};

int Client(void *, LTRBStruct *)
{
	Order += 'U';
	return 0; // no client area: the copy stops here
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.PlayerSideIndex = 1;
	FillRecorder hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Drawing::RenderWidth = 1024;
	Drawing::RenderHeight = 768;
	// The frame laid out and loaded, without shapes: only its margins draw.
	RectangleStruct rects[6] = {};
	OwnerDraw::MainScreenRect = &rects[0];
	OwnerDraw::SideTopRect = &rects[1];
	OwnerDraw::ButtonBackgroundRect = &rects[2];
	OwnerDraw::SmallButtonAnimRect = &rects[3];
	OwnerDraw::SideBottomRect = &rects[4];
	OwnerDraw::LowerScreenRect = &rects[5];
	OwnerDraw::FrameLoaded = true;
	SessionClass::Instance.GameMode = 3;
	Game::InMainLoop = true;
	// The art counts as loaded: nothing is read, and the end lets it go.
	OwnerDraw::EndScoreArtLoaded = true;

	Platform::ClientRectHandler = &Client;
	W23dStage::Install([](int round) {
		Order += 'D';
		if (round == 0) {
			*W23dStage::Answer_Of() = 1;
		}
	});

	MPScore::Presentation();

	std::string const frame(16, 'f'); // the eight margins, twice
	// The dialog's pumps: the lent input manager's (w24u_b_standins.h), two
	// when the dialog comes to the front (the first answers it) and two in
	// EndDialog.
	Check("order: frame, shown, the dialog, frame, shown", Order == frame + "UDDDD" + frame + "U");
	bool whole = Frames.size() == 32;
	for (RectangleStruct const & bounds : Frames) {
		whole = whole && bounds.X == 0 && bounds.Y == 0 && bounds.Width == 1024 && bounds.Height == 768;
	}
	Check("frame: on the hidden surface, the whole render size", whole);
	Check("dialog: 0x108 with the score procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x108 && W23dStage::Opened[0].Proc == &MPScore::Dialog_Procedure
		&& W23dStage::Destroyed.size() == 1);
	Check("art: let go", !OwnerDraw::EndScoreArtLoaded);

	W23dStage::Remove();
	Platform::ClientRectHandler = nullptr;
	DSurface::Hidden = savedHidden;
	OwnerDraw::FrameLoaded = false;
	OwnerDraw::MainScreenRect = OwnerDraw::SideTopRect = OwnerDraw::ButtonBackgroundRect = nullptr;
	OwnerDraw::SmallButtonAnimRect = OwnerDraw::SideBottomRect = OwnerDraw::LowerScreenRect = nullptr;
	ScenarioClass::Instance = nullptr;
	Game::InMainLoop = false;
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	if (failures == 0) {
		std::printf("w23m_mpscore: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
