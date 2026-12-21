// Library Performance (YR OS's own plugin): more units at once; library/
// performance.h.
//
// RA2MD.INI [Performance] UnitLimit= (4,096; 0 or less: the original's
// limits; otherwise 500 to 8,192), in a skirmish or campaign game (Local):
// - the objects on screen that can be selected (TacticalClass::
//   AddSelectable's list, the original's 500): band boxes, type selection
//   and the clicks read only that list, filled as the map is drawn (top to
//   bottom), so past 500 the lower part of the screen could not be picked;
// - the orders sent in one frame (EventClass::OutList, the original's 128,
//   the rest dropped without a word: the units past the 128th did not
//   move): a full OutList hands its events to DoList first, as
//   Game::Process_Events does each frame in these games, so none is lost
//   short of DoList's 16,384;
// - the MegaMission orders a house carries out in one frame
//   (EventClass::MegaMissionList, the original's 256, the rest dropped):
//   the list holds 8,192 in YR OS's own build, and UnitLimit= of them are
//   kept. Their grouping (Group_MegaMissions) takes them all as one group.
// The engine has no other limit on how many units move or follow orders
// at the same time: these three were what stopped them.
//
// Network games keep the original's 500, 128 and 256: every player's
// computer must carry out the same orders, and a player on the original
// game drops what this one would keep. A recording played back keeps its
// own events (OutList is not handed on then, as Process_Events does not).

#include "library/performance.h"

#include "library/delta6.h"

#include "event/eventclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "tactical/tacticalclass.h"

namespace Library {
namespace Performance {

namespace {

constexpr int DefaultUnitLimit = 4096;
constexpr int OriginalSelectables = 500;
constexpr int OriginalMegaMissions = 256;
// The lists' room in YR OS's own build (tacticalclass.h, eventclass.h).
constexpr int SelectableRoom = static_cast<int>(sizeof(TacticalClass::TacticalSelectables) / sizeof(TacticalSelectableStruct));
constexpr int MegaMissionRoom = static_cast<int>(sizeof(EventClass::MegaMissionList.Timings) / sizeof(unsigned));

int unitLimit = DefaultUnitLimit; // 0: the original's

// Whether this game's limits are raised.
bool Raised()
{
	return unitLimit > 0 && Local();
}

int Clamp(int value, int low, int high)
{
	return value < low ? low : (value > high ? high : value);
}

} // namespace

void Read_Unit_Limit(INIClass & ini)
{
	int const limit = ini.ReadInteger("Performance", "UnitLimit", DefaultUnitLimit);
	unitLimit = limit <= 0 ? 0 : Clamp(limit, OriginalSelectables, SelectableRoom);
}

void Reset_Units()
{
	unitLimit = DefaultUnitLimit;
}

int Unit_Limit()
{
	return unitLimit;
}

int Selectable_Limit()
{
	return Raised() ? Clamp(unitLimit, OriginalSelectables, SelectableRoom) : OriginalSelectables;
}

int Mega_Mission_Limit()
{
	if (Delta6::Orders_Unlimited()) {
		return MegaMissionRoom; // LIBRARY Delta6: every order (Phobos 0.6)
	}
	return Raised() ? Clamp(unitLimit, OriginalMegaMissions, MegaMissionRoom) : OriginalMegaMissions;
}

bool Out_List_Full(void const * queue)
{
	EventQueue<128> & out = EventClass::OutList;
	if (queue != &out || !Raised() || (Unsorted::RecordingFlag & 2) != 0) {
		return false;
	}
	return Hand_Over_Out_List();
}

bool Hand_Over_Out_List()
{
	EventQueue<128> & out = EventClass::OutList;
	// Game::Process_Events's hand-over: each event's IsExecuted bit
	// cleared, appended to DoList with the time, taken off OutList.
	while (out.Count != 0) {
		out.List[out.Head][1] &= 0xFE;
		if (!EventClass::DoList.Add(out[out.Head])) {
			break; // DoList full: OutList keeps the rest
		}
		out.Next();
	}
	return out.Count < 128;
}

} // namespace Performance
} // namespace Library
