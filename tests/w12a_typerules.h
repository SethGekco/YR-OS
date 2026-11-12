#pragma once

// Type destructors are real (OverlayTypeClass's, 0x5FEF30, since wave 12a):
// they announce the type through AbstractClass::AnnounceExpiredPointer,
// which tells RulesClass::Instance. A test that makes types calls this at
// the start of main: when no rules are installed it installs an object
// that is never destroyed, so types that go after main returns (static
// ones) still find it. A test that installs rules of its own afterwards
// puts back what it found, never null, while types still live.
#include "rules/rulesclass.h"

inline void RulesToTheEnd()
{
	if (RulesClass::Instance == nullptr) {
		RulesClass::Instance = new RulesClass;
	}
}
