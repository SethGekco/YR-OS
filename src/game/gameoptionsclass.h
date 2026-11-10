#pragma once

// The player's game options (YRpp GameOptionsClass.h; the instance at
// 0xA8EB60). Only the leading fields are declared; the rest (screen sizes,
// volumes, keys) comes with the functions that read them. Converted from
// gamemd 0x5FB2E0.
class GameOptionsClass
{
public:
	// How many frames one step of an animation of `rate` lasts at the
	// current game speed: 0 for rate 0, the table at 0x832D0C for rates 1
	// to 4, and rate * 8 / (GameSpeed + 1) above.
	int GetAnimSpeed(int rate) const;

	static GameOptionsClass Instance; // 0xA8EB60

	int GameSpeed = 0;       // +0x00
	int Difficulty = 0;      // +0x04
	int CampDifficulty = 0;  // +0x08
	int ScrollMethod = 0;    // +0x0C
	int ScrollRate = 0;      // +0x10
	bool AutoScroll = false; // +0x14
	int DetailLevel = 0;     // +0x18
};
