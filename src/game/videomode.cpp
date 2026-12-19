// The switch of the game's window and display mode (wave 15a): see
// Game::ChangeVideoMode in game/game.h.
#include "platform/systemcall.h"
#include "game/game.h"
#include "game/videomode.h"

#include "convert/convertclass.h"
#include "convert/palettefade.h"
#include "display/displayclass.h"
#include "drawing/videomodeset.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/optionsdialog.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "pending/seams_upper.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "shell/gamewindow.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <new>

namespace {

// Deletes the surface `slot` holds (slot 0 with 1) and clears it; nothing
// when there is none.
void DeleteSurface(Surface *& slot)
{
	if (slot != nullptr) {
		delete slot;
	}
	slot = nullptr;
}

// The mouse made anew, the block the executable carries twice inline:
// operator new(0x98) and the constructor (0x7B8730) on the primary
// surface and the game window; the cursor shapes (MOUSE.SHA, 0x82604C,
// not as a shape file) become the cursor at frame 0, hot spot (0, 0)
// (slot 1); the map's cursor is reset (MouseClass 0x5BDA80 and 0x5BDC80,
// both with 0 and false) and the mouse shown (slot 4). Without a mouse
// (the allocation failed) the executable calls through null (FIX
// VideoModeMouseNull, named in ChangeVideoMode: nothing asked).
void MakeMouse()
{
	// A failed allocation leaves null (0x7C8E17), the constructor not run.
	WWMouseClass::Instance = new (std::nothrow) WWMouseClass(DSurface::Primary, Game::hWnd); // 0x887640; 0x887308, 0xB73550; 0x7B8730
	bool const mouse = !Fixes::Enabled || WWMouseClass::Instance != nullptr; // FIX VideoModeMouseNull (named in ChangeVideoMode)
	void * shapes = MixFileClass::Retrieve("MOUSE.SHA", false); // 0x5B40B0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 compressed mouse.sha (0.1): the frames unpacked.
		shapes = Library::Gamma1::Cursor_Shape(static_cast<SHPStruct *>(shapes));
	}
	if (shapes != nullptr && mouse) {
		Point2D const hotSpot{0, 0};
		WWMouseClass::Instance->SetCursor(&hotSpot, static_cast<SHPStruct *>(shapes), 0); // slot 1
	}
	DisplayClass::Instance.SetCursor(0, false);    // the Map object 0x87F7E8; 0x5BDA80
	DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80
	if (mouse) {
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
}

bool HasArea(RectangleStruct const * rect)
{
	return rect->Width > 0 && rect->Height > 0; // +0x08, +0x0C
}

// operator new(0x24) and the constructor (0x4BA5A0): a failed allocation
// is stored as null.
Surface * MakeSurface(RectangleStruct const * rect, bool system, bool video)
{
	return new (std::nothrow) DSurface(rect->Width, rect->Height, system, video);
}

// A new surface filled with 0 (slot 6, +0x18). The executable calls the
// fill through the null of a failed allocation (a fault).
Surface * MakeFilledSurface(RectangleStruct const * rect, bool system, bool video)
{
	Surface * const surface = MakeSurface(rect, system, video);
	if constexpr (Fixes::Enabled) {
		// FIX AllocateSurfacesNoMemory: the executable fills (slot 6) and
		// reads the memory kind of the null answer of a failed surface
		// allocation (a fault); this stores the null unfilled.
		if (surface == nullptr) {
			return nullptr;
		}
	}
	surface->Fill(0);
	return surface;
}

bool InVideoRam(Surface * surface)
{
	return static_cast<DSurface *>(surface)->IsInVideoRam; // +0x19
}

} // namespace

bool Game::VideoBackBuffer = true; // 0x840A6C

