#include "platform/mainwindowshims.h"

void (*Platform::InitCommonControlsHandler)() = nullptr;
void * (*Platform::LoadIconHandler)(void *, unsigned) = nullptr;
void * (*Platform::LoadCursorHandler)(void *, unsigned) = nullptr;
void * (*Platform::ImeGetContextHandler)(void *) = nullptr;
int (*Platform::RegisterHotKeyHandler)(void *, int, unsigned, unsigned) = nullptr;
void * (*Platform::SetCursorHandler)(void *) = nullptr;

void Platform::Init_Common_Controls()
{
	if (InitCommonControlsHandler != nullptr) {
		InitCommonControlsHandler();
	}
}

void * Platform::Load_Icon(void * instance, unsigned id)
{
	return LoadIconHandler != nullptr ? LoadIconHandler(instance, id) : nullptr;
}

void * Platform::Load_Cursor(void * instance, unsigned id)
{
	return LoadCursorHandler != nullptr ? LoadCursorHandler(instance, id) : nullptr;
}

void * Platform::Ime_Get_Context(void * window)
{
	return ImeGetContextHandler != nullptr ? ImeGetContextHandler(window) : nullptr;
}

int Platform::Register_Hot_Key(void * window, int id, unsigned modifiers, unsigned key)
{
	return RegisterHotKeyHandler != nullptr ? RegisterHotKeyHandler(window, id, modifiers, key) : 0;
}

void * Platform::Set_Cursor(void * cursor)
{
	return SetCursorHandler != nullptr ? SetCursorHandler(cursor) : nullptr;
}
