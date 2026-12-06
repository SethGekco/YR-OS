#pragma once

// What the tests of Game::ChangeVideoMode (0x560BF0, converted in wave 15a)
// and of its callers share (not a game function): the seams it calls
// recorded (each call noted in Order), the screen's globals saved and put
// back, the surfaces Allocate_Surfaces (0x533FD0, converted in wave 15b)
// makes seen through a recording DirectDraw object, the display mode
// Set_Video_Mode (0x4A42F0, converted in wave 15b) asks for recorded at
// the SetDisplayMode hook (platform/ddrawmode.h; noted "SetDisplayMode"),
// DisplayClass::Set_View_Dimensions (0x4A8960, converted in wave 15b) run
// for real (its globals saved and put back), the primary surface
// DSurface::Create_Primary (0x4BA770, converted in wave 17a) asks for
// handed out by the recording DirectDraw object (noted "Create_Primary"),
// the globals it sets saved and put back, the shell frame's
// shapes for its layout, a counting mouse, the game's tooltip manager the
// sidebar's layout gives its tips to, and the window calls recorded.

#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "platform/ddrawpalette.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "w13s_ddraw.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace W15aVideo {

// The battlefield gadget's rectangle (DisplayTacticalClass::Instance's X,
// Y, Width and Height: 0x8A0704), which Set_View_Dimensions sets.
inline RectangleStruct TacticalGadgetRect()
{
	GadgetClass const & gadget = DisplayTacticalClass::Instance;
	return RectangleStruct{gadget.X, gadget.Y, gadget.Width, gadget.Height};
}

inline void SetTacticalGadgetRect(RectangleStruct const & rect)
{
	GadgetClass & gadget = DisplayTacticalClass::Instance;
	gadget.X = rect.X;
	gadget.Y = rect.Y;
	gadget.Width = rect.Width;
	gadget.Height = rect.Height;
}

// What was asked, in order: the seams by name, the mouse's hides and
// shows, the window calls.
inline std::vector<std::string> Order;

// A mouse that counts its hides and shows, keeps the first and the last
// cursor it was given and counts its deletions.
struct CountingMouse : WWMouseClass
{
	~CountingMouse() override
	{
		++Deleted;
		Order.push_back("mouse deleted");
	}
	void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) override
	{
		if (CursorsSet == 0) {
			FirstHotSpot = *hotSpot;
			FirstImage = image;
			FirstFrame = frame;
		}
		++CursorsSet;
		LastHotSpot = *hotSpot;
		LastImage = image;
		LastFrame = frame;
	}
	void HideCursor() override
	{
		++Hides;
		Order.push_back("hide");
	}
	void ShowCursor() override
	{
		++Shows;
		Order.push_back("show");
	}
	int CursorsSet = 0;
	Point2D FirstHotSpot{-1, -1};
	SHPStruct * FirstImage = nullptr;
	int FirstFrame = -1;
	Point2D LastHotSpot{-1, -1};
	SHPStruct * LastImage = nullptr;
	int LastFrame = -1;
	int Hides = 0;
	int Shows = 0;
	static inline int Deleted = 0;
};

// The shell frame's shapes (the sizes of w12u_ownerdraw_test).
inline SHPStruct FrameAnim{0, 40, 20, 1};
inline SHPStruct FrameMap{0, 30, 25, 1};
inline SHPStruct FrameWarning{0, 168, 70, 1};
inline SHPStruct FrameMainSmall{0, 472, 448, 1};
inline SHPStruct FrameMainLarge{0, 632, 568, 1};
inline SHPStruct FrameTop{0, 168, 100, 1};
inline SHPStruct FrameBackground{0, 168, 50, 1};
inline SHPStruct FrameBottom{0, 168, 9, 1};
inline SHPStruct FrameLowerSmall{0, 470, 31, 1};
inline SHPStruct FrameLowerLarge{0, 630, 33, 1};

inline char WindowStandIn = 0;