// gamemd 0x533FD0 Game::Allocate_Surfaces(RectangleStruct *, RectangleStruct *, RectangleStruct *, RectangleStruct *, bool)
bool Game::Allocate_Surfaces(RectangleStruct * hidden, RectangleStruct * composite, RectangleStruct * tile,
	RectangleStruct * sidebar, bool flag)
{
	// The log lines (0x4068E0; each surface's size and "VRAM" or "SYSTEM
	// MEMORY") are compiled out and dropped.
	DeleteSurface(DSurface::Alternate); // 0x887310, slot 0 with 1
	DeleteSurface(DSurface::Hidden);    // 0x88730C
	DeleteSurface(DSurface::Composite); // 0x88731C
	DeleteSurface(Game::TileSurface);   // 0x8872FC
	DeleteSurface(DSurface::Sidebar);   // 0x887300
	bool const backBufferInSystem = !VideoBackBuffer;
	bool const sidebarInSystem = !GameOptionsClass::Instance.AllowVRAMSidebar; // 0xA8EB96, +0x36

	if (flag && HasArea(hidden)) {
		DSurface::Hidden = MakeFilledSurface(hidden, false, false);
	}
	if (HasArea(composite)) {
		DSurface::Composite = MakeFilledSurface(composite, backBufferInSystem, true);
	}
	if (HasArea(tile)) {
		Game::TileSurface = MakeFilledSurface(tile, backBufferInSystem, true);
	}
	// One in video memory and the other not: both again in system memory,
	// not filled (the old ones deleted, not nulled first).
	if (DSurface::Composite != nullptr && Game::TileSurface != nullptr
		&& InVideoRam(DSurface::Composite) != InVideoRam(Game::TileSurface)) {
		delete DSurface::Composite;
		delete Game::TileSurface;
		DSurface::Composite = MakeSurface(composite, true, true);
		Game::TileSurface = MakeSurface(tile, true, true);
	}
	if (HasArea(sidebar)) {
		DSurface::Sidebar = MakeFilledSurface(sidebar, sidebarInSystem, false);
	}
	if (!flag && HasArea(hidden)) {
		DSurface::Hidden = MakeFilledSurface(hidden, false, false);
	}
	if (HasArea(hidden)) {
		DSurface::Alternate = MakeFilledSurface(hidden, true, false);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 ares.ini [Graphics.Advanced] (0.1): the surfaces
		// it names made again with its memory choice.
		Library::Gamma1::Advanced_Surfaces(hidden, composite, tile, sidebar);
	}
	return true;
}

