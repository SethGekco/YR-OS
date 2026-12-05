#include "game/fatal.h"

#include "game/debugpages.h"
#include "game/game.h"
#include "runtime/fixes.h"

#include <cstdarg>
#include <cstdio>

char FatalText[0x540] = {}; // 0x87BF90

// gamemd 0x54A8C0 Fatal(char const *, ...) (?)
void Fatal(char const * format, ...)
{
	Game::ShutDown(); // 0x6BEC60
	std::va_list args;
	va_start(args, format);
	std::vsnprintf(FatalText, sizeof FatalText, format, args); // 0x7CB302 on 0x87BF90
	va_end(args);
	DebugPage * const page = DebugPages::Page(4); // 0x5BC450 (ECX 4)
	if constexpr (Fixes::Enabled) {
		// FIX FatalPrintsText: the executable prints `format` with no
		// arguments of its own (its Printf reads the return address, the
		// format and the arguments from the stack as the values); this
		// prints the formatted text.
		DebugPage::Printf(page, "%s", FatalText);
	} else {
		DebugPage::Printf(page, format); // 0x5BD1F0
	}
	Game::Exit(1); // 0x6BEC50, a jump
}
