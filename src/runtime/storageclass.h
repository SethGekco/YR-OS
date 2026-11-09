#pragma once

// The ore a harvester or refinery holds: one float per Tiberium type (the
// game has four). Names from YRpp's AbstractClass.h (struct StorageClass).
// Converted from gamemd 0x6C9600 / 0x6C9650 / 0x6C9680 / 0x6C9690 / 0x6C96B0.
//
// Float policy: the original runs these on the x87 with the game's
// truncating rounding mode; the C++ uses the host's. Results differ only in
// the last bit of an inexact sum, never for the whole and half amounts the
// game stores.
struct StorageClass
{
	static int const TiberiumCount = 4;

	// Nothing held.
	StorageClass();

	// The amounts summed, truncated to a whole number after every addition
	// (the original keeps the running total in an int).
	float GetTotalAmount() const;

	// The amount of one type; the index is not checked.
	float GetAmount(int index) const;

	// Adds `amount` to one type.
	void AddAmount(float amount, int index);

	// Removes `amount` from one type, or all of it when less is held. The
	// original computes amount - amount for that case, so a NaN stays NaN.
	void RemoveAmount(float amount, int index);

	// Sum over the types held (amount > 0) of amount * TiberiumClass Value,
	// truncated to a whole number after every type.
	int GetTotalValue() const;

	float Tiberiums[TiberiumCount];  // +0x00 YRpp: Tiberium1 .. Tiberium4
};
static_assert(sizeof(StorageClass) == 0x10);