// The DirectDraw object of the stage: each new DSurface asks it for a
// surface and gets none (as without DirectDraw: no pixels, the size kept),
// but the primary surface (DDSCAPS_PRIMARYSURFACE) is an 8 x 8 16-bit
// fake (tests/w13s_ddraw.h) with the stage's PrimaryMasks, kept here. The
// hardware can stretch and fill (DDCAPS_BLTSTRETCH, DDCAPS_BLTCOLORFILL);
// no clippers (the default: DDERR_UNSUPPORTED).
// Allocate_Surfaces (0x533FD0) makes, with the flag clear, Composite, the
// tile surface, Sidebar, Hidden (neither system nor video memory: caps 0)
// and last Alternate (system memory) of the same size as Hidden: that pair
// closes a call, and the call's sizes are read from the five asked.
struct SurfaceRecorder : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override;
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps *) override
	{
		driverCaps->Caps = 0x200 | 0x4000000;
		return Platform::DD_OK;
	}
	std::vector<Platform::DDSurfaceDesc> Asked;
	std::vector<std::unique_ptr<FakeDDSurface>> Primaries;
};

struct Stage
{
	template<class F>
	void On(unsigned address, F handler)
	{
		Guards.push_back(std::make_unique<Pending::Handler>(address, std::move(handler)));
	}

	static Stage *& Current()
	{
		static Stage * current = nullptr;
		return current;
	}

