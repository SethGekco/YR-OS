// VERIFIES 0x560BF0
// VERIFIES 0x4A4830
// VERIFIES 0x7B8960
// VERIFIES 0x775B10
// VERIFIES 0x7759B0
// VERIFIES 0x6223C0
// The display mode switch (wave 15a): Game::ChangeVideoMode and the small
// callees converted with it (Wait_Blit, WWMouseClass::Calc_Confining_Rect,
// the dialog stack's top and the dialog below, OwnerDraw::FreeCacheSurface).
// DSurface::Create_Primary (0x4BA770) is real since wave 17a: the stage's
// DirectDraw object hands out the primary.
// Its unconverted callees are seams recorded by tests/w15a_videostage.h,
// which also stands in for the window calls; the converted ones (the
// shifts, TacticalClass::ViewBounds, ConvertClass::RepackAll, the frame's
// layout, TabClass::Activate, SidebarClass::InitGUI, MapClass::RedrawSidebar,
// the map's cursor) run for real. Expected values by hand from the
// disassembly; the repacked pixels by hand from RepackAll's formula (565 to
// 555: full red 0xF800 becomes 0x7C00, full green 0x07E0 0x03E0, full blue
// 0x001F stays).
#include "w15a_videostage.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "convert/palettefade.h"
#include "drawing/drawing.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "mix/mixfileclass.h"
#include "platform/ddrawpalette.h"
#include "platform/mouse.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W15aVideo;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// A surface whose deletion is counted.
struct CountedSurface : BSurface
{
	CountedSurface() : BSurface(4, 4) {}
	~CountedSurface() override { ++Deleted; }
	static inline int Deleted = 0;
};

bool Is(RectangleStruct const & r, int x, int y, int width, int height)
{
	return r.X == x && r.Y == y && r.Width == width && r.Height == height;
}

// The cursor shapes as a cached member of the mix files (MixFileClass's
// Retrieve finds them by the CRC of the name).
struct MouseShapes
{
	MouseShapes()
	{
		Saved = MixFileClass::CacheRoot;
		MixFileClass::CacheRoot = nullptr;
		CRCEngine crc;
		Node.Left = nullptr;
		Node.Right = nullptr;
		Node.ID = static_cast<int>(crc("MOUSE.SHA", 9));
		Node.Data = &Bytes;
		MixFileClass::CacheInsert(&Node, &MixFileClass::CacheRoot);
	}
	~MouseShapes() { MixFileClass::CacheRoot = Saved; }
	MixFileClass::CacheNode * Saved = nullptr;
	MixFileClass::CacheNode Node{};
	char Bytes[4] = {};
};

// The map's cursor state (DisplayClass, 0xABF2DD, 0xABF294, +0x5560): shown
// or not, the map's mouse shape, the cursor index; put back at the end.
inline SHPStruct MapShape{0, 30, 24, 1};

struct MapCursor
{
	MapCursor(bool shown, int index)
	{
		DisplayClass::CursorShown = shown;
		DisplayClass::MouseShape = &MapShape;
		DisplayClass::Instance.MouseCursorIndex = index;
	}
	~MapCursor()
	{
		DisplayClass::CursorShown = SavedShown;
		DisplayClass::MouseShape = SavedShape;
		DisplayClass::Instance.MouseCursorIndex = SavedIndex;
	}
	bool SavedShown = DisplayClass::CursorShown;
	SHPStruct * SavedShape = DisplayClass::MouseShape;
	int SavedIndex = DisplayClass::Instance.MouseCursorIndex;
};

// --- 0x4A4830 -------------------------------------------------------------
struct ScriptedSurface : FakeDDSurface
{
	ScriptedSurface() : FakeDDSurface(4, 4) {}
	int GetBltStatus(unsigned flags) override
	{
		LastStatusFlags = flags;
		int const answer = Next < Answers.size() ? Answers[Next] : Platform::DD_OK;
		++Next;
		return answer;
	}
	std::vector<int> Answers;
	std::size_t Next = 0;
};

