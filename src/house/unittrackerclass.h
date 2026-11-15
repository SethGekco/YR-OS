#pragma once

// Per-house counters of units built, killed, lost and so on, one int per
// type index, kept in network byte order while a multiplayer game sends them
// around. Names from YRpp's HouseClass.h (class UnitTrackerClass). Converted
// from gamemd 0x748FD0 / 0x749020 / 0x749060 / 0x7490A0 / 0x7490C0 /
// 0x7490D0 / 0x749100 / 0x749150 / 0x749040 / 0x749010.
class UnitTrackerClass
{
public:
	static int const Capacity = 0x200;

	// Zeroes all Capacity counters; UnitCount is Capacity.
	UnitTrackerClass();

	// Does nothing (a lone ret).
	~UnitTrackerClass();

	// Adds one to counter `index` when it is below UnitCount. The original
	// has no lower bound; a negative index is refused here because it would
	// write in front of the object.
	void IncrementUnitCount(int index);

	// Takes one from counter `index` when it is below UnitCount; the same
	// lower bound as IncrementUnitCount.
	void DecrementUnitCount(int index);

	// Zeroes all Capacity counters and sets UnitCount to `count`.
	void PopulateUnitCount(int count);

	// The sum of the first UnitCount counters.
	int GetUnitCount() const;

	// The counters.
	int const * GetArray() const;

	// Zeroes the first UnitCount counters.
	void ClearUnitCount();

	// Byte-swaps the first UnitCount counters unless already swapped; sets
	// InNetworkFormat either way. ToPCFormat is the reverse.
	void ToNetworkFormat();
	void ToPCFormat();

	int UnitTotals[Capacity];  // +0x000
	int UnitCount;             // +0x800 counters in use
	int InNetworkFormat;       // +0x804 BOOL
};
static_assert(sizeof(UnitTrackerClass) == 0x808);
