#include "house/unittrackerclass.h"

#include "platform/byteorder.h"

// gamemd 0x748FD0 UnitTrackerClass::UnitTrackerClass()
UnitTrackerClass::UnitTrackerClass()
{
	UnitCount = Capacity;
	// The original loops `i < UnitCount` and re-reads UnitCount each round.
	for (int i = 0; i < UnitCount; ++i) {
		UnitTotals[i] = 0;
	}
	InNetworkFormat = 0;
}

// gamemd 0x749010 UnitTrackerClass::~UnitTrackerClass()
UnitTrackerClass::~UnitTrackerClass()
{
}

// gamemd 0x749020 UnitTrackerClass::IncrementUnitCount(int index)
void UnitTrackerClass::IncrementUnitCount(int index)
{
	// Quirk: only the upper bound is checked in the original; a negative
	// index would write before the array (memory-unsafe), so it is refused.
	if (index >= 0 && index < UnitCount) {
		++UnitTotals[index];
	}
}

// gamemd 0x749060 UnitTrackerClass::PopulateUnitCount(int count)
void UnitTrackerClass::PopulateUnitCount(int count)
{
	UnitCount = Capacity;
	for (int i = 0; i < UnitCount; ++i) {
		UnitTotals[i] = 0;
	}
	UnitCount = count;
}

// gamemd 0x7490A0 UnitTrackerClass::GetUnitCount() const
int UnitTrackerClass::GetUnitCount() const
{
	int total = 0;
	for (int i = 0; i < UnitCount; ++i) {
		total += UnitTotals[i];
	}
	return total;
}

// gamemd 0x7490C0 UnitTrackerClass::GetArray() const
int const * UnitTrackerClass::GetArray() const
{
	return UnitTotals;
}

// gamemd 0x7490D0 UnitTrackerClass::ClearUnitCount()
void UnitTrackerClass::ClearUnitCount()
{
	for (int i = 0; i < UnitCount; ++i) {
		UnitTotals[i] = 0;
	}
}

// gamemd 0x749100 UnitTrackerClass::ToNetworkFormat()
void UnitTrackerClass::ToNetworkFormat()
{
	if (InNetworkFormat == 0) {
		for (int i = 0; i < UnitCount; ++i) {
			UnitTotals[i] = static_cast<int>(Platform_SwapBytes32(static_cast<unsigned>(UnitTotals[i])));
		}
	}
	InNetworkFormat = 1;
}

// gamemd 0x749150 UnitTrackerClass::ToPCFormat()
void UnitTrackerClass::ToPCFormat()
{
	if (InNetworkFormat != 0) {
		for (int i = 0; i < UnitCount; ++i) {
			UnitTotals[i] = static_cast<int>(Platform_SwapBytes32(static_cast<unsigned>(UnitTotals[i])));
		}
	}
	InNetworkFormat = 0;
}

// gamemd 0x749040 UnitTrackerClass::DecrementUnitCount(int index)
void UnitTrackerClass::DecrementUnitCount(int index)
{
	// The original only checks the upper bound.
	if (index >= 0 && index < UnitCount) {
		--UnitTotals[index];
	}
}
