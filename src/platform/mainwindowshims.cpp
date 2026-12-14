#include "platform/mainwindowshims.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <commctrl.h>
#include <imm.h>
#endif

void (*Platform::InitCommonControlsHandler)() = nullptr;
void * (*Platform::LoadIconHandler)(void *, unsigned) = nullptr;
void * (*Platform::LoadIconFileHandler)(char const *) = nullptr;
void * (*Platform::LoadCursorHandler)(void *, unsigned) = nullptr;
void * (*Platform::ImeGetContextHandler)(void *) = nullptr;
int (*Platform::RegisterHotKeyHandler)(void *, int, unsigned, unsigned) = nullptr;
void * (*Platform::SetCursorHandler)(void *) = nullptr;

void Platform::Init_Common_Controls()
{
	if (InitCommonControlsHandler != nullptr) {
		InitCommonControlsHandler();
		return;
	}
#ifdef _WIN32
	::InitCommonControls(); // COMCTL32 ordinal 17, 0x7E102C
#endif
}

void * Platform::Load_Icon(void * instance, unsigned id)
{
	if (LoadIconHandler != nullptr) {
		return LoadIconHandler(instance, id);
	}
#ifdef _WIN32
	return ::LoadIconA(static_cast<HINSTANCE>(instance), MAKEINTRESOURCEA(id)); // 0x7E1424
#else
	return nullptr;
#endif
}

void * Platform::Load_Icon_File(char const * path)
{
	if (LoadIconFileHandler != nullptr) {
		return LoadIconFileHandler(path);
	}
#ifdef _WIN32
	return path != nullptr ? ::LoadImageA(nullptr, path, IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE) : nullptr;
#else
	(void)path;
	return nullptr;
#endif
}

void * Platform::Load_Cursor(void * instance, unsigned id)
{
	if (LoadCursorHandler != nullptr) {
		return LoadCursorHandler(instance, id);
	}
#ifdef _WIN32
	return ::LoadCursorA(static_cast<HINSTANCE>(instance), MAKEINTRESOURCEA(id)); // 0x7E143C
#else
	return nullptr;
#endif
}

void * Platform::Ime_Get_Context(void * window)
{
	if (ImeGetContextHandler != nullptr) {
		return ImeGetContextHandler(window);
	}
#ifdef _WIN32
	return reinterpret_cast<void *>(::ImmGetContext(static_cast<HWND>(window))); // 0x7C8A22
#else
	return nullptr;
#endif
}

int Platform::Register_Hot_Key(void * window, int id, unsigned modifiers, unsigned key)
{
	if (RegisterHotKeyHandler != nullptr) {
		return RegisterHotKeyHandler(window, id, modifiers, key);
	}
#ifdef _WIN32
	return ::RegisterHotKey(static_cast<HWND>(window), id, modifiers, key); // 0x7E1510
#else
	return 0;
#endif
}

void * Platform::Set_Cursor(void * cursor)
{
	if (SetCursorHandler != nullptr) {
		return SetCursorHandler(cursor);
	}
#ifdef _WIN32
	return ::SetCursor(static_cast<HCURSOR>(cursor)); // 0x7E1440
#else
	return nullptr;
#endif
}