// gamemd 0x560BF0 Game::ChangeVideoMode(int, int) (?)
bool Game::ChangeVideoMode(int width, int height)
{
	// The log lines (0x4068E0) are compiled out and dropped throughout.
	OwnerDrawLayoutSize oldSize;
	oldSize.Width = Drawing::RenderWidth;   // 0x8A00A4
	oldSize.Height = Drawing::RenderHeight; // 0x8A00A8
	int const redRight = Drawing::GetRedShiftRight();     // 0x4BBC40
	int const redLeft = Drawing::GetRedShiftLeft();       // 0x4BBC30
	int const greenRight = Drawing::GetGreenShiftRight(); // 0x4BBC60
	int const greenLeft = Drawing::GetGreenShiftLeft();   // 0x4BBC50
	int const blueRight = Drawing::GetBlueShiftRight();   // 0x4BBC80
	int const blueLeft = Drawing::GetBlueShiftLeft();     // 0x4BBC70
	// FIX VideoModeMouseNull: the executable hides and shows the cursor
	// through the mouse unchecked (null when none was made or a new one
	// could not be allocated); this asks nothing without one (here and in
	// MakeMouse).
	if (!Fixes::Enabled || WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->HideCursor(); // slot 3
	}
	Wait_Blit(); // 0x4A4830

	if (DSurface::WindowedMode == true) { // 0x89F978, compared with 1
		DSurface::WindowBounds = RectangleStruct{0, 0, width, height}; // 0x886FB0
		Drawing::RenderWidth = width;
		Drawing::RenderHeight = height;
	} else {
		if (WWMouseClass::Instance != nullptr) {
			delete WWMouseClass::Instance; // slot 0 with 1
			WWMouseClass::Instance = nullptr;
		}
		DeleteSurface(DSurface::Primary); // 0x887308
		if (!Set_Video_Mode(Game::hWnd, width, height, 16)) { // 0x4A42F0
			DSurface::Primary = DSurface::Create_Primary(nullptr); // 0x4BA770
			MakeMouse();
			return false;
		}
		DSurface::WindowBounds = RectangleStruct{0, 0, width, height};
	}

	DeleteSurface(DSurface::Alternate); // 0x887310
	DeleteSurface(DSurface::Hidden);    // 0x88730C
	DeleteSurface(Game::TileSurface);   // 0x8872FC
	DeleteSurface(DSurface::Sidebar);   // 0x887300
	DeleteSurface(DSurface::Composite); // 0x88731C

	if (!DSurface::WindowedMode) {
		Platform::Set_Window_Pos(Game::hWnd, nullptr, 0, 0, width, height, 2); // 0x7E13F0; SWP_NOMOVE
		DSurface::Primary = DSurface::Create_Primary(nullptr);
	} else {
		LTRBStruct frame{0, 0, width, height}; // SetRect, 0x7E14B4
		unsigned const exStyle = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -20)); // GWL_EXSTYLE; 0x7E1474
		int const menu = Platform::Get_Menu(Game::hWnd) != nullptr ? 1 : 0; // 0x7E1404
		unsigned const style = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -16)); // GWL_STYLE
		Platform::Adjust_Window_Rect_Ex(&frame, style, menu, exStyle); // 0x7E1400
		Platform::Move_Window(Game::hWnd, 0, 0, frame.Right - frame.Left, frame.Bottom - frame.Top, 1); // 0x7E1398
	}

	RectangleStruct viewBuffer;
	RectangleStruct const view = *TacticalClass::ViewBounds(&viewBuffer); // 0x72AD20
	int const windowHeight = DSurface::WindowBounds.Height; // 0x886FBC
	RectangleStruct composite{0, 0, view.Width, windowHeight};
	RectangleStruct tile{0, 0, view.Width, windowHeight};
	RectangleStruct sidebar{0, 0, 168, windowHeight}; // the sidebar's width, 0x7F5BF8
	Game::Allocate_Surfaces(&DSurface::WindowBounds, &composite, &tile, &sidebar, false); // 0x533FD0
	DSurface::Temp = DSurface::Hidden; // 0x887314
	ConvertClass::RepackAll(redRight, redLeft, greenRight, greenLeft, blueRight, blueLeft); // 0x491100

	if (WWMouseClass::Instance == nullptr) {
		MakeMouse();
	} else {
		WWMouseClass::Instance->Calc_Confining_Rect(); // 0x7B8960
	}

	RectangleStruct viewCopy = view;
	DisplayClass::Instance.Set_View_Dimensions(&viewCopy); // 0x4A8960
	OwnerDraw::RelayoutFrame(Drawing::RenderWidth, Drawing::RenderHeight); // 0x72E1B0
	TabClass::Instance.Init_IO(); // 0x6D03A0
	TabClass::Instance.Activate(1); // 0x6D04F0, called directly
	TabClass::Instance.SidebarClass::InitGUI(); // 0x6ABD30, called directly
	MapClass::Instance.RedrawSidebar(2); // 0x4F42F0

	for (void * dialog = UI::GetTopDialog(); dialog != nullptr; dialog = UI::GetDialogBelow(dialog)) { // 0x775B10, 0x7759B0
		OwnerDraw::FreeCacheSurface(dialog); // 0x6223C0
		OwnerDraw::UpdateControlPosition(dialog, &oldSize); // 0x60C4A0
	}

	if (!Fixes::Enabled || WWMouseClass::Instance != nullptr) { // FIX VideoModeMouseNull
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	return true;
}

namespace {

char const MainOptFile[] = "D:\\ra2mdpost\\MainOpt.cpp"; // 0x82A2A8

} // namespace

