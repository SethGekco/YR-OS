// DisplayClass::Set_View_Dimensions (wave 15b, lower range): the
// battlefield's rectangle, the view's depth and alpha buffers made again,
// the sidebar laid out, the view's tooltip and the message list. Expected
// values by hand from the disassembly. The stage of
// tests/w15a_videostage.h gives a counting mouse, the game's tooltip
// manager and the shell frame's shapes the sidebar's layout reads.
// VERIFIES 0x4A8960
#include "w15a_videostage.h"

#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "messagelist/messagelistclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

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

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// A surface that counts its deletions.
struct CountedSurface : BSurface
{
	CountedSurface() : BSurface(4, 4) {}
	~CountedSurface() override { ++Deleted; }
	static inline int Deleted = 0;
};

void TestSetView()
{
	W15aVideo::Stage stage;
	// The sidebar's layout reads the player's side.
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	// The sidebar's surface the layout measures (the stage deletes it).
	DSurface::Sidebar = new BSurface(168, 400);
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	TacticalClass::Instance = &tactical;

	// Old buffers with surfaces of their own: released and freed.
	auto * oldDepth = new ZBuffer();
	oldDepth->Surface = new CountedSurface();
	auto * oldAlpha = new ABuffer();
	oldAlpha->Surface = new CountedSurface();
	ZBuffer::Instance = oldDepth;
	ABuffer::Instance = oldAlpha;
	W15aVideo::Order.clear();

	RectangleStruct view{10, 20, 64, 48};
	DisplayClass::Instance.Set_View_Dimensions(&view);
	Check("the battlefield's rectangle", Same(DSurface::ViewBounds, view));
	Check("the tactical view's rectangle", Same(TacticalClass::view_bound, view));
	Check("the mouse hidden, then shown", W15aVideo::Order.size() >= 2 && W15aVideo::Order[0] == "hide"
		&& W15aVideo::Order[1] == "show" && stage.Mouse->Hides == 1 && stage.Mouse->Shows == 1);
	Check("the old buffers' surfaces deleted", CountedSurface::Deleted == 2);
	ZBuffer * const depth = ZBuffer::Instance;
	ABuffer * const alpha = ABuffer::Instance;
	Check("a new depth buffer of the view's size", depth != nullptr && depth->Width == 64 && depth->Height == 48
		&& depth->Unknown24 == 0x8000 && depth->Surface != nullptr && depth->Surface->GetWidth() == 64
		&& depth->Surface->GetHeight() == 48);
	Check("a new alpha buffer of the view's size", alpha != nullptr && alpha->Width == 64 && alpha->Height == 48
		&& alpha->MaxValue == 0x8000 && alpha->Surface != nullptr);
	Check("the battlefield gadget's rectangle (0x8A0704)", Same(W15aVideo::TacticalGadgetRect(), view));
	ToolTip tip;
	Check("the view's tip 500", stage.Tips.Find(500, &tip) && Same(tip.Bounds, view) && tip.Text == nullptr
		&& !tip.Unknown_18);
	MessageListClass const & messages = MessageListClass::Instance;
	Check("the message list at the view's top left", messages.MessagePos.X == 13 && messages.MessagePos.Y == 20
		&& messages.MaxMessageCount == 6 && messages.MaxCharacters == 0x62 && messages.OverflowStart == 0x14
		&& messages.OverflowEnd == 0x61 && !messages.EnableOverflow && messages.AdjustEdit
		&& messages.EditPos.X == 13 && messages.EditPos.Y == 20); // the overflow end 98 pulled inside the line
	Check("the message list's width: SetWidth's, 64 - 8", messages.Width == 56);

	// Again with a tip 500 of another rectangle: it is replaced.
	ToolTip other;
	other.GadgetID = 500;
	other.Bounds = RectangleStruct{1, 2, 3, 4};
	stage.Tips.Remove(500);
	stage.Tips.Add(other);
	RectangleStruct wider{0, 0, 96, 40};
	DisplayClass::Instance.Set_View_Dimensions(&wider);
	Check("again: tip 500 over the new rectangle", stage.Tips.Find(500, &tip) && Same(tip.Bounds, wider));
	Check("again: the buffers made anew at the new size", ZBuffer::Instance->Width == 96 && ZBuffer::Instance->Height == 40
		&& ABuffer::Instance->Width == 96 && ABuffer::Instance->Height == 40);

	// Without a tactical view: no buffers, no mouse; the rest the same.
	TacticalClass::Instance = nullptr;
	ZBuffer * const keptDepth = ZBuffer::Instance;
	ABuffer * const keptAlpha = ABuffer::Instance;
	W15aVideo::Order.clear();
	RectangleStruct small{4, 6, 40, 30};
	DisplayClass::Instance.Set_View_Dimensions(&small);
	Check("no tactical view: the rectangle", Same(DSurface::ViewBounds, small) && Same(W15aVideo::TacticalGadgetRect(), small));
	Check("no tactical view: the buffers kept, the mouse untouched", ZBuffer::Instance == keptDepth
		&& ABuffer::Instance == keptAlpha && stage.Mouse->Hides == 2 && stage.Mouse->Shows == 2);
	Check("no tactical view: the tip and the message list", stage.Tips.Find(500, &tip) && Same(tip.Bounds, small)
		&& messages.MessagePos.X == 7 && messages.MessagePos.Y == 6 && messages.Width == 32);

	ZBuffer::Instance->ReleaseSurface();
	delete ZBuffer::Instance;
	ABuffer::Instance->ReleaseSurface();
	delete ABuffer::Instance;
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	TacticalClass::view_bound = savedBound;
	DSurface::ViewBounds = savedView;
	TacticalClass::Instance = savedTactical;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	TestSetView();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
