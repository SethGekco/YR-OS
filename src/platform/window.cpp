#include "platform/window.h"

namespace Platform {

void * (*SharedSectionMapper)(std::intptr_t handle) = nullptr;

void * Map_Shared_Section(std::intptr_t handle)
{
	return SharedSectionMapper != nullptr ? SharedSectionMapper(handle) : nullptr;
}

bool (*SharedSectionUnmapper)(void const * address) = nullptr;

bool Unmap_Shared_Section(void const * address)
{
	return SharedSectionUnmapper != nullptr && SharedSectionUnmapper(address);
}

bool (*PeekMessageHandler)(Message * message, unsigned first, unsigned last, bool remove) = nullptr;

bool Peek_Message(Message * message, unsigned first, unsigned last, bool remove)
{
	return PeekMessageHandler != nullptr && PeekMessageHandler(message, first, last, remove);
}

int (*PeekWindowMessageHandler)(Message * message, void * window, unsigned first, unsigned last, unsigned remove) = nullptr;

int Peek_Window_Message(Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	return PeekWindowMessageHandler != nullptr ? PeekWindowMessageHandler(message, window, first, last, remove) : 0;
}

void * (*CreateMutexHandler)(char const * name, unsigned * lastError) = nullptr;
void * (*OpenEventHandler)(char const * name) = nullptr;
bool (*SetEventHandler)(void * event) = nullptr;
void (*CloseHandleHandler)(void * handle) = nullptr;

void * Create_Mutex(char const * name, unsigned * lastError)
{
	if (CreateMutexHandler != nullptr) {
		return CreateMutexHandler(name, lastError);
	}
	static char dummy;
	if (lastError != nullptr) {
		*lastError = 0;
	}
	return &dummy;
}

void * Open_Event(char const * name)
{
	return OpenEventHandler != nullptr ? OpenEventHandler(name) : nullptr;
}

bool Set_Event(void * event)
{
	return SetEventHandler != nullptr && SetEventHandler(event);
}

void Close_Handle(void * handle)
{
	if (CloseHandleHandler != nullptr) {
		CloseHandleHandler(handle);
	}
}

void * (*DialogItemHandler)(void * dialog, int id) = nullptr;
int (*ShowWindowHandler)(void * window, int command) = nullptr;
std::intptr_t (*SendMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) = nullptr;

void * Get_Dialog_Item(void * dialog, int id)
{
	return DialogItemHandler != nullptr ? DialogItemHandler(dialog, id) : nullptr;
}

int Show_Window(void * window, int command)
{
	return ShowWindowHandler != nullptr ? ShowWindowHandler(window, command) : 0;
}

std::intptr_t Send_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return SendMessageHandler != nullptr ? SendMessageHandler(window, message, wParam, lParam) : 0;
}

std::intptr_t Send_Dialog_Item_Message(void * dialog, int id, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return Send_Message(Get_Dialog_Item(dialog, id), message, wParam, lParam);
}

int (*MessageBoxHandler)(void * window, char const * text, char const * caption, unsigned type) = nullptr;

int Message_Box(void * window, char const * text, char const * caption, unsigned type)
{
	return MessageBoxHandler != nullptr ? MessageBoxHandler(window, text, caption, type) : 1;
}

} // namespace Platform