// gamemd 0x561350 Game::Mode_Confirm_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::Mode_Confirm_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = wParam & 0xFFFF;
		if (id == 0x5C1) {
			*answer = 1; // keep
		} else if (id == 0x6CA) {
			*answer = 2; // the time is up (Test_Display_Mode posts it)
		}
		return 0;
	}
	if (message == 0x497) { // the dialog's start
		WideChar const * const text = StringTable::LoadString("GUI:ConfirmModeChange", nullptr, MainOptFile, 0x5DD); // 0x82A57C; 0x734E60
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5DB), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // GetDlgItem 0x7E14A8, SendMessageA 0x7E14A4
	}
	return 0;
}

// gamemd 0x561180 Game::Test_Display_Mode(int, int) (?)
bool Game::Test_Display_Mode(int width, int height)
{
	int answer = -1; // the dialog's answer, on the stack
	Debug::Log("Testing display mode @ %dx%d\n", width, height); // 0x82A55C; 0x4068E0
	WWMouseClass::Instance->HideCursor();                        // 0x887640, slot 3
	DSurface::Hidden->Fill(0);                                    // 0x88730C, slot 6
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	if (!ChangeVideoMode(width, height)) { // 0x560BF0
		// Quirk kept: the cursor hidden above stays hidden.
		return false;
	}
	DSurface::Hidden->Fill(0);
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr);
	WWMouseClass::Instance->ShowCursor(); // slot 4
	Draw_Dialog_Frame(nullptr, true);     // 0x52FEC0
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xD9)),
		&Mode_Confirm_Dialog_Proc, 0); // 0x622650; 0x561350
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // SetWindowLongA 0x7E1470
		UI::FocusOnWindow(dialog); // 0x622800
		// A countdown on the system clock (its clock word is not read):
		// 600 ticks first, 300 after each expiry.
		int start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int left = 600;
		while (answer < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
			int remaining = left;
			bool expired = false;
			if (start != -1) {
				int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
				if (elapsed >= left) {
					expired = true;
				} else {
					remaining = left - elapsed;
				}
			}
			if (expired || remaining <= 0) {
				Platform::Post_Message(dialog, 0x111, 0x6CA, 0); // PostMessageA 0x7E14AC
				start = static_cast<int>(SystemTimer::GetTime());
				left = 300;
			}
		}
		UI::EndDialog(dialog); // 0x622720
		if (answer != 1) {
			int const oldWidth = GameOptionsClass::Instance.ScreenWidth;   // 0xA8EB84 (+0x24)
			int const oldHeight = GameOptionsClass::Instance.ScreenHeight; // 0xA8EB88 (+0x28)
			Debug::Log("Resetting display mode @ %dx%d\n", oldWidth, oldHeight); // 0x82A53C
			ChangeVideoMode(GameOptionsClass::Instance.ScreenWidth, GameOptionsClass::Instance.ScreenHeight); // answer dropped
			DSurface::Temp = DSurface::Hidden; // 0x887314
			return false;
		}
	}
	Debug::Log("Keeping display mode @ %dx%d\n", width, height); // 0x82A51C
	DSurface::Temp = DSurface::Hidden;
	return true;
}


// gamemd 0x55F980 Game::Try_Mode_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::Try_Mode_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = wParam & 0xFFFF;
		if (id == 0x5C1) {
			*answer = 1;
		} else if (id == 0x6CA) {
			*answer = 2;
		}
		return 0;
	}
	if (message == 0x497) { // the dialog's start
		WideChar const * const text = StringTable::LoadString("TXT_ABOUT_TO_TRY_MODE", nullptr, MainOptFile, 0xA2); // 0x82A290; 0x734E60
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5DB), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	}
	return 0;
}

// gamemd 0x55FA30 Game::Ask_Try_Mode() (?)
bool Game::Ask_Try_Mode()
{
	int answer = -1; // on the stack
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xD9)),
		&Try_Mode_Dialog_Proc, 0); // 0x622650; 0x55F980
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // SetWindowLongA 0x7E1470
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(dialog); // 0x622720
	}
	return answer == 1;
}

