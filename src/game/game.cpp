#include "game/game.h"

#include "game/globals.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"

#include <cstdlib>

namespace Game {

// gamemd 0x48ACF0 Game::GetFloaterGravity()
double GetFloaterGravity()
{
	return static_cast<double>(RulesClass::Instance->Gravity) * 0.5;
}

// gamemd 0x48ACE0 Game::GetExplosionZAdjust(CoordStruct) (?)
int GetExplosionZAdjust(CoordStruct coords)
{
	(void)coords; // mov eax, -15; ret
	return -15;
}

// gamemd 0x544FF0 Game::AlwaysFalse() (?)
bool AlwaysFalse()
{
	return false;
}

// gamemd 0x6BEC50 Game::Exit(int) (?)
void Exit(int code)
{
	std::exit(code); // 0x7CBDDC
}

// pending 0x6BEC60 Game::ShutDown() (?)
void ShutDown()
{
	Pending::Call<void>(0x6BEC60);
}

} // namespace Game

// gamemd 0x4093B0 Game::AudioGetTime()
unsigned long long Game::AudioGetTime()
{
	// A 64-bit result (edx:eax) from the installed clock; nothing installed
	// answers 0.
	if (AudioGetTimeCallback != nullptr) {
		return AudioGetTimeCallback();
	}
	return 0;
}

#include "platform/cpu.h"

#include <cstring>

// gamemd 0x4E6150 Game::IdentifyProcessor(int *, bool *, char *, int) (?)
void Game::IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size)
{
	*hasMMX = CPU::DetectMMX();
	CPU::DetectCMOV();
	*family = static_cast<signed char>(CPU::Family); // movsx
	if (vendor != nullptr) {
		std::strncpy(vendor, CPU::Vendor, static_cast<std::size_t>(size));
	}
}
