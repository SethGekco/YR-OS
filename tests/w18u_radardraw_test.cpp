// RadarClass::Draw (wave 18b): the radar's top piece and buttons, its
// opening and closing animation and the redrawn rectangle. Expected values
// by hand from the disassembly. The shapes are ShapeSpy sprites drawn on
// the spied screen as the sidebar surface (each call one run: its shape,
// frame, pixel and palette); the four buttons are watched through gadgets
// on their SendTo (ControlClass::Draw draws that first; with no shape of
// their own the buttons draw nothing more). The picture (DrawPicture,
// verified in wave 18g) runs on an empty radar surface (0 x 0: the
// executable asks the surface unchecked, a fault without one, see
// RadarPictureNoSurface), so it draws nothing, on a lent tactical view and
// an empty cell array. The radar's
// sound handle is idle: EndLooping only forgets its event type.
// VERIFIES 0x653100
#include "w12u_shapespy.h"

#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "runtime/systemtimer.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/gadgetclass.h"
#include "ui/ownerdraw.h"
#include "ui/shapebuttonclass.h"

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

std::string order;

struct Watcher : GadgetClass
{
	explicit Watcher(char name) : Name(name) {}
	bool Draw(bool) override
	{
		order += Name;
		return false;
	}
	char Name;
};

bool RectIs(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// A stand-in event type for the sound handle (only compared).
alignas(8) unsigned char LoopingType[8] = {};
AudioEventClassTag * const Looping = reinterpret_cast<AudioEventClassTag *>(LoopingType);

} // namespace