	// keepMouse: the mouse in place stays (and is not deleted at the end);
	// only for a windowed game, where the mode change keeps the mouse.
	explicit Stage(bool keepMouse = false)
		: KeepMouse(keepMouse)
	{
		Current() = this;
		Order.clear();
		SavedButtons = DisplayClass::Buttons;
		DisplayClass::Buttons = nullptr;
		SavedWindowed = DSurface::WindowedMode;
		SavedBounds = DSurface::WindowBounds;
		SavedRenderWidth = Drawing::RenderWidth;
		SavedRenderHeight = Drawing::RenderHeight;
		SavedPrimary = DSurface::Primary;
		SavedAlternate = DSurface::Alternate;
		SavedHidden = DSurface::Hidden;
		SavedSidebar = DSurface::Sidebar;
		SavedComposite = DSurface::Composite;
		SavedTemp = DSurface::Temp;
		SavedTile = Game::TileSurface;
		SavedMouse = WWMouseClass::Instance;
		SavedWindow = Game::hWnd;
		SavedSidebarActive = TabClass::Instance.IsSidebarActive;
		SavedTips = ToolTipManager::GameInstance;
		ToolTipManager::GameInstance = &Tips;
		SavedShapes[0] = OwnerDraw::SmallButtonAnimShape;
		SavedShapes[1] = OwnerDraw::MapButtonShape;
		SavedShapes[2] = OwnerDraw::WarningTemplateShape;
		SavedShapes[3] = OwnerDraw::MainScreenSmallShape;
		SavedShapes[4] = OwnerDraw::MainScreenLargeShape;
		SavedShapes[5] = OwnerDraw::SideTopShape;
		SavedShapes[6] = OwnerDraw::ButtonBackgroundShape;
		SavedShapes[7] = OwnerDraw::SideBottomShape;
		SavedShapes[8] = OwnerDraw::LowerScreenSmallShape;
		SavedShapes[9] = OwnerDraw::LowerScreenLargeShape;
		SavedClientRect = Platform::ClientRectHandler;
		SavedClientToScreen = Platform::ClientToScreenHandler;
		SavedWindowPos = Platform::WindowPosHandler;
		SavedWindowLong = Platform::WindowLongHandler;
		SavedMenu = Platform::MenuHandler;
		SavedAdjust = Platform::AdjustWindowRectHandler;
		SavedMove = Platform::MoveWindowHandler;
		SavedEnumChildren = Platform::EnumChildWindowsHandler;
		SavedDirectDraw = Platform::DirectDraw;
		Platform::DirectDraw = &Surfaces;
		SavedSetDisplayMode = Platform::SetDisplayMode;
		SavedBits = Drawing::RenderBitsPerPixel;
		SavedSoftwareFills = DSurface::AllowSoftwareBlitFills;
		SavedOverlapped = Drawing::OverlappedBlitsWork;
		SavedStretch = Game::CanStretchBlit;
		SavedPaletteSurface = Platform::PaletteSurface;
		SavedClipper = Platform::Clipper;
		Platform::Clipper = nullptr;
		SavedFormat = Platform::PrimaryPixelFormat;
		SavedColorMode = Drawing::ColorMode;
		SavedMasks[0] = Drawing::HalfbrightMask;
		SavedMasks[1] = Drawing::QuarterbrightMask;
		SavedMasks[2] = Drawing::EighthbrightMask;
		SavedViewBounds = DSurface::ViewBounds;
		SavedViewCopy = TacticalGadgetRect();

		DSurface::WindowedMode = false;
		DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
		Drawing::RenderWidth = 800;
		Drawing::RenderHeight = 600;
		DSurface::Primary = nullptr;
		DSurface::Alternate = nullptr;
		DSurface::Hidden = nullptr;
		DSurface::Sidebar = nullptr;
		DSurface::Composite = nullptr;
		DSurface::Temp = nullptr;
		Game::TileSurface = nullptr;
		if (!KeepMouse) {
			Mouse = new CountingMouse();
			WWMouseClass::Instance = Mouse;
		}
		Game::hWnd = &WindowStandIn;
		// Shown already: TabClass::Activate(1) changes nothing.
		TabClass::Instance.IsSidebarActive = true;
		Frame();

		// The window: a client area of ClientSize at ScreenOrigin; the
		// styles answered by index; AdjustWindowRectEx grows the rectangle
		// by a 3-pixel border and a 22-pixel caption.
		Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
			Stage & stage = *Current();
			*rect = LTRBStruct{0, 0, stage.ClientSize.X, stage.ClientSize.Y};
			return 1;
		};
		Platform::ClientToScreenHandler = [](void *, Point2D * point) {
			Stage & stage = *Current();
			point->X += stage.ScreenOrigin.X;
			point->Y += stage.ScreenOrigin.Y;
			return 1;
		};
		Platform::WindowPosHandler = [](void * window, void * after, int x, int y, int width, int height, unsigned flags) {
			Stage & stage = *Current();
			Order.push_back("SetWindowPos");
			stage.PosWindow = window;
			stage.PosAfter = after;
			stage.Pos = RectangleStruct{x, y, width, height};
			stage.PosFlags = flags;
			return 1;
		};
		Platform::WindowLongHandler = [](void *, int index) -> std::intptr_t {
			Order.push_back(index == -20 ? "GetWindowLong ex" : "GetWindowLong style");
			return index == -20 ? 0x40000 : 0xCA0000;
		};
		Platform::MenuHandler = [](void *) -> void * {
			Order.push_back("GetMenu");
			return Current()->Menu;
		};
		Platform::AdjustWindowRectHandler = [](LTRBStruct * rect, unsigned style, int menu, unsigned exStyle) {
			Stage & stage = *Current();
			Order.push_back("AdjustWindowRectEx");
			stage.AdjustedFrom = *rect;
			stage.AdjustStyle = style;
			stage.AdjustMenu = menu;
			stage.AdjustExStyle = exStyle;
			rect->Left -= 3;
			rect->Top -= 22;
			rect->Right += 3;
			rect->Bottom += 3;
			return 1;
		};
		Platform::MoveWindowHandler = [](void * window, int x, int y, int width, int height, int repaint) {
			Stage & stage = *Current();
			if (window != Game::hWnd) { // a dialog (UpdateControlPosition)
				stage.DialogMoves.push_back(RectangleStruct{x, y, width, height});
				stage.DialogRepaints += repaint;
				return 1;
			}
			Order.push_back("MoveWindow");
			stage.MoveWindow = window;
			stage.Moved = RectangleStruct{x, y, width, height};
			stage.MoveRepaint = repaint;
			return 1;
		};

