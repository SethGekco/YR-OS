// Library Delta 6 (Phobos 0.6, the development line): no 128-unit limit
// on an order; delta6.h.
//
// "Removed the 128 techno limit when executing a command." gamemd queues
// each unit's order (a MegaMission event) on OutList, which holds 128:
// past that EventQueue::Add drops the order, so an order to more than 128
// units reaches only the first 128 (TacticalClass's selection order, top
// of the screen first). A house also carries out at most 256 MegaMission
// orders a frame (EventClass::Execute_DoList's MegaMissionList). From
// Delta 6:
// - in a skirmish or campaign a full OutList hands its events to DoList,
//   as Game::Process_Events does each frame
//   (Performance::Hand_Over_Out_List);
// - in a network game the events of a full OutList wait, in order, in a
//   queue of their own (8,192 at most, DoList's budget of a send); before
//   the frame's NetQueue::Send_Packets they go out first, 128 at a time in
//   further sends the same frame, OutList's newer events after them, so
//   every player carries them out on the frame gamemd would have;
// - every MegaMission order a frame is carried out (MegaMissionList's
//   room, 8,192; Performance::Mega_Mission_Limit).
// Not while a recording plays back (gamemd's drop). The 500 units a player
// can have selected (TacticalSelectables) stay. Modelled: the changelog's
// line alone.
//
// "Raised the 16 nodes limit for planning node mode and the 128 total unit
// limit for a planning order to 256": a path takes 256 nodes
// (Planning::AddOrder; its warning one node before, as gamemd's at 15) and
// a house's planned units with the selection's new ones may be 256
// (Planning::IsWithinPlannerMaximum). The refusals' texts are the mod's.
//
// Before Delta 6 nothing changes.

#include "library/delta6.h"

#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/globals.h"
#include "library/library.h"
#include "library/performance.h"
#include "session/sessionclass.h"

#include <array>
#include <cstring>
#include <deque>

namespace Library {
namespace Delta6 {

namespace {

constexpr std::size_t WaitingRoom = 0x2000;
std::deque<std::array<unsigned char, sizeof(EventClass)>> waiting; // oldest first

bool Local_Game()
{
	int const mode = SessionClass::Instance.GameMode;
	return mode == static_cast<int>(GameMode::Campaign) || mode == static_cast<int>(GameMode::Skirmish);
}

} // namespace

bool Orders_Unlimited()
{
	return In_Series();
}

int Planning_Node_Limit()
{
	return In_Series() ? 256 : 16;
}

int Planner_Maximum()
{
	return In_Series() ? 256 : 0x80;
}

bool Out_List_Full(void const * queue)
{
	EventQueue<128> & out = EventClass::OutList;
	if (!In_Series() || queue != &out || (Unsorted::RecordingFlag & 2) != 0) {
		return false;
	}
	if (Local_Game()) {
		return Performance::Hand_Over_Out_List();
	}
	if (waiting.size() + static_cast<std::size_t>(out.Count) > WaitingRoom) {
		return false; // the room spent: gamemd's drop
	}
	while (out.Count != 0) {
		std::array<unsigned char, sizeof(EventClass)> event;
		std::memcpy(event.data(), out.List[out.Head], event.size());
		waiting.push_back(event);
		out.Next();
	}
	return true;
}

void Send_Waiting_Orders(void * manager, char * buffer, int maxlen)
{
	if (waiting.empty()) {
		return;
	}
	EventQueue<128> & out = EventClass::OutList;
	// OutList's events are newer than the waiting ones: they go after them.
	while (out.Count != 0) {
		std::array<unsigned char, sizeof(EventClass)> event;
		std::memcpy(event.data(), out.List[out.Head], event.size());
		waiting.push_back(event);
		out.Next();
	}
	for (;;) {
		while (out.Count < 128 && !waiting.empty()) {
			out.Add(*reinterpret_cast<EventClass const *>(waiting.front().data()));
			waiting.pop_front();
		}
		if (waiting.empty()) {
			return; // the frame's own send takes the rest
		}
		int const before = out.Count;
		int const sent = NetQueue::Send_Packets(manager, buffer, maxlen, Game::Network::MaxAhead, NetQueue::MySent);
		NetQueue::MySent = static_cast<unsigned short>(NetQueue::MySent + sent);
		if (out.Count >= before) {
			return; // nothing went (DoList's budget spent): the next frame
		}
	}
}

int Waiting_Orders()
{
	return static_cast<int>(waiting.size());
}

void Reset_Orders()
{
	waiting.clear();
}

} // namespace Delta6
} // namespace Library
