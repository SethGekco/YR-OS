#pragma once

// The ore a harvester or refinery holds: one float per Tiberium type (the
// game has four). Names from YRpp's AbstractClass.h (struct StorageClass).
// Converted from gamemd 0x6C9600 / 0x6C9650 / 0x6C9680 / 0x6C9690 / 0x6C96B0
// and the members after them.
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

	// Removes `amount` from one type, or all of it when less is held (the
	// original computes held - held for that case, so a NaN stays NaN; an
	// unordered comparison takes that case too). Returns what was removed:
	// `amount`, or what was held when that was less (the value the
	// original leaves on the x87 stack; HouseClass::TakeMoney reads it).
	float RemoveAmount(float amount, int index);

	// (?) The first type with something held (amount > 0), or -1 when
	// nothing is. Named by behavior.
	int FirstUsedSlot() const;

	// Sum over the types held (amount > 0) of amount * TiberiumClass Value,
	// truncated to a whole number after every type.
	int GetTotalValue() const;

	// (?) Adds every amount of `other` to this storage and writes the new
	// contents to `result` (the copy the executable returns by value).
	// Returns `result`. Named by behavior.
	StorageClass * Add(StorageClass * result, StorageClass const * other);

	// (?) Takes every amount of `other` off this storage (an amount may go
	// below zero: nothing is clamped) and writes the new contents to
	// `result` (the copy the executable returns by value). Returns
	// `result`. Named by behavior; HouseClass::RegisterLoss takes a lost
	// object's ore off the house's with it.
	StorageClass * Subtract(StorageClass * result, StorageClass const * other);

	// (?) This storage plus `other`, amount by amount, written to `result`
	// (the copy the executable returns by value); this storage is left as
	// it is. Returns `result`. No caller in the executable. Named by
	// behavior (Add without the store).
	StorageClass * Sum(StorageClass * result, StorageClass const * other) const;

	// (?) This storage less `other`, amount by amount (nothing clamped),
	// written to `result`; this storage is left as it is. Returns
	// `result`. No caller in the executable. Named by behavior.
	StorageClass * Difference(StorageClass * result, StorageClass const * other) const;

	float Tiberiums[TiberiumCount];  // +0x00 YRpp: Tiberium1 .. Tiberium4
};
static_assert(sizeof(StorageClass) == 0x10);
