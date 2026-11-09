#pragma once

// A techno's experience as a single float: rookie below 1.0, veteran from
// 1.0, elite from 2.0. Names from YRpp's TechnoClass.h. Converted from gamemd
// 0x74FF90 / 0x750010 / 0x750090 / 0x7500B0; the neighbors that add
// experience (0x74FF50, 0x7500E0) do float arithmetic in the game's
// truncating mode and wait for the project's float policy.
struct VeterancyStruct
{
	// A rookie (0.0).
	VeterancyStruct();
	// A given experience (no counterpart in the executable; for tests and
	// the loading path).
	explicit VeterancyStruct(float value) : Veterancy(value) {}

	bool IsVeteran() const;   // 1.0 <= Veterancy < 2.0
	bool IsElite() const;     // Veterancy >= 2.0

	// Sets 1.0 (or 0.0 when `yes` is false).
	void SetVeteran(bool yes);
	// Sets 2.0 (or 0.0 when `yes` is false).
	void SetElite(bool yes);

	float Veterancy;  // +0x00
};