		// (0x4A42F0, Set_Video_Mode, had a handler here; real since wave
		// 15b: the mode it asks for is recorded at the hook, answered
		// DD_OK, or SURFACELOST without ModeAnswer.)
		Platform::SetDisplayMode = [](Platform::IDirectDraw * object, int width, int height, int bits) {
			Stage & stage = *Current();
			Order.push_back("SetDisplayMode");
			++stage.ModeSets;
			stage.ModeObject = object;
			stage.ModeSize = Point2D{width, height};
			stage.ModeBits = bits;
			return stage.ModeAnswer ? Platform::DD_OK : Platform::DDERR_SURFACELOST;
		};
		// (0x4BA770, DSurface::Create_Primary, had a handler here; real
		// since wave 17a: the primary it asks for is seen at CreateSurface.)
		// (0x7B8730, the WWMouseClass constructor, had a handler here; real
		// since wave 15b: a new mouse is a real WWMouseClass.)
		// (0x4A8960, DisplayClass::Set_View_Dimensions, had a handler
		// here; real since wave 15b.)
		// (0x6D03A0, TabClass::Init_IO, had a handler here; real since
		// wave 16a. Its sidebar layer's part, 0x6A5310, and the radar
		// layer's, 0x653010, are real since wave 16b, the display layer's,
		// 0x4A8930, since wave 17a: LaidOut() sees its effect, the
		// battlefield's gadget made the button list. The command bar's art
		// is not loaded, so TabClass's own part stops there.)
		// (0x60C4A0, OwnerDraw::UpdateControlPosition, had a handler
		// here; real since wave 16a: each dialog is moved (MoveWindow,
		// above, kept apart from the game window's) and its children
		// enumerated, recorded here; no children, so its callback
		// (0x60C0C0, real since wave 17a) is not reached.)
		Platform::EnumChildWindowsHandler = [](void * window, Platform::EnumChildProc proc, std::intptr_t param) {
			Stage & stage = *Current();
			Order.push_back("UpdateControlPosition");
			stage.Updated.push_back(window);
			stage.UpdatedSizes.push_back(*reinterpret_cast<OwnerDrawLayoutSize *>(param));
			stage.UpdateProcs.push_back(proc);
			return 1;
		};
	}

	// The shell frame's shapes put in place (again after
	// OwnerDraw::UnloadFrame let them go).
	static void Frame()
	{
		OwnerDraw::SmallButtonAnimShape = &FrameAnim;
		OwnerDraw::MapButtonShape = &FrameMap;
		OwnerDraw::WarningTemplateShape = &FrameWarning;
		OwnerDraw::MainScreenSmallShape = &FrameMainSmall;
		OwnerDraw::MainScreenLargeShape = &FrameMainLarge;
		OwnerDraw::SideTopShape = &FrameTop;
		OwnerDraw::ButtonBackgroundShape = &FrameBackground;
		OwnerDraw::SideBottomShape = &FrameBottom;
		OwnerDraw::LowerScreenSmallShape = &FrameLowerSmall;
		OwnerDraw::LowerScreenLargeShape = &FrameLowerLarge;
	}

	~Stage()
	{
		Guards.clear();
		DisplayTacticalClass::Instance.LinkClass::Zap();
		DisplayClass::Buttons = SavedButtons;
		if (DSurface::Temp != DSurface::Hidden) {
			delete DSurface::Temp;
		}
		delete DSurface::Primary;
		delete DSurface::Alternate;
		delete DSurface::Hidden;
		delete DSurface::Sidebar;
		delete DSurface::Composite;
		delete Game::TileSurface;
		if (!KeepMouse) {
			delete WWMouseClass::Instance;
		}
		DSurface::WindowedMode = SavedWindowed;
		DSurface::WindowBounds = SavedBounds;
		Drawing::RenderWidth = SavedRenderWidth;
		Drawing::RenderHeight = SavedRenderHeight;
		DSurface::Primary = SavedPrimary;
		DSurface::Alternate = SavedAlternate;
		DSurface::Hidden = SavedHidden;
		DSurface::Sidebar = SavedSidebar;
		DSurface::Composite = SavedComposite;
		DSurface::Temp = SavedTemp;
		Game::TileSurface = SavedTile;
		WWMouseClass::Instance = SavedMouse;
		Game::hWnd = SavedWindow;
		TabClass::Instance.IsSidebarActive = SavedSidebarActive;
		ToolTipManager::GameInstance = SavedTips;
		OwnerDraw::SmallButtonAnimShape = SavedShapes[0];
		OwnerDraw::MapButtonShape = SavedShapes[1];
		OwnerDraw::WarningTemplateShape = SavedShapes[2];
		OwnerDraw::MainScreenSmallShape = SavedShapes[3];
		OwnerDraw::MainScreenLargeShape = SavedShapes[4];
		OwnerDraw::SideTopShape = SavedShapes[5];
		OwnerDraw::ButtonBackgroundShape = SavedShapes[6];
		OwnerDraw::SideBottomShape = SavedShapes[7];
		OwnerDraw::LowerScreenSmallShape = SavedShapes[8];
		OwnerDraw::LowerScreenLargeShape = SavedShapes[9];
		Platform::ClientRectHandler = SavedClientRect;
		Platform::ClientToScreenHandler = SavedClientToScreen;
		Platform::WindowPosHandler = SavedWindowPos;
		Platform::WindowLongHandler = SavedWindowLong;
		Platform::MenuHandler = SavedMenu;
		Platform::AdjustWindowRectHandler = SavedAdjust;
		Platform::MoveWindowHandler = SavedMove;
		Platform::EnumChildWindowsHandler = SavedEnumChildren;
		Platform::DirectDraw = SavedDirectDraw;
		Platform::SetDisplayMode = SavedSetDisplayMode;
		Drawing::RenderBitsPerPixel = SavedBits;
		DSurface::AllowSoftwareBlitFills = SavedSoftwareFills;
		Drawing::OverlappedBlitsWork = SavedOverlapped;
		Game::CanStretchBlit = SavedStretch;
		Platform::PaletteSurface = SavedPaletteSurface;
		Platform::Clipper = SavedClipper;
		Platform::PrimaryPixelFormat = SavedFormat;
		Drawing::ColorMode = SavedColorMode;
		Drawing::HalfbrightMask = SavedMasks[0];
		Drawing::QuarterbrightMask = SavedMasks[1];
		Drawing::EighthbrightMask = SavedMasks[2];
		DSurface::ViewBounds = SavedViewBounds;
		SetTacticalGadgetRect(SavedViewCopy);
		Current() = nullptr;
	}

	bool KeepMouse = false;
	// The red, green and blue masks of the primary surfaces handed out
	// (5-6-5 unless a test changes them).
	unsigned PrimaryMasks[3] = {0xF800, 0x07E0, 0x001F};
	// The last of each (the mouse: the stage's own).
	CountingMouse * Mouse = nullptr;
	bool ModeAnswer = true;
	Point2D ClientSize{640, 480};
	Point2D ScreenOrigin{0, 0};
	void * Menu = nullptr;
	int ModeSets = 0;
	Platform::IDirectDraw * ModeObject = nullptr;
	Point2D ModeSize{};
	int ModeBits = 0;
	int PrimariesMade = 0;
	// Whether the last primary asked for was a flipping chain.
	bool PrimaryChain = true;
	// Allocate_Surfaces' calls, seen through Surfaces, and the sizes of the
	// last.
	SurfaceRecorder Surfaces;
	Platform::IDirectDraw * SavedDirectDraw = nullptr;
	int (*SavedSetDisplayMode)(Platform::IDirectDraw *, int, int, int) = nullptr;
	int SavedBits = 0;
	bool SavedSoftwareFills = false;
	bool SavedOverlapped = false;
	bool SavedStretch = false;
	Platform::IDirectDrawSurface * SavedPaletteSurface = nullptr;
	Platform::IDirectDrawClipper * SavedClipper = nullptr;
	Platform::DDPixelFormat SavedFormat;
	int SavedColorMode = -1;
	unsigned short SavedMasks[3] = {};
	RectangleStruct SavedViewBounds{};
	RectangleStruct SavedViewCopy{};
	int Allocations = 0;
	RectangleStruct AllocHidden{}, AllocComposite{}, AllocTile{}, AllocSidebar{};
	// Whether the map layers' Init_IO ran (the display layer's part,
	// 0x4A8930, makes the battlefield's gadget the button list, which the
	// stage empties first).
	bool LaidOut() const { return DisplayClass::Buttons == &DisplayTacticalClass::Instance; }
	GadgetClass * SavedButtons = nullptr;
	std::vector<void *> Updated;
	std::vector<OwnerDrawLayoutSize> UpdatedSizes;
	std::vector<Platform::EnumChildProc> UpdateProcs;
	std::vector<RectangleStruct> DialogMoves;
	int DialogRepaints = 0;
	void * PosWindow = nullptr;
	void * PosAfter = reinterpret_cast<void *>(1);
	RectangleStruct Pos{};
	unsigned PosFlags = 0;
	LTRBStruct AdjustedFrom{};
	unsigned AdjustStyle = 0;
	int AdjustMenu = -1;
	unsigned AdjustExStyle = 0;
	void * MoveWindow = nullptr;
	RectangleStruct Moved{};
	int MoveRepaint = -1;

	std::vector<std::unique_ptr<Pending::Handler>> Guards;
	ToolTipManager Tips{};
	ToolTipManager * SavedTips = nullptr;
	bool SavedWindowed = false;
	RectangleStruct SavedBounds{};
	int SavedRenderWidth = 0;
	int SavedRenderHeight = 0;
	Surface * SavedPrimary = nullptr;
	Surface * SavedAlternate = nullptr;
	Surface * SavedHidden = nullptr;
	Surface * SavedSidebar = nullptr;
	Surface * SavedComposite = nullptr;
	Surface * SavedTemp = nullptr;
	Surface * SavedTile = nullptr;
	WWMouseClass * SavedMouse = nullptr;
	void * SavedWindow = nullptr;
	bool SavedSidebarActive = false;
	SHPStruct * SavedShapes[10] = {};
	int (*SavedClientRect)(void *, LTRBStruct *) = nullptr;
	int (*SavedClientToScreen)(void *, Point2D *) = nullptr;
	int (*SavedWindowPos)(void *, void *, int, int, int, int, unsigned) = nullptr;
	std::intptr_t (*SavedWindowLong)(void *, int) = nullptr;
	void * (*SavedMenu)(void *) = nullptr;
	int (*SavedAdjust)(LTRBStruct *, unsigned, int, unsigned) = nullptr;
	int (*SavedMove)(void *, int, int, int, int, int) = nullptr;
	int (*SavedEnumChildren)(void *, Platform::EnumChildProc, std::intptr_t) = nullptr;
};