int main()
{
	RadarClass & radar = RadarClass::Instance;
	ShapeSpy::Spy spy;
	ShapeSpy::Palette sidePal;
	ShapeSpy::Palette radarPal;
	ShapeSpy::Sprite top(10, 10, 1);
	ShapeSpy::Sprite anim(10, 10, 0x21);
	spy.Watch(top);
	spy.Watch(anim);
	DSurface::Sidebar = &spy.Screen;
	FileSystem::SIDEBAR_PAL = sidePal.Get();
	OwnerDraw::RadarConvert = radarPal.Get();
	OwnerDraw::SideTopPieceShape = top.Get();
	RadarClass::AnimationShape = anim.Get();

	Watcher diplomacy('D');
	Watcher options('O');
	Watcher repair('R');
	Watcher sell('S');
	InitialValues::g_b04978.SendTo = &diplomacy;
	InitialValues::g_b04910.SendTo = &options;
	InitialValues::SidebarClass_ToggleRepairButton.SendTo = &repair;
	InitialValues::g_b07df8.SendTo = &sell;

	TacticalClass view{};
	TacticalClass::Instance = &view;
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	BSurface picture(0, 0);
	radar.unknown_121C = &picture;

	radar.unknown_11E4 = 4;
	radar.unknown_11E8 = 6;
	radar.unknown_11EC = 20;
	Unsorted::ArmageddonMode = false;

	// 1. Armageddon mode: both flags cleared, nothing drawn.
	radar.unknown_bool_14DA = true;
	radar.unknown_bool_14D9 = true;
	Unsorted::ArmageddonMode = true;
	radar.Draw(true);
	Check("armageddon: the flags cleared", !radar.unknown_bool_14DA && !radar.unknown_bool_14D9);
	Check("armageddon: nothing drawn", order.empty() && spy.Count() == 0);
	Unsorted::ArmageddonMode = false;

	// 2. On in mode 4 with nothing asked: nothing drawn.
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 4;
	radar.Draw(false);
	Check("idle: nothing", order.empty() && spy.Count() == 0 && !radar.unknown_bool_14D9 && !radar.unknown_bool_14DA);

	// 3. A full draw: the top piece (frame 0 at (4, 6), the sidebar's
	// palette), the diplomacy and options buttons; at the end the repair
	// and sell buttons and the full flag cleared. Mode 4 leaves the
	// request set.
	radar.Draw(true);
	std::vector<ShapeSpy::Drawn> drawn = spy.Draws();
	Check("full: the top piece", drawn.size() == 1 && drawn[0].Shape == top.Get() && drawn[0].Frame == 0
		&& drawn[0].Pixel.X == 4 && drawn[0].Pixel.Y == 6 && drawn[0].Convert == sidePal.Get());
	Check("full: the buttons in order", order == "DORS");
	Check("full: the flags", !radar.unknown_bool_14DA && radar.unknown_bool_14D9);

	// 4. The request alone: the top piece and the radar's two buttons only.
	spy.Clear();
	order.clear();
	radar.Draw(false);
	Check("request: the top piece and two buttons", spy.Count() == 1 && order == "DO");

	// 5. A drawn button joins the redrawn rectangle and marks the strip.
	// {10, 20, 5, 5} with the diplomacy button {0, 30, 8, 4}: {0, 20, 15,
	// 15} (the +1 below); an empty one takes the options button {50, 60, 7,
	// 9} as it is; both: {0, 20, 15, 15} then {0, 20, 58, 50} (+1 right
	// and below).
	spy.Clear();
	order.clear();
	radar.unknown_bool_14D9 = false;
	RadarClass::DiplomacyButtonPlace = Point2D{0, 30};
	RadarClass::DiplomacyButtonSize = Point2D{8, 4};
	RadarClass::OptionsButtonPlace = Point2D{50, 60};
	RadarClass::OptionsButtonSize = Point2D{7, 9};
	InitialValues::g_b04978.IsDrawn = true;
	radar.unknown_rect_120C = RectangleStruct{10, 20, 5, 5};
	SidebarClass::ActiveStripChanged = false;
	radar.Draw(false);
	Check("drawn: the diplomacy button joined", RectIs(radar.unknown_rect_120C, 0, 20, 15, 15)
		&& SidebarClass::ActiveStripChanged);
	InitialValues::g_b04978.IsDrawn = false;
	InitialValues::g_b04910.IsDrawn = true;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	SidebarClass::ActiveStripChanged = false;
	radar.Draw(false);
	Check("drawn: the options button taken", RectIs(radar.unknown_rect_120C, 50, 60, 7, 9)
		&& SidebarClass::ActiveStripChanged);
	InitialValues::g_b04978.IsDrawn = true;
	radar.unknown_rect_120C = RectangleStruct{10, 20, 5, 5};
	radar.Draw(false);
	Check("drawn: both joined", RectIs(radar.unknown_rect_120C, 0, 20, 58, 50));
	InitialValues::g_b04978.IsDrawn = false;
	InitialValues::g_b04910.IsDrawn = false;
	SidebarClass::ActiveStripChanged = false;
	Check("drawn: nothing drawn for it", order.empty() && spy.Count() == 0);

	// 6. Opening (14AC 3), the timer out: a step to frame 6, the timer
	// restarted for 4 ticks now; the frame drawn at (4, 20) with the
	// radar's palette and the radar's rectangle {4, 20, 168, 0x6E} the
	// redrawn one.
	radar.unknown_14AC = 3;
	radar.unknown_14FC = 5;
	radar.unknown_timer_1500.StartTime = -1;
	radar.unknown_timer_1500.TimeLeft = 0;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	radar.unknown_14C0.EventType = Looping;
	int const before = static_cast<int>(SystemTimer::GetTime());
	radar.Draw(false);
	int const after = static_cast<int>(SystemTimer::GetTime());
	drawn = spy.Draws();
	Check("opening: a step", radar.unknown_14FC == 6 && radar.unknown_14AC == 3 && radar.unknown_14C0.EventType == Looping);
	Check("opening: the timer restarted", radar.unknown_timer_1500.TimeLeft == 4
		&& radar.unknown_timer_1500.StartTime >= before && radar.unknown_timer_1500.StartTime <= after);
	Check("opening: the frame drawn", drawn.size() == 1 && drawn[0].Shape == anim.Get() && drawn[0].Frame == 6
		&& drawn[0].Pixel.X == 4 && drawn[0].Pixel.Y == 20 && drawn[0].Convert == radarPal.Get());
	Check("opening: the redrawn rectangle", RectIs(radar.unknown_rect_120C, 4, 20, 168, 0x6E));
	Check("opening: no button", order.empty());

	// 7. The timer running: no step; nothing drawn without the request,
	// the same frame with it (and the top piece and buttons).
	spy.Clear();
	radar.unknown_timer_1500.StartTime = static_cast<int>(SystemTimer::GetTime());
	radar.unknown_timer_1500.TimeLeft = 100000;
	radar.Draw(false);
	Check("running: no step, nothing drawn", radar.unknown_14FC == 6 && spy.Count() == 0);
	radar.unknown_bool_14D9 = true;
	radar.Draw(false);
	drawn = spy.Draws();
	Check("running, asked: the top piece and the frame", drawn.size() == 2 && drawn[0].Shape == top.Get()
		&& drawn[1].Shape == anim.Get() && drawn[1].Frame == 6 && order == "DO");
	Check("running, asked: the request left set", radar.unknown_bool_14D9);
	radar.unknown_bool_14D9 = false;
	order.clear();

	// 8. The last opening step: on at frame 0x20, the sound's loop ended,
	// the full flag set (no frame drawn): the repair and sell buttons drawn
	// and the flag cleared at the end.
	spy.Clear();
	radar.unknown_14FC = 0x1F;
	radar.unknown_timer_1500.StartTime = -1;
	radar.unknown_timer_1500.TimeLeft = 0;
	radar.Draw(false);
	Check("opened: on at 0x20", radar.unknown_14AC == 1 && radar.unknown_14FC == 0x20 && radar.unknown_14C0.EventType == nullptr);
	Check("opened: the repair and sell buttons", order == "RS" && !radar.unknown_bool_14DA && spy.Count() == 0);
	order.clear();

	// 9. Closing (14AC 2): a step down draws its frame; at 0 the radar is
	// off, the loop ended, and frame 0 drawn.
	radar.unknown_14AC = 2;
	radar.unknown_14FC = 5;
	radar.unknown_timer_1500.StartTime = -1;
	radar.unknown_timer_1500.TimeLeft = 0;
	radar.unknown_14C0.EventType = Looping;
	radar.Draw(false);
	drawn = spy.Draws();
	Check("closing: a step down", radar.unknown_14FC == 4 && radar.unknown_14AC == 2 && drawn.size() == 1
		&& drawn[0].Frame == 4 && radar.unknown_14C0.EventType == Looping);
	spy.Clear();
	radar.unknown_14FC = 1;
	radar.unknown_timer_1500.StartTime = -1;
	radar.unknown_timer_1500.TimeLeft = 0;
	radar.Draw(false);
	drawn = spy.Draws();
	Check("closed: off at 0", radar.unknown_14AC == 0 && radar.unknown_14FC == 0 && radar.unknown_14C0.EventType == nullptr);
	Check("closed: frame 0 drawn", drawn.size() == 1 && drawn[0].Frame == 0 && order.empty());

	// 10. Off: the timer is not looked at; the frame drawn on request only,
	// and only inside the shape's frames.
	spy.Clear();
	radar.unknown_timer_1500.StartTime = -1;
	radar.unknown_timer_1500.TimeLeft = 0;
	radar.Draw(false);
	Check("off: nothing", spy.Count() == 0 && radar.unknown_timer_1500.StartTime == -1);
	radar.unknown_bool_14D9 = true;
	radar.Draw(false);
	drawn = spy.Draws();
	Check("off, asked: frame 0", drawn.size() == 2 && drawn[1].Shape == anim.Get() && drawn[1].Frame == 0);
	spy.Clear();
	radar.unknown_14FC = 0x21;
	radar.Draw(false);
	Check("off, past the frames: not drawn", spy.Count() == 1);
	spy.Clear();
	radar.unknown_14FC = -1;
	radar.Draw(false);
	Check("off, before the frames: not drawn", spy.Count() == 1);
	// Deliberate change: without the art no frame is drawn (the original
	// reads its frame count unchecked).
	spy.Clear();
	radar.unknown_14FC = 0;
	RadarClass::AnimationShape = nullptr;
	radar.Draw(false);
	Check("off, no art: no frame", spy.Count() == 1);
	RadarClass::AnimationShape = anim.Get();
	order.clear();

	// 11. On in a mode other than 1 to 4: once per request, frame 0 and the
	// radar's rectangle, the request cleared; mode 1 and 4 leave it set.
	spy.Clear();
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 0;
	radar.unknown_bool_14D9 = true;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	radar.Draw(false);
	drawn = spy.Draws();
	Check("mode 0: the top piece then frame 0", drawn.size() == 2 && drawn[0].Shape == top.Get()
		&& drawn[1].Shape == anim.Get() && drawn[1].Frame == 0 && drawn[1].Pixel.X == 4 && drawn[1].Pixel.Y == 20);
	Check("mode 0: the request cleared, the rectangle", !radar.unknown_bool_14D9
		&& RectIs(radar.unknown_rect_120C, 4, 20, 168, 0x6E));
	spy.Clear();
	radar.Draw(false);
	Check("mode 0: nothing more", spy.Count() == 0);
	radar.unknown_14B0 = 4;
	radar.unknown_bool_14D9 = true;
	radar.Draw(false);
	Check("mode 4: the request left set", radar.unknown_bool_14D9 && spy.Count() == 1);

	radar.unknown_14AC = 0;
	radar.unknown_14B0 = 0;
	radar.unknown_14FC = 0;
	radar.unknown_bool_14D9 = false;
	radar.unknown_bool_14DA = false;
	radar.unknown_rect_120C = RectangleStruct{};
	radar.unknown_14C0.EventType = nullptr;
	InitialValues::g_b04978.SendTo = nullptr;
	InitialValues::g_b04910.SendTo = nullptr;
	InitialValues::SidebarClass_ToggleRepairButton.SendTo = nullptr;
	InitialValues::g_b07df8.SendTo = nullptr;
	MapClass::Instance.Cells.Items = nullptr;
	radar.unknown_121C = nullptr;
	TacticalClass::Instance = nullptr;
	RadarClass::AnimationShape = nullptr;
	OwnerDraw::SideTopPieceShape = nullptr;
	OwnerDraw::RadarConvert = nullptr;
	FileSystem::SIDEBAR_PAL = nullptr;
	DSurface::Sidebar = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