void TestWaitBlit()
{
	Platform::IDirectDrawSurface * const saved = Platform::PaletteSurface;
	ScriptedSurface surface;
	Platform::PaletteSurface = &surface;
	// Still drawing (0x8876021C) and any other answer ask again.
	surface.Answers = {static_cast<int>(0x8876021Cu), 5, Platform::DD_OK, 7};
	Wait_Blit();
	Check("Wait_Blit: until DD_OK, blit done asked", surface.Next == 3 && surface.LastStatusFlags == 2);
	surface.Answers = {Platform::DDERR_SURFACELOST, Platform::DD_OK};
	surface.Next = 0;
	Wait_Blit();
	Check("Wait_Blit: a lost surface ends it", surface.Next == 1);
	Platform::PaletteSurface = nullptr;
	Wait_Blit();
	Check("Wait_Blit: no surface, nothing (modelling: no device)", true);
	Platform::PaletteSurface = saved;
}

// --- 0x7B8960 -------------------------------------------------------------
void TestConfiningRect()
{
	Stage stage;
	stage.ClientSize = Point2D{300, 200};
	stage.ScreenOrigin = Point2D{40, 30};
	CountingMouse mouse;
	mouse.ConfiningRect = RectangleStruct{9, 9, 9, 9};
	mouse.Calc_Confining_Rect();
	Check("Calc_Confining_Rect: the client area on the screen", Is(mouse.ConfiningRect, 40, 30, 300, 200));
	// GetClientRect fails (no handler): an empty client area at the origin
	// (FIX WWMouseConfiningRectUnset: the executable reads its stack).
	Platform::ClientRectHandler = nullptr;
	if constexpr (Fixes::Enabled) {
		mouse.Calc_Confining_Rect();
		Check("Calc_Confining_Rect: no client area, empty at the origin", Is(mouse.ConfiningRect, 40, 30, 0, 0));
	}
	CountingMouse::Deleted = 0;
}

// --- 0x775B10, 0x7759B0 ---------------------------------------------------
char WindowA, WindowB, WindowC, WindowX;

void SetStack(std::vector<void *> const & windows)
{
	UI::DialogCount = static_cast<int>(windows.size());
	for (std::size_t i = 0; i < windows.size(); ++i) {
		UI::DialogStack[i].Window = windows[i];
		UI::DialogStack[i].Value = static_cast<int>(i) + 10;
	}
	UI::TopDialog = windows.empty() ? nullptr : windows.back();
}

void TestDialogStack()
{
	SetStack({});
	Check("top: none", UI::GetTopDialog() == nullptr);
	Check("below: an empty stack", UI::GetDialogBelow(&WindowA) == nullptr);
	SetStack({&WindowA, &WindowB, &WindowC});
	Check("top: the last pushed", UI::GetTopDialog() == &WindowC);
	Check("below: C, B", UI::GetDialogBelow(&WindowC) == &WindowB);
	Check("below: B, A", UI::GetDialogBelow(&WindowB) == &WindowA);
	Check("below: the bottom, none", UI::GetDialogBelow(&WindowA) == nullptr);
	Check("below: not there, none", UI::GetDialogBelow(&WindowX) == nullptr);
	// From the top down: the upper of two entries answers.
	SetStack({&WindowB, &WindowA, &WindowC, &WindowA});
	Check("below: the upper entry first", UI::GetDialogBelow(&WindowA) == &WindowC);
	// Only the count bounds the search.
	UI::DialogCount = 2;
	Check("below: past the count unseen", UI::GetDialogBelow(&WindowC) == nullptr
		&& UI::GetDialogBelow(&WindowA) == &WindowB);
	SetStack({});
}

// --- 0x6223C0 -------------------------------------------------------------
using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
DialogDict::Node Nodes[3];
DialogDict::Node * Buckets[2];

unsigned HashWindow(void * const & window)
{
	return window == &WindowB ? 1u : 0u;
}

// Dialogs holds A and C (bucket 0, A first) and B (bucket 1).
void FillDialogs()
{
	DialogDict & dict = OwnerDraw::Dialogs;
	dict.Table = Buckets;
	dict.TableSize = 2;
	dict.TableBits = 1;
	dict.HashFunction = &HashWindow;
	Nodes[0].Key = &WindowA;
	Nodes[1].Key = &WindowB;
	Nodes[2].Key = &WindowC;
	Nodes[0].Next = &Nodes[2];
	Nodes[2].Next = nullptr;
	Nodes[1].Next = nullptr;
	Buckets[0] = &Nodes[0];
	Buckets[1] = &Nodes[1];
	dict.Count = 3;
}

