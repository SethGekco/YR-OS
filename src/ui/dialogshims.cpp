#include "ui/dialogshims.h"

#include <chrono>

namespace Platform {

unsigned (*TickCountHandler)() = nullptr;
int (*WindowEnabledHandler)(void * window) = nullptr;
int (*ValidateRectHandler)(void * window, void const * rect) = nullptr;
int (*ClassNameHandler)(void * window, char * buffer, int size) = nullptr;

unsigned Get_Tick_Count()
{
	if (TickCountHandler != nullptr) {
		return TickCountHandler();
	}
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
}

int Is_Window_Enabled(void * window)
{
	return WindowEnabledHandler != nullptr ? WindowEnabledHandler(window) : 1;
}

int Validate_Rect(void * window, void const * rect)
{
	return ValidateRectHandler != nullptr ? ValidateRectHandler(window, rect) : 1;
}

int Get_Class_Name(void * window, char * buffer, int size)
{
	if (ClassNameHandler != nullptr) {
		return ClassNameHandler(window, buffer, size);
	}
	if (buffer != nullptr && size > 0) {
		buffer[0] = '\0';
	}
	return 0;
}

} // namespace Platform
