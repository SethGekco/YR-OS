#include "platform/dialogcontrol.h"

namespace Platform {

int (*DialogControlIdHandler)(void * window) = nullptr;

int Get_Dialog_Control_Id(void * window)
{
	return DialogControlIdHandler != nullptr ? DialogControlIdHandler(window) : 0;
}

} // namespace Platform