void EmptyDialogs()
{
	DialogDict & dict = OwnerDraw::Dialogs;
	dict.Table = nullptr;
	dict.TableSize = 0;
	dict.TableBits = 0;
	dict.HashFunction = nullptr;
	dict.Count = 0;
}

void TestFreeCacheSurface()
{
	FillDialogs();
	CountedSurface::Deleted = 0;
	OwnerDraw::CacheSurfaceCount = 5;
	Nodes[2].Value.CacheSurface = new CountedSurface();
	Nodes[1].Value.CacheSurface = nullptr;
	OwnerDraw::FreeCacheSurface(&WindowC);
	Check("FreeCacheSurface: deleted, cleared, counted off", CountedSurface::Deleted == 1
		&& Nodes[2].Value.CacheSurface == nullptr && OwnerDraw::CacheSurfaceCount == 4);
	OwnerDraw::FreeCacheSurface(&WindowB);
	Check("FreeCacheSurface: none kept, nothing", CountedSurface::Deleted == 1 && OwnerDraw::CacheSurfaceCount == 4);
	OwnerDraw::FreeCacheSurface(&WindowX);
	Check("FreeCacheSurface: not a dialog, nothing", OwnerDraw::CacheSurfaceCount == 4);
	Nodes[0].Value.CacheSurface = new CountedSurface();
	OwnerDraw::Dialogs.Count = 0;
	OwnerDraw::FreeCacheSurface(&WindowA);
	Check("FreeCacheSurface: an empty dictionary is not searched", Nodes[0].Value.CacheSurface != nullptr
		&& OwnerDraw::CacheSurfaceCount == 4);
	OwnerDraw::Dialogs.Count = 3;
	OwnerDraw::FreeCacheSurface(&WindowA);
	Check("FreeCacheSurface: A's", Nodes[0].Value.CacheSurface == nullptr && OwnerDraw::CacheSurfaceCount == 3
		&& CountedSurface::Deleted == 2);
	EmptyDialogs();
}

// --- 0x560BF0 -------------------------------------------------------------
void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

// The five surfaces the switch deletes, and the primary, as counted ones.
void CountedSurfaces(bool primary)
{
	DSurface::Alternate = new CountedSurface();
	DSurface::Hidden = new CountedSurface();
	Game::TileSurface = new CountedSurface();
	DSurface::Sidebar = new CountedSurface();
	DSurface::Composite = new CountedSurface();
	if (primary) {
		DSurface::Primary = new CountedSurface();
	}
	CountedSurface::Deleted = 0;
}

