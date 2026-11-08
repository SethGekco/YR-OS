#pragma once

#include "runtime/timer.h"

// A counter that steps on a timer (YRpp StageClass.h): animation frames,
// production progress. Only the layout is declared; the functions that use
// it (FactoryClass) inline their own handling of it. Its own methods are
// inline in YRpp and have no addresses.
struct StageClass
{
	int Value = 0;           // +0x00  the current stage
	bool HasChanged = false; // +0x04  set when the last update stepped
	CDTimerClass Timer;      // +0x08
	int Rate = 0;            // +0x14  frames per step
	int Step = 1;            // +0x18  added to Value per step
};
