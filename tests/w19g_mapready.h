#pragma once

// The map object (MouseClass::Instance) ready for its writer, MouseClass::
// Save (0x5BE6D0, real since wave 19g), in tests that save a game: the
// passability array and the 13 MovementZones arrays a loaded map has
// (non-null, nothing in them: the save stream refuses a null buffer, even
// for no bytes), the counts of both 0. The cells are the test's (a writer
// walks them: W15aMap::NoCells gives a map without cells). Saved() is
// what the writer puts out on its own.

#include "map/mouseclass.h"

#include <new>
#include <vector>

namespace W19gMap {

// A stream that keeps what is written; reads fail.
struct Tape final : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(static_cast<int>(0x80004005u)); }
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const at = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), at, at + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Data;
};

struct Ready
{
	Ready()
	{
		MapClass & map = MouseClass::Instance;
		SavedPassability = map.LevelAndPassability;
		SavedCellCount = map.ValidMapCellCount;
		SavedZoneCount = map.somecount_4C;
		Passability = static_cast<CellLevelPassabilityStruct *>(::operator new(sizeof(CellLevelPassabilityStruct)));
		map.LevelAndPassability = Passability;
		map.ValidMapCellCount = 0;
		map.somecount_4C = 0;
		for (int i = 0; i < 13; ++i) {
			SavedZones[i] = map.MovementZones[i];
			Zones[i] = new unsigned short[1];
			map.MovementZones[i] = Zones[i];
		}
	}

	~Ready()
	{
		MapClass & map = MouseClass::Instance;
		if (map.LevelAndPassability == Passability) {
			::operator delete(Passability);
			map.LevelAndPassability = SavedPassability;
		}
		map.ValidMapCellCount = SavedCellCount;
		map.somecount_4C = SavedZoneCount;
		for (int i = 0; i < 13; ++i) {
			if (map.MovementZones[i] == Zones[i]) {
				delete[] Zones[i];
				map.MovementZones[i] = SavedZones[i];
			}
		}
	}

	Ready(Ready const &) = delete;
	Ready & operator=(Ready const &) = delete;

	CellLevelPassabilityStruct * Passability = nullptr;
	unsigned short * Zones[13] = {};
	CellLevelPassabilityStruct * SavedPassability = nullptr;
	unsigned short * SavedZones[13] = {};
	int SavedCellCount = 0;
	int SavedZoneCount = 0;
};

// The bytes the map's writer puts out now. It is run twice: the first
// leaves the cell walk's words (+0x10C .. +0x118, which the image holds and
// the walk after it changes) as every later save finds them.
inline std::vector<unsigned char> Saved()
{
	Tape first;
	MouseClass::Instance.Save(&first);
	Tape second;
	MouseClass::Instance.Save(&second);
	return second.Data;
}

} // namespace W19gMap