void TestFullScreen()
{
	Stage stage;
	MouseShapes shapes;
	GameOptionsClass::Instance.SidebarMode = false;
	CountedSurfaces(true);
	CountingMouse::Deleted = 0;
	// A 16-bit convert with full red, green and blue in 565; the new
	// primary surface comes with 555.
	Set565();
	BytePalette palette;
	BSurface sixteen(1, 1);
	ConvertClass convert(palette, palette, &sixteen, 1, true);
	unsigned short * const pixels = static_cast<unsigned short *>(convert.FullColorData);
	pixels[0] = 0xF800;
	pixels[1] = 0x07E0;
	pixels[2] = 0x001F;
	// DSurface::Create_Primary (0x4BA770, real since wave 17a) takes the
	// new shifts from the primary's masks.
	stage.PrimaryMasks[0] = 0x7C00;
	stage.PrimaryMasks[1] = 0x03E0;
	stage.PrimaryMasks[2] = 0x001F;
	DisplayClass::Instance.MouseCursorLastIndex = 7;
	MapCursor cursor(false, 5);
	WWMouseClass * const old = WWMouseClass::Instance;
	Platform::Mouse_CursorDisplayCount = 0;

	bool const answer = Game::ChangeVideoMode(1024, 768);
	Check("full screen: true", answer);
	// The new mouse is a real WWMouseClass (its constructor, 0x7B8730, is
	// real since wave 15b): its shows are not in Order.
	// Set_Video_Mode and Set_View_Dimensions (0x4A42F0 and 0x4A8960) are
	// real since wave 15b: the mode is seen at SetDisplayMode, the view by
	// what it sets. The map layers' Init_IO comes last; since 0x4A8930 is
	// real (wave 17a) it is seen by its effect (LaidOut, below).
	Check("full screen: the order of the calls", Order == std::vector<std::string>{"hide", "mouse deleted",
		"SetDisplayMode", "SetWindowPos", "Create_Primary", "Allocate_Surfaces"});
	WWMouseClass * const made = WWMouseClass::Instance;
	Check("full screen: the old mouse deleted, a new one made", CountingMouse::Deleted == 1 && made != nullptr
		&& made != old && dynamic_cast<CountingMouse *>(made) == nullptr);
	// The window Set_Video_Mode is given is never read; the DirectDraw
	// object in place (the stage's) is used, so no cooperative level.
	Check("full screen: the mode, 16 bits, on the DirectDraw object", stage.ModeSets == 1
		&& stage.ModeObject == &stage.Surfaces && stage.ModeSize.X == 1024 && stage.ModeSize.Y == 768
		&& stage.ModeBits == 16 && Drawing::RenderBitsPerPixel == 16);
	Check("full screen: the window bounds", Is(DSurface::WindowBounds, 0, 0, 1024, 768));
	Check("full screen: six surfaces deleted", CountedSurface::Deleted == 6);
	Check("full screen: the window sized, not moved", stage.PosWindow == &WindowStandIn && stage.PosAfter == nullptr
		&& Is(stage.Pos, 0, 0, 1024, 768) && stage.PosFlags == 2);
	Check("full screen: the primary made again, no back buffer", stage.PrimariesMade == 1
		&& !stage.PrimaryChain && DSurface::Primary != nullptr);
	Check("full screen: the primary is the DirectDraw one, its format 5-5-5", DSurface::Primary != nullptr
		&& DSurface::Primary->Width == 8 && DSurface::Primary->Height == 8
		&& static_cast<DSurface *>(DSurface::Primary)->VideoSurfacePtr == stage.Surfaces.Primaries.back().get()
		&& Drawing::RedShiftLeft == 10 && Drawing::GreenShiftRight == 3 && Drawing::ColorMode == 0);
	// The battlefield: 1024 - 168 wide beside the sidebar (left 168), 768 -
	// 32 high.
	// Allocate_Surfaces (0x533FD0, converted in wave 15b) with the window
	// bounds as Hidden's size and the flag clear (Hidden after Sidebar).
	Check("full screen: the surfaces made", stage.Allocations == 1
		&& Is(stage.AllocHidden, 0, 0, 1024, 768) && Is(stage.AllocComposite, 0, 0, 856, 768)
		&& Is(stage.AllocTile, 0, 0, 856, 768) && Is(stage.AllocSidebar, 0, 0, 168, 768)
		&& DSurface::Hidden->Width == 1024 && DSurface::Alternate->Height == 768
		&& DSurface::Composite->Width == 856 && Game::TileSurface->Height == 768 && DSurface::Sidebar->Width == 168);
	Check("full screen: Temp is Hidden", DSurface::Temp == DSurface::Hidden && DSurface::Hidden != nullptr);
	Check("full screen: repacked from the old shifts", pixels[0] == 0x7C00 && pixels[1] == 0x03E0
		&& pixels[2] == 0x001F);
	// The client area (the stage's 640 x 480 at the origin) confines it.
	Check("full screen: a new mouse on the new primary in the game window", made != nullptr
		&& made->DrawSurface == DSurface::Primary && made->Window == &WindowStandIn
		&& Is(made->ConfiningRect, 0, 0, 640, 480) && WWMouseClass::ActiveMouse == made && !made->Captured);
	// The cursor shapes (frame 0, hot spot 0, 0) come first; the map's
	// cursor 0 given again (DisplayClass::SetCursor, 0x5BDA80: not shown
	// yet, so the mouse gets the map's shape at the cursor's frame);
	// UpdateCursor (0x5BDC80) after it finds it shown already.
	Check("full screen: the map's cursor reset", DisplayClass::Instance.MouseCursorLastIndex == 0
		&& DisplayClass::Instance.MouseCursorIndex == 0 && made != nullptr && made->Image == &MapShape
		&& made->ImageFrameIndex == DisplayClass::Cursors[0].Frame);
	// Made hidden once (RefCount -1, the system cursor's count down by
	// one); the first show brings both back to 0, the second finds it shown.
	Check("full screen: shown", made != nullptr && made->RefCount == 0 && Platform::Mouse_CursorDisplayCount == 0);
	ToolTip tip;
	Check("full screen: the view set on the map", Is(DSurface::ViewBounds, 168, 0, 856, 736)
		&& Is(W15aVideo::TacticalGadgetRect(), 168, 0, 856, 736) && stage.Tips.Find(500, &tip)
		&& Is(tip.Bounds, 168, 0, 856, 736));
	Check("full screen: the tab layer laid out", stage.LaidOut());
	// SidebarClass::InitGUI ran on the new sidebar surface: the background
	// gadget is its width.
	Check("full screen: the sidebar laid out on the new surface", SBGadgetClass::Instance.Width == 168);
	// The frame laid out for the new render size, 1024 x 768 (the mode
	// setter's): the same as laying it out for that size again.
	int const frameX = OwnerDraw::SideTopRect->X;
	int const frameY = OwnerDraw::SideTopRect->Y;
	OwnerDraw::RelayoutFrame(1024, 768);
	Check("full screen: the frame laid out for 1024 x 768", OwnerDraw::SideTopRect->X == frameX
		&& OwnerDraw::SideTopRect->Y == frameY);
	OwnerDraw::RelayoutFrame(640, 480);
	Check("full screen: (another size lays it out elsewhere)", OwnerDraw::SideTopRect->X != frameX
		|| OwnerDraw::SideTopRect->Y != frameY);
	Check("full screen: no dialogs, none updated", stage.Updated.empty());
	Set565();
}

