#pragma once

// What a test that lets a weapon or warhead type die needs (not a game
// function): the type destructors (0x7730F0, 0x75E510) announce the type's
// expiry, and AbstractClass::AnnounceExpiredPointer (0x7258D0) tells
// RulesClass::Instance, read unchecked. LastingRules() is a rules object
// that is never destroyed, so it outlives the static types a test leaves
// for the exit; UseLastingRules() installs it (at the start of main, and
// again before main returns, after tests that put their own rules back to
// none).

#include "rules/rulesclass.h"

namespace W13a {

inline RulesClass & LastingRules()
{
	static RulesClass * const rules = new RulesClass; // never deleted
	return *rules;
}

inline void UseLastingRules()
{
	RulesClass::Instance = &LastingRules();
}

} // namespace W13a