int & Game::ChosenModeWidth = OptionsBackup.ScreenWidth;   // 0xABCE94, 0xABCE70 + 0x24
int & Game::ChosenModeHeight = OptionsBackup.ScreenHeight; // 0xABCE98, 0xABCE70 + 0x28
int * Game::ModeListModes = nullptr;    // 0xABCF5C
int Game::ModeListSelection = -1;       // 0x82A284
int Game::ModeListStartSelection = -1;  // 0x82A288
bool Game::unknown_82A28C = true;       // 0x82A28C

// gamemd 0x561400 Game::Mode_List_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::Mode_List_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = wParam & 0xFFFF;
		if (id == 0x686) { // cancel
			::operator delete(ModeListModes); // 0x7C8B3D
			ModeListModes = nullptr;
			*answer = 2;
			return 0;
		}
		if (id == 0x5D9) { // the list, whatever the notification
			ModeListSelection = static_cast<int>(Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5D9), 0x188, 0, 0)); // GetDlgItem 0x7E14A8; LB_GETCURSEL, SendMessageA 0x7E14A4
			return 0;
		}
		if (id != 1 && id != 0x6CB) {
			return 0;
		}
		if (ModeListStartSelection != ModeListSelection) {
			CenterWindowIn(dialog, hWnd); // 0x777080; 0xB73550
			void * const list = Platform::Get_Dialog_Item(dialog, 0x5D9);
			if (list != nullptr) {
				std::intptr_t const mode = Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(ModeListSelection), 0); // LB_GETITEMDATA
				ChosenModeWidth = ModeListModes[mode * 2];
				ChosenModeHeight = ModeListModes[mode * 2 + 1];
			}
		}
		void * const stretch = Platform::Get_Dialog_Item(dialog, 0x674);
		if (stretch != nullptr) {
			GameOptionsClass::Instance.StretchMovies = Platform::Send_Message(stretch, 0xF0, 0, 0) == 1; // BM_GETCHECK; 0xA8EB94 (+0x34)
		}
		::operator delete(ModeListModes);
		ModeListModes = nullptr;
		*answer = 1;
		return 0;
	}
	if (message != 0x497) { // the dialog's start
		return 0;
	}
	void * const list = Platform::Get_Dialog_Item(dialog, 0x5D9);
	// 640 x 480 (in ECX and EDX) up to 1024 x 768, 4096 x 4096 under the
	// cheat; 16 bits.
	ModeListModes = HiResCheat ? Get_Display_Modes(0x280, 0x1E0, 0x1000, 0x1000, 0x10) // 0xA8EB95; 0x4A4900
							   : Get_Display_Modes(0x280, 0x1E0, 0x400, 0x300, 0x10);
	int selection = -1;
	if (ModeListModes != nullptr) {
		int row = 0;
		for (int mode = 0; ModeListModes[mode * 2] != 0; ++mode) {
			int const width = ModeListModes[mode * 2];
			int const height = ModeListModes[mode * 2 + 1];
			if (!HiResCheat && width != 0x280 && width != 0x320 && width != 0x400) {
				continue;
			}
			if (width == ChosenModeWidth && height == ChosenModeHeight) {
				selection = row;
			}
			char text[0x40];
			std::snprintf(text, sizeof text, "%d x %d x 16", width, height); // 0x7C8EF4; 0x82A2C4
			std::intptr_t const added = Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(text));
			Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(added), mode); // LB_SETITEMDATA
			++row;
		}
	}
	Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(selection), 0); // LB_SETCURSEL; the list not checked
	unknown_82A28C = true;
	ModeListSelection = selection;
	ModeListStartSelection = selection;
	void * const stretch = Platform::Get_Dialog_Item(dialog, 0x674);
	if (stretch != nullptr) {
		bool const checked = GameOptionsClass::Instance.StretchMovies && CanStretchBlit; // 0xA8EB94, 0x8A0DEE: both compared with 1
		Platform::Send_Message(stretch, 0xF1, checked ? 1 : 0, 0); // BM_SETCHECK
		Platform::Enable_Window(stretch, CanStretchBlit ? 1 : 0);  // EnableWindow 0x7E14A0
	}
	return 0;
}
