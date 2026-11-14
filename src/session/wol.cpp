#include "session/wol.h"

#include "session/sessionclass.h"

unsigned WOL::GameFlags = 0; // 0xB76B30

// gamemd 0x77D970 WOL::IsTeamLockedGame() (?)
bool WOL::IsTeamLockedGame()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return ((GameFlags >> 8) & 1) != 0;
}
