// The debug pages (game/debugpages.h), wave 18a.

#include "game/debugpages.h"

#include "platform/window.h"

bool DebugPages::Shown = false;     // 0xABF239
bool DebugPages::Visible = false;   // 0xABF23A
void * DebugPages::Window = nullptr; // 0xABF240

// gamemd 0x5BC400 DebugPages::Hide() (?)
void DebugPages::Hide()
{
	Shown = false;
	if (Window != nullptr) {
		Visible = false;
		Platform::Show_Window(Window, 0); // 0x7E1498; SW_HIDE
	}
}
