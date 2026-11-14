#include "platform/window.h"

namespace Platform {

void * (*SharedSectionMapper)(std::intptr_t handle) = nullptr;

void * Map_Shared_Section(std::intptr_t handle)
{
	return SharedSectionMapper != nullptr ? SharedSectionMapper(handle) : nullptr;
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

} // namespace Platform