inline int SurfaceRecorder::CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface,
	void * outer)
{
	(void)outer;
	if ((desc->Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0 && Stage::Current() != nullptr) {
		Stage & stage = *Stage::Current();
		Order.push_back("Create_Primary");
		++stage.PrimariesMade;
		stage.PrimaryChain = (desc->Flags & Platform::DDSD_BACKBUFFERCOUNT) != 0;
		auto made = std::make_unique<FakeDDSurface>(8, 8);
		made->RedMask = stage.PrimaryMasks[0];
		made->GreenMask = stage.PrimaryMasks[1];
		made->BlueMask = stage.PrimaryMasks[2];
		*surface = made.get();
		Primaries.push_back(std::move(made));
		return Platform::DD_OK;
	}
	Asked.push_back(*desc);
	*surface = nullptr;
	std::size_t const count = Asked.size();
	if (count >= 2) {
		Platform::DDSurfaceDesc const & alternate = Asked[count - 1];
		Platform::DDSurfaceDesc const & hidden = Asked[count - 2];
		if (alternate.Caps == Platform::DDSCAPS_SYSTEMMEMORY && hidden.Caps == 0
			&& alternate.Width == hidden.Width && alternate.Height == hidden.Height && Stage::Current() != nullptr) {
			Stage & stage = *Stage::Current();
			auto const size = [](Platform::DDSurfaceDesc const & asked) {
				return RectangleStruct{0, 0, static_cast<int>(asked.Width), static_cast<int>(asked.Height)};
			};
			Order.push_back("Allocate_Surfaces");
			++stage.Allocations;
			stage.AllocHidden = size(hidden);
			if (count >= 5) {
				stage.AllocComposite = size(Asked[count - 5]);
				stage.AllocTile = size(Asked[count - 4]);
				stage.AllocSidebar = size(Asked[count - 3]);
			}
		}
	}
	return Platform::DDERR_SURFACELOST;
}

} // namespace W15aVideo
