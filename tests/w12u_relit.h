#pragma once

// Not a game function: watches ScenarioClass::UpdateCellLighting (0x4AE4C0),
// the walk over the map's cells that ScenarioClass::RecalcLighting ends
// with, through one cell of the walk. CellClass::UpdateCellLighting
// (0x484680) leaves a cell's Intensity_Normal (+0x10A) between 0 and 2000,
// so a probe cell marked with 0xBEEF shows whether the walk ran since the
// last look. The probe's own value is given back at the end.
//
// The walk needs a map: MapClass::Instance's cells (the wave 10a world's
// MapRect 4 x 11 walks 84 of its cells, (5, 5) among them).

#include "cell/cellclass.h"

struct CellsRelit
{
	static constexpr unsigned short Mark = 0xBEEF;

	explicit CellsRelit(CellClass & probe) : Probe(probe), Saved(probe.Intensity_Normal)
	{
		Probe.Intensity_Normal = Mark;
	}
	~CellsRelit() { Probe.Intensity_Normal = Saved; }
	CellsRelit(CellsRelit const &) = delete;
	CellsRelit & operator=(CellsRelit const &) = delete;

	// The walks seen so far: one more each time the probe was found relit
	// since the last look (the probe is marked again).
	int Count()
	{
		if (Probe.Intensity_Normal != Mark) {
			++Seen;
			Probe.Intensity_Normal = Mark;
		}
		return Seen;
	}

	// Starts the count again.
	void Reset()
	{
		Count();
		Seen = 0;
	}

	CellClass & Probe;
	unsigned short Saved;
	int Seen = 0;
};
