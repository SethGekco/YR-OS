#include "shell/mainwindow.h"

#include "core/basicstructures.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/ime.h"
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "platform/storage.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/structures.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstring>

char const MainWindow::ClassName[] = "Yuri's Revenge";
void * MainWindow::Icon = nullptr;
void * MainWindow::Cursor = nullptr;
int MainWindow::ShowCommand = 0;

namespace {

// The application class, {B45A4A81-86DA-11D1-B706-00A024DDAFD1} (0x7E9520),
// and the type library, {B45A4A80-86DA-11D1-B706-00A024DDAFD1} (0x7E9510).
ClassID const ApplicationId{0xB45A4A81u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const TypeLibraryId{0xB45A4A80u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

char const ProductName[] = "Tiberian Sun";            // 0x840B4C
char const VersionedProgId[] = "WW.TiberianSun.1";    // 0x840B5C
char const ProgId[] = "WW.TiberianSun";               // 0x840B34

// `id`'s text narrowed into `out` (0x27 bytes): StringFromGUID2 (0x7E15E0)
// into a buffer of 0x27 units, then WideCharToMultiByte (0x7E124C, CP_ACP,
// the whole text with its terminator).
void Class_Id_Text(ClassID const & id, char * out)
{
	WideChar wide[0x28] = {};
	Platform::String_From_GUID(id, wide, 0x27);
	Platform::Wide_To_Multi_Byte(wide, -1, out, 0x27);
}

} // namespace

// gamemd 0x6BB2E0 MainWindow::Set_Key_Value(char const *, char const *, char const *) (?)
bool MainWindow::Set_Key_Value(char const * key, char const * subkey, char const * value)
{
	// lstrcpyA, then lstrcatA "\\" (0x815E74) and the subkey into 0x104
	// bytes. Deliberate: bounded (the executable's copies are not); every
	// key the game passes is far shorter.
	char path[0x104];
	if (subkey != nullptr) {
		std::snprintf(path, sizeof(path), "%s\\%s", key, subkey);
	} else {
		std::snprintf(path, sizeof(path), "%s", key);
	}
	void * handle = nullptr;
	if (Platform::Registry_Create_Key(Platform::RegistryClassesRoot, path, Platform::RegistryAllAccess, &handle) != 0) { // 0x7E1018
		return false;
	}
	bool done = true;
	if (value != nullptr) {
		unsigned const size = static_cast<unsigned>(std::strlen(value)) + 1; // lstrlenA + 1
		done = Platform::Registry_Write_Value(handle, nullptr, Platform::RegistryString, value, size) == 0; // 0x7E1014
	}
	Platform::Registry_Close_Key(handle); // 0x7E1004
	return done;
}

// gamemd 0x6BB390 MainWindow::Register_Server() (?)
int MainWindow::Register_Server()
{
	char module[0x104] = {};
	Platform::Module_File_Name(module, 0x104); // GetModuleFileNameA 0x7E11A8 of Game::hInstance (0xB732F0)
	char application[0x28] = {}; // esp+0x18
	char library[0x28] = {};     // esp+0x174
	Class_Id_Text(ApplicationId, application);
	Class_Id_Text(TypeLibraryId, library);
	char classKey[0x30]; // esp+0x40: "CLSID\" (0x840B70) and the class id
	std::snprintf(classKey, sizeof(classKey), "CLSID\\%s", application);

	// The program ids' keys: Set_Key_Value's body in line five times
	// (0x6BB44F .. 0x6BB6AB; the executable's value tests are constants),
	// the answers not looked at.
	Set_Key_Value(VersionedProgId, nullptr, ProductName);
	Set_Key_Value(VersionedProgId, "CLSID", application);
	Set_Key_Value(ProgId, nullptr, ProductName);
	Set_Key_Value(ProgId, "CurVer", VersionedProgId);
	Set_Key_Value(ProgId, "CLSID", application);
	// The class id's keys, by call; the answers not looked at.
	Set_Key_Value(classKey, nullptr, ProductName);
	Set_Key_Value(classKey, "ProgID", VersionedProgId);
	Set_Key_Value(classKey, "VersionIndependentProgID", ProgId);
	Set_Key_Value(classKey, "NotInsertable", nullptr);
	Set_Key_Value(classKey, "InprocServer32", module);
	Set_Key_Value(classKey, "Typelib", library);

	// LoadTypeLib (OLEAUT32 ordinal 161, 0x7E1360) of RA2.TLB (0x840AD0):
	// Windows registers a library loaded by a bare file name. The library
	// is released (slot 2) when one came back; the answer is not looked at.
	Platform::ITypeLib * typeLibrary = nullptr; // esp+0x14
	Platform::Load_Type_Lib(u"RA2.TLB", &typeLibrary);
	if (typeLibrary != nullptr) {
		typeLibrary->Release();
	}
	return 0;
}

// gamemd 0x777C30 MainWindow::Create(HINSTANCE, int, int, int) (?)
void MainWindow::Create(void * instance, int show, int width, int height)
{
	Platform::Init_Common_Controls(); // COMCTL32 ordinal 17
	Icon = Platform::Load_Icon(instance, 0x5D);
	// Quirk kept: the cursor comes from the game's module, the icon from
	// `instance` (the same module when WinMain calls).
	Cursor = Platform::Load_Cursor(Game::hInstance, 0x68); // 0xB732F0

	Platform::WindowClass windowClass; // esp+0x20
	windowClass.Style = 3;             // CS_VREDRAW | CS_HREDRAW
	windowClass.Procedure = ProcedureAddress; // 0x7775C0
	windowClass.Instance = instance;
	windowClass.Icon = Icon;
	windowClass.Cursor = Cursor;
	windowClass.ClassName = ClassName; // 0x849F48
	Platform::Register_Class(&windowClass);

	if (DSurface::WindowedMode) { // 0x89F978
		// Made at no size (WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX |
		// WS_CLIPCHILDREN), then the rectangle whose
		// client area is `width` x `height` worked out for its styles and
		// menu (SetRect 0x7E14B4 in line) and the window moved to it at
		// (0, 0), repainted.
		Game::hWnd = Platform::Create_Window_Ex(0, ClassName, ClassName, 0x02CA0000, 0, 0, 0, 0, nullptr, nullptr,
			instance, nullptr); // 0xB73550
		LTRBStruct rect{0, 0, width, height}; // esp+0x10
		unsigned const exStyle = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -20)); // GWL_EXSTYLE
		int const menu = Platform::Get_Menu(Game::hWnd) != nullptr ? 1 : 0;
		unsigned const style = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -16)); // GWL_STYLE
		Platform::Adjust_Window_Rect_Ex(&rect, style, menu, exStyle);
		Platform::Move_Window(Game::hWnd, 0, 0, rect.Right - rect.Left, rect.Bottom - rect.Top, 1);
	} else {
		// A topmost (WS_EX_TOPMOST) popup (WS_POPUP | WS_CLIPCHILDREN) the
		// screen's size (SM_CYSCREEN asked first, then SM_CXSCREEN).
		int const screenHeight = Platform::Get_System_Metrics(1);
		int const screenWidth = Platform::Get_System_Metrics(0);
		Game::hWnd = Platform::Create_Window_Ex(8, ClassName, ClassName, 0x82000000u, 0, 0, screenWidth, screenHeight,
			nullptr, nullptr, instance, nullptr);
	}
	// The window's input method context kept (Unsorted::hIMC) and taken
	// off it.
	Unsorted::hIMC = Platform::Ime_Get_Context(Game::hWnd); // 0xB7355C
	Platform::Ime_Associate_Context(Game::hWnd, nullptr);
	// Quirk kept: shown with SW_SHOWNORMAL whatever `show` is; `show` is
	// only kept, after.
	Platform::Show_Window(Game::hWnd, 1);
	ShowCommand = show;
	Platform::Update_Window(Game::hWnd);
	Platform::Set_Focus(Game::hWnd);
	Platform::Register_Hot_Key(Game::hWnd, 1, 7, 0x4D); // MOD_ALT | MOD_CONTROL | MOD_SHIFT, 'M'
	Platform::Set_Cursor(Platform::Load_Cursor(Game::hInstance, 0x68)); // loaded again
}
