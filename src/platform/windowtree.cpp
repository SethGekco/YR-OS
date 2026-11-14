#include "platform/windowtree.h"

namespace Platform {

void * (*ParentHandler)(void * window) = nullptr;
int (*WindowVisibleHandler)(void * window) = nullptr;

void * Get_Parent(void * window)
{
	return ParentHandler != nullptr ? ParentHandler(window) : nullptr;
}

int Is_Window_Visible(void * window)
{
	return WindowVisibleHandler != nullptr ? WindowVisibleHandler(window) : 0;
}

} // namespace Platform
