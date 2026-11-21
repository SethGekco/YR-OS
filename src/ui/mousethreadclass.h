#pragma once

// The mouse thread's block (YRpp Unsorted.h: class MouseThreadClass at
// Game::MouseThread, 0xB78138, 0x24 bytes; its names). The mouse thread's
// start (0x7B84F0, not converted) clears it and hands it to the thread
// (0x7B8610) as its parameter; WWMouseClass::StopMouseThread asks the
// thread to end through it.
struct MouseThreadClass
{
	int IsInactive = 0;                 // +0x00  set to ask the thread to end
	int CallCount = 0;                  // +0x04
	int IsStopped = 0;                  // +0x08  set by the thread as it ends
	int field_C = 0;                    // +0x0C
	unsigned long long Interval = 0;    // +0x10  (the start: 0x10)
	int IsThreadCalled = 0;             // +0x18
	void * ThreadHandle = nullptr;      // +0x1C
	unsigned ThreadID = 0;              // +0x20
};

namespace Game {

extern MouseThreadClass MouseThread; // 0xB78138

} // namespace Game
