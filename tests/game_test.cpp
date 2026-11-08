// VERIFIES 0x48ACF0 (Game::GetFloaterGravity). Expected values read off the
// pseudocode: half of [AudioVisual] Gravity.
#include "game/game.h"

#include "rules/rulesclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;

	rules.Gravity = 6;
	Check("even gravity", Game::GetFloaterGravity() == 3.0);
	rules.Gravity = 7;
	Check("odd gravity keeps the half", Game::GetFloaterGravity() == 3.5);
	rules.Gravity = 0;
	Check("no gravity", Game::GetFloaterGravity() == 0.0);
	rules.Gravity = -4;
	Check("negative gravity", Game::GetFloaterGravity() == -2.0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