void TestFullScreenFails()
{
	{
		Stage stage;
		MouseShapes shapes;
		// The map's cursor shown already, without a shape: the mouse gets
		// only the cursor shapes.
		MapCursor cursor(true, 5);
		DisplayClass::MouseShape = nullptr;
		stage.ModeAnswer = false;
		CountedSurfaces(true);
		RectangleStruct const bounds = DSurface::WindowBounds;
		bool const answer = Game::ChangeVideoMode(1280, 1024);
		Check("mode fails: false", !answer);
		Check("mode fails: the calls", Order == std::vector<std::string>{"hide", "mouse deleted", "SetDisplayMode",
			"Create_Primary"});
		Check("mode fails: only the primary deleted, made again", CountedSurface::Deleted == 1
			&& stage.PrimariesMade == 1 && DSurface::Primary != nullptr);
		Check("mode fails: the window and the other surfaces left", Is(DSurface::WindowBounds, bounds.X, bounds.Y,
			bounds.Width, bounds.Height) && stage.Allocations == 0 && DSurface::Composite != nullptr);
		WWMouseClass * const made = WWMouseClass::Instance;
		Check("mode fails: a new mouse with the cursor", made != nullptr && made != stage.Mouse
			&& made->DrawSurface == DSurface::Primary && made->Image == static_cast<void *>(shapes.Bytes)
			&& made->ImageFrameIndex == 0 && made->XY2.X == 0 && made->XY2.Y == 0 && made->RefCount == 0);
	}
	// (A mouse that cannot be made, the case of MakeMouse's guards, was
	// tested through the constructor's seam; the constructor is real since
	// wave 15b.)
}

