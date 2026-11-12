#include "platform/keyboard.h"

namespace Platform {

short Keyboard_AsyncStates[256] = {};
int Keyboard_SwapButtons = 0;

short Keyboard_GetAsyncKeyState(int key)
{
	if (key < 0 || key > 255) {
		return 0;
	}
	return Keyboard_AsyncStates[key];
}

int Keyboard_GetSwapButtonMetric()
{
	return Keyboard_SwapButtons;
}

} // namespace Platform
