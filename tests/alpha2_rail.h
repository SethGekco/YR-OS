#pragma once

// Library Alpha 2's rail bridges (TrainBridgeSet, src/library/alpha2.h) for
// the bridge tests: the library chosen and the theater's rail set placed at
// a tile, as IsometricTileTypeClass::LoadTiles does it for a theater INI
// with [General] TrainBridgeSet=; and a rail bridge in hand for a scope.

#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"

namespace Alpha2Rail {

// Alpha 2 chosen with its rail set's first tile at `first` (-1: none).
inline void Choose(int first)
{
	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	CCINIClass ini;
	ini.WriteString("General", "TrainBridgeSet", "7");
	Library::Alpha2::Read_Theater_Sets(ini);
	if (first != -1) {
		Library::Alpha2::Place_Theater_Set(7, first);
	}
}

// A rail bridge in hand while the scope lasts (the concrete functions then
// work on the rail set and lay the rail overlays).
struct InHand
{
	explicit InHand(bool rail = true) { Library::Alpha2::Push_Rail_Work(rail); }
	~InHand() { Library::Alpha2::Pop_Rail_Work(); }
	InHand(InHand const &) = delete;
	InHand & operator=(InHand const &) = delete;
};

} // namespace Alpha2Rail