void TestWindowed()
{
	Stage stage;
	DSurface::WindowedMode = true;
	stage.ClientSize = Point2D{1024, 600};
	stage.ScreenOrigin = Point2D{100, 50};
	static char menu;
	stage.Menu = &menu;
	CountedSurfaces(true);
	CountingMouse * const mouse = stage.Mouse;
	CountingMouse::Deleted = 0;
	// Three dialogs: A at the bottom, then B, then C on top. A and C keep
	// pictures.
	FillDialogs();
	Nodes[0].Value.CacheSurface = new CountedSurface();
	Nodes[1].Value.CacheSurface = nullptr;
	Nodes[2].Value.CacheSurface = new CountedSurface();
	OwnerDraw::CacheSurfaceCount = 2;
	SetStack({&WindowA, &WindowB, &WindowC});

	bool const answer = Game::ChangeVideoMode(1024, 600);
	Check("windowed: true", answer);
	Check("windowed: the order of the calls", Order == std::vector<std::string>{"hide", "GetWindowLong ex",
		"GetMenu", "GetWindowLong style", "AdjustWindowRectEx", "MoveWindow", "Allocate_Surfaces",
		"UpdateControlPosition", "UpdateControlPosition",
		"UpdateControlPosition", "show"});
	// The map layers' Init_IO (between Allocate_Surfaces and the dialogs)
	// is seen by its effect since 0x4A8930 is real (wave 17a).
	Check("windowed: the tab layer laid out", stage.LaidOut());
	Check("windowed: the bounds and the render size", Is(DSurface::WindowBounds, 0, 0, 1024, 600)
		&& Drawing::RenderWidth == 1024 && Drawing::RenderHeight == 600);
	Check("windowed: the mouse and the primary kept", CountingMouse::Deleted == 0 && WWMouseClass::Instance == mouse
		&& stage.ModeSets == 0 && stage.PrimariesMade == 0);
	// Five surfaces and the two dialog pictures.
	Check("windowed: the five surfaces and two pictures deleted", CountedSurface::Deleted == 7);
	Check("windowed: the frame for the client area", stage.AdjustedFrom.Left == 0 && stage.AdjustedFrom.Top == 0
		&& stage.AdjustedFrom.Right == 1024 && stage.AdjustedFrom.Bottom == 600 && stage.AdjustStyle == 0xCA0000
		&& stage.AdjustMenu == 1 && stage.AdjustExStyle == 0x40000);
	Check("windowed: moved to the origin, the frame's size, repainted", stage.MoveWindow == &WindowStandIn
		&& Is(stage.Moved, 0, 0, 1030, 625) && stage.MoveRepaint == 1);
	Check("windowed: the confining rectangle again", Is(mouse->ConfiningRect, 100, 50, 1024, 600));
	Check("windowed: hidden once, shown once", mouse->Hides == 1 && mouse->Shows == 1);
	Check("windowed: the dialogs from the top, laid out from 800 x 600", stage.Updated.size() == 3
		&& stage.Updated[0] == &WindowC && stage.Updated[1] == &WindowB && stage.Updated[2] == &WindowA
		&& stage.UpdatedSizes[0].Width == 800 && stage.UpdatedSizes[0].Height == 600
		&& stage.UpdatedSizes[2].Width == 800 && stage.UpdatedSizes[2].Height == 600);
	Check("windowed: each dialog moved to the origin at the new size, not repainted", stage.DialogMoves.size() == 3
		&& Is(stage.DialogMoves[0], 0, 0, 1024, 600) && Is(stage.DialogMoves[2], 0, 0, 1024, 600)
		&& stage.DialogRepaints == 0 && OwnerDraw::PositionedDialog == &WindowA
		&& stage.UpdateProcs[1] == &OwnerDraw::UpdateControlPositionProc);
	Check("windowed: the pictures freed", Nodes[0].Value.CacheSurface == nullptr
		&& Nodes[2].Value.CacheSurface == nullptr && OwnerDraw::CacheSurfaceCount == 0);
	SetStack({});
	EmptyDialogs();
	// Without a menu the frame has none.
	Order.clear();
	stage.Menu = nullptr;
	Game::ChangeVideoMode(1024, 600);
	Check("windowed: no menu", stage.AdjustMenu == 0);
}

} // namespace

int main()
{
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	TestWaitBlit();
	TestConfiningRect();
	TestDialogStack();
	TestFreeCacheSurface();
	TestFullScreen();
	TestFullScreenFails();
	TestWindowed();
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
