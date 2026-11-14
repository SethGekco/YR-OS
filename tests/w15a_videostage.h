#pragma once

// What the tests of Game::ChangeVideoMode (0x560BF0, converted in wave 15a)
// and of its callers share (not a game function): the six seams it calls
// recorded (each call noted in Order), the screen's globals saved and put
// back, heap surfaces for the ones it deletes (the surface maker's handler
// makes them as Allocate_Surfaces would, a BSurface of each positive
// size), the shell frame's shapes for its layout, a counting mouse, the
// game's tooltip manager the sidebar's layout gives its tips to, and the
// window calls recorded.

#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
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
			Order.push_back("MoveWindow");
			stage.MoveWindow = window;
			stage.Moved = RectangleStruct{x, y, width, height};
			stage.MoveRepaint = repaint;
			return 1;
		};

		On(0x4A42F0, [](void * window, int width, int height, int bits) {
			Stage & stage = *Current();
			Order.push_back("Set_Video_Mode");
			++stage.ModeSets;
			stage.ModeWindow = window;
			stage.ModeSize = Point2D{width, height};
			stage.ModeBits = bits;
			if (stage.ModeAnswer) {
				Drawing::RenderWidth = width; // as the mode setter does
				Drawing::RenderHeight = height;
			}
			return stage.ModeAnswer;
		});
		On(0x4BA770, [](Surface ** backBuffer) -> Surface * {
			Stage & stage = *Current();
			Order.push_back("Create_Primary");
			++stage.PrimariesMade;
			stage.PrimaryBackBuffer = backBuffer;
			if (stage.OnPrimary) {
				stage.OnPrimary(); // a new pixel format, say
			}
			return new BSurface(8, 8);
		});
		On(0x7B8730, [](Surface * surface, void * window) -> WWMouseClass * {
			Stage & stage = *Current();
			Order.push_back("new mouse");
			++stage.MiceMade;
			stage.MouseSurface = surface;
			stage.MouseWindow = window;
			if (stage.MouseFails) {
				return nullptr;
			}
			stage.Mouse = new CountingMouse();
			return stage.Mouse;
		});
		On(0x533FD0, [](RectangleStruct * hidden, RectangleStruct * composite, RectangleStruct * tile,
				RectangleStruct * sidebar, bool flag) {
			Stage & stage = *Current();
			Order.push_back("Allocate_Surfaces");
			++stage.Allocations;
			stage.AllocHiddenRect = hidden;
			stage.AllocHidden = *hidden;
			stage.AllocComposite = *composite;
			stage.AllocTile = *tile;
			stage.AllocSidebar = *sidebar;
			stage.AllocFlag = flag;
			auto const make = [](RectangleStruct const & size) -> Surface * {
				return size.Width > 0 && size.Height > 0 ? new BSurface(size.Width, size.Height) : nullptr;
			};
			DSurface::Hidden = make(*hidden);
			DSurface::Alternate = make(*hidden);
			DSurface::Composite = make(*composite);
			Game::TileSurface = make(*tile);
			DSurface::Sidebar = make(*sidebar);
		});
		On(0x4A8960, [](DisplayClass * self, RectangleStruct * view) {
			Stage & stage = *Current();
			Order.push_back("Set_View_Dimensions");
			++stage.ViewsSet;
			stage.ViewSelf = self;
			stage.View = *view;
		});
		On(0x6D03A0, [](TabClass * self) {
			Stage & stage = *Current();
			Order.push_back("tab layout");
			++stage.TabLayouts;
			stage.TabSelf = self;
		});
		On(0x60C4A0, [](void * window, OwnerDrawLayoutSize * size) {
			Stage & stage = *Current();
			Order.push_back("UpdateControlPosition");
			stage.Updated.push_back(window);
			stage.UpdatedSizes.push_back(*size);
		});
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
		Current() = nullptr;
	}

	bool KeepMouse = false;
	// What the primary surface's maker does besides (null: nothing).
	std::function<void()> OnPrimary;
	// The last of each.
	CountingMouse * Mouse = nullptr;
	bool ModeAnswer = true;
	bool MouseFails = false;
	Point2D ClientSize{640, 480};
	Point2D ScreenOrigin{0, 0};
	void * Menu = nullptr;
	int ModeSets = 0;
	void * ModeWindow = nullptr;
	Point2D ModeSize{};
	int ModeBits = 0;
	int PrimariesMade = 0;
	Surface ** PrimaryBackBuffer = reinterpret_cast<Surface **>(1);
	int MiceMade = 0;
	Surface * MouseSurface = nullptr;
	void * MouseWindow = nullptr;
	int Allocations = 0;
	RectangleStruct * AllocHiddenRect = nullptr;
	RectangleStruct AllocHidden{}, AllocComposite{}, AllocTile{}, AllocSidebar{};
	bool AllocFlag = true;
	int ViewsSet = 0;
	DisplayClass * ViewSelf = nullptr;
	RectangleStruct View{};
	int TabLayouts = 0;
	TabClass * TabSelf = nullptr;
	std::vector<void *> Updated;
	std::vector<OwnerDrawLayoutSize> UpdatedSizes;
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
};

} // namespace W15aVideo
