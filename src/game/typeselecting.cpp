#include "game/typeselecting.h"

namespace Game {

bool TypeSelecting = false;

// gamemd 0x732D00 Game::IsTypeSelecting()
bool IsTypeSelecting()
{
	return TypeSelecting;
}

} // namespace Game
