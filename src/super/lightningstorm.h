#pragma once

// The lightning storm superweapon's running state (YRpp SuperClass.h,
// class LightningStorm): a set of globals and the static functions on
// them. Only the fields the converted functions touch are declared.
class LightningStorm
{
public:
	static bool Active;      // 0xA9FAB4  a storm is under way
	static int Deferment;    // 0xA9FAB8  frames until a requested storm starts
	static bool TimeToEnd;   // 0xA9FAD0  the storm has been asked to stop

	// Asks a running storm to stop (nothing when none runs).
	static void RequestStop();

	// A storm is running or one is pending.
	static bool HasDeferment();

	// (?) Active; a tiny getter the executable reaches through 15 callers.
	// Named by behavior.
	static bool IsActive();
};
