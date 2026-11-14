// The game's main loop (see game/mainloop.h), wave 16b, middle range.

#include "game/mainloop.h"

int Game::SpecialDialog = 0; // 0xA8EDA0
bool Game::InMainLoop = false; // 0xABCD58

// gamemd 0x55CBF0 Game::IsInMainLoop() (?)
bool Game::IsInMainLoop()
{
	return InMainLoop;
}

// 0x55CC00, not in the ledger (no marker)
void Game::EnterMainLoop()
{
	InMainLoop = true;
}

// 0x55CC10, not in the ledger (no marker)
void Game::LeaveMainLoop()
{
	InMainLoop = false;
}
