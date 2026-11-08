#pragma once

// The loading screen between the menu and a scenario (global instance at
// 0xAC4F58). Only the field the converted accessors touch is declared; names
// from YRpp's ProgressScreenClass.h. Converted from gamemd 0x642B10 /
// 0x642B20.
class ProgressScreenClass
{
public:
	// The side whose loading art is shown (the campaign's in single player).
	void SetSide(int side);
	int GetSide() const;

	int PlayerSide;  // +0x80
};
