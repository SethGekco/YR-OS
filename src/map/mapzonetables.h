#pragma once

#include "map/mapclass.h"
#include "runtime/fixes.h"

#include <new>

// Not a game function: a zone connection table as MapClass::One_Time
// (0x565800) and MouseClass::Load (0x5BDF70) make it, in line in both:
// 0x100 buckets (new[], each default-constructed with growth 10, then set
// to 20), the hash function (MapClass::ZoneConnectionHash, 0x56CB80) and
// the table's growth step 20. Null when the table cannot be had; when its
// buckets cannot be had, each bucket's growth step is written through the
// null block as in the executable (FIX MapZoneTableNoBuckets, noted at
// MapClass::One_Time).
namespace MapZoneTables {

template<class V>
HashTable<unsigned, V> * Make()
{
	auto * const table = new (std::nothrow) HashTable<unsigned, V>; // 0x7C8E17, 0x10 bytes
	if (table == nullptr) {
		return nullptr;
	}
	table->BucketHashFunction = &MapClass::ZoneConnectionHash; // +0x04; 0x56CB80
	table->BucketCount = 0x100;                                 // +0x08
	table->BucketGrowthStep = 0x14;                             // +0x0C
	table->Buckets = new (std::nothrow) DynamicVectorClass<HashObject<unsigned, V>>[0x100]; // 0x1804 bytes
	if constexpr (Fixes::Enabled) {
		if (table->Buckets == nullptr) { // FIX MapZoneTableNoBuckets (written through null)
			return table;
		}
	}
	for (int i = 0; i < table->BucketCount; ++i) {
		table->Buckets[i].CapacityIncrement = 0x14; // +0x14, unchecked
	}
	return table;
}

} // namespace MapZoneTables
