// The frame's events executed (wave 19a, network pass): EventClass::
// Execute_DoList and the MegaMission queue it fills.

#include "event/eventclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "runtime/timer.h"
#include "session/netsharehouses.h"
#include "session/sessionclass.h"
#include "target/targetclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "ui/wwmessagebox.h"

#include <cstring>

// The initializer as OutList's (Count, Head, Tail and each event's first
// byte zeroed).
// gamemd 0x4E7F00 EventClass::MegaMissionList initializer (?)
EventQueue<Library::Points ? 0x2000 : 0x100> EventClass::MegaMissionList;
unsigned EventClass::MegaMissionTargetNum[8 * 8] = {};
EventTarget EventClass::MegaMissionTargets[8 * 8][128] = {};

namespace {

// MegaMissionList's ring (0xFF: 256 slots; LIBRARY Performance: 8,192 in
// YR OS's own build).
int const MegaMask = Library::Points ? 0x1FFF : 0xFF;

// The source file name the string table lookups pass (0x8374A0).
char const QueueSource[] = "D:\\ra2mdpost\\Queue.CPP";

// The event at `slot` of a queue, to execute or mark.
template<int Size>
EventClass & At(EventQueue<Size> & queue, int slot)
{
	return *reinterpret_cast<EventClass *>(queue.List[slot]);
}

// The executed mark: bit 0 of the byte at +0x01 (IsExecuted), tested and
// set (or) as a bit.
bool Executed(EventClass const & event)
{
	return (reinterpret_cast<unsigned char const *>(&event)[1] & 1) != 0;
}

void Mark_Executed(EventClass & event)
{
	reinterpret_cast<unsigned char *>(&event)[1] |= 1;
}

// The connection manager's slot 4 (Num_Connections) and slot 6
// (Connection_Index). The executable calls them through the table of the
// manager it is given; its one caller with a manager
// (Game::Process_Network_Events) passes the game's IPX manager in a LAN or
// Internet game and the null-modem one otherwise, neither polymorphic here,
// so the call goes to the one passed.
int Manager_Num_Connections(void * manager)
{
	if (manager == &IPXManagerClass::Instance) {
		return IPXManagerClass::Instance.Num_Connections();
	}
	return NullModemClass::Instance.Num_Connections();
}

int Manager_Connection_Index(void * manager, int id)
{
	if (manager == &IPXManagerClass::Instance) {
		return IPXManagerClass::Instance.Connection_Index(id);
	}
	return NullModemClass::Instance.Connection_Index(id);
}

// A house whose player left a recorded game played back becomes a
// computer house (RecordingFlag 2; 0x64C9F0 .. 0x64CAA3): not human, the
// rules' highest IQ, the computer houses allied (HouseClass::AllyAIHouses
// asks no house of its own), named "Computer" (strncpy of 20 into a
// buffer of 21 copied whole) and TXT_COMPUTER (wcsncpy of 21, the last
// character cleared); one player fewer.
void Make_Computer(HouseClass * house)
{
	house->IsHumanPlayer = false;                             // +0x1EC
	house->IQLevel2 = RulesClass::Instance->MaxIQLevels;      // +0x24C; 0x8871E0 +0x1434
	house->AllyAIHouses();                                    // 0x501640
	char name[21];
	std::strncpy(name, "Computer", 20); // 0x7C91D0; 0x824FD8
	name[20] = 0;
	std::memcpy(house->PlainName, name, sizeof(name)); // +0x15FF4
	WideChar const * const text = StringTable::LoadString("TXT_COMPUTER", nullptr, QueueSource, 0x1628); // 0x824FC8
	// wcsncpy (0x7CA422): the text up to 21 characters, the rest zeros.
	int i = 0;
	for (; i < 21 && text[i] != 0; ++i) {
		house->UIName[i] = text[i]; // +0x1602A
	}
	for (; i < 21; ++i) {
		house->UIName[i] = 0;
	}
	house->UIName[20] = 0; // +0x16052
	// "Removing a player" (0x837E04) to the compiled-out log.
	--SessionClass::Instance.MPlayerCount; // 0xA8B54C
}

} // namespace

// gamemd 0x64C380 EventClass::Execute_DoList(int, int, void *, void *, void *) (?)
int EventClass::Execute_DoList(int players, int houseIndex, void * connections, void * table1, void * table2)
{
	(void)players;    // ECX: not read
	(void)houseIndex; // EDX: not read
	CDTimerClass const * const crcWait = static_cast<CDTimerClass const *>(table1);
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const houses = HouseClass::ArrayCount; // 0xA80238, read once
	int const count = DoList.Count;            // 0x8B41F8, read once

	// A timing change's window (Execute's Timing kind): the events due
	// inside it but FrameInfo move to its end (signed comparisons).
	// "DoList: Moving event from frame %d to %d" (0x837F78) goes to the
	// compiled-out log.
	for (int i = 0; i < count; ++i) {
		EventClass & event = At(DoList, (DoList.Head + i) & 0x3FFF); // 0x8B41FC
		int const frame = static_cast<int>(event.Frame);                 // +0x03
		if (event.Type != EventType::FrameInfo && frame > TimingFrame && frame < TimingDeferFrame) { // 0xA8B1F8, 0xA8B1DC
			event.Frame = static_cast<unsigned>(TimingDeferFrame);
		}
	}

	// The leaving host's window (Execute's AboutToExit kind): its Exit
	// events inside it move to its end, and the window closes once the
	// game is past it.
	if (session.unknown_30A0 != 0 && session.unknown_30A4 != 0 && session.unknown_30A8 != -1) { // 0xA8E2D8, DC, E0
		for (int i = 0; i < count; ++i) {
			EventClass & event = At(DoList, (DoList.Head + i) & 0x3FFF);
			int const frame = static_cast<int>(event.Frame);
			if (event.Type == EventType::Exit && event.HouseIndex == session.unknown_30A8 // movsx
				&& frame > session.unknown_30A0 && frame < session.unknown_30A4) {
				event.Frame = static_cast<unsigned>(session.unknown_30A4); // "Moving EXIT event" (0x837F40)
			}
		}
		if (Unsorted::CurrentFrame > session.unknown_30A4) { // 0xA8ED84
			session.unknown_30A0 = 0;
			session.unknown_30A4 = 0;
			session.unknown_30A8 = -1;
		}
	}

	for (int h = 0; h < houses; ++h) {
		HouseClass * const house = HouseClass::ArrayItems[h]; // 0xA8022C, read again for each
		if (house == nullptr || (!house->IsHumanPlayer && !house->IsInPlayerControl)) { // +0x1EC, +0x1ED
			continue;
		}
		for (int j = 0; j < count; ++j) {
			int const slot = (DoList.Head + j) & 0x3FFF;
			EventClass & event = At(DoList, slot);
			int const id = event.HouseIndex; // +0x02, movsx
			int const frame = static_cast<int>(event.Frame);
			int const now = Unsorted::CurrentFrame;
			if (id != house->ArrayIndex || frame > now || Executed(event)) { // +0x30
				continue;
			}
			if (frame < now && event.Type != EventType::FrameInfo && session.GameMode != 0 && session.GameMode != 5) {
				// "Packet received too late" and the event's data, MaxAhead,
				// the frame and FrameSendRate to the compiled-out log; the
				// manager's connection count (slot 4) is asked and dropped
				// (through a null manager in the original when the caller
				// gave none: not asked then). The event stays unmarked.
				if (connections != nullptr) {
					Manager_Num_Connections(connections);
				}
				continue;
			}

			EventType const type = event.Type;
			bool ownOrOther = false; // 0x64C862
			if (type == EventType::Exit) {
				// The house that left: its giver-up flag. The search ends on
				// the first house with the event's index; without one the
				// last house looked at is taken (as the original; the house
				// of this loop always has the index).
				HouseClass * leaver = nullptr;
				for (int c = 0; c < houses; ++c) {
					leaver = HouseClass::ArrayItems[c];
					if (leaver != nullptr && leaver->ArrayIndex == id) {
						leaver->IsGiverUpper = true; // +0x248
						break;
					}
				}
				// The last side standing: an Internet game's results are
				// sent (once); the player who quit sends them too.
				bool askQuit = true;
				if (NetShare::Count_Sides(leaver) == 1) { // 0x5E2BE0
					if (session.GameMode == 4 && !Game::StatisticsSent) { // 0xA8F900
						session.SawCompletion = true;      // 0xA8B8C1
						Game::RegisterGameEndTime();       // 0x6C8820
						Game::SendStatisticsPacket(false); // 0x6C6F50
					} else {
						askQuit = false;
					}
				}
				if (askQuit && session.GameMode == 4 && !Game::StatisticsSent && HouseClass::CurrentPlayer != nullptr
					&& HouseClass::CurrentPlayer == leaver) {
					// "Sending game results because I quit" (0x837E58).
					Game::SendStatisticsPacket(false);
				}
				// The original asks MarkGameOver of a null house when the
				// last one looked at is empty; nothing then.
				if (NetShare::Count_Human_Players(leaver) == 0 && leaver != nullptr) { // 0x5E2BA0
					leaver->MarkGameOver(); // 0x4FC980
				}
				ownOrOther = true;
			} else if (type == EventType::Options || type == EventType::PageUser) {
				ownOrOther = true;
			} else if (type == EventType::FrameInfo) {
				// The sender's check value of the frame against this
				// computer's, once the caller's wait (a frame countdown,
				// when given) is over.
				if (crcWait != nullptr && crcWait->GetTimeLeft() != 0) {
					Mark_Executed(event);
					continue;
				}
				if (frame == now) {
					unsigned const delay = event.FrameInfo.Delay; // +0x0D; always below 0x100
					unsigned const crc = LatestFramesCRC[(static_cast<unsigned>(frame) - delay) & 0xFF]; // 0xB04474
					if (crc != event.FrameInfo.CRC) { // +0x07
						if (Game::EnableMPSyncDebug) { // 0xB04880
							for (int s = 0; s < 0x100; ++s) {
								Print_CRCs_All_Players(s & 0xFF, &event); // 0x6516F0
							}
						} else {
							Print_CRCs_Current_Player(&event); // 0x64DEA0
						}
						++session.Suspended; // 0xA8DAB4
						WWMessageBox box(u" ");  // the caption at 0x82083C
						WideChar const * const stop = StringTable::LoadString("TXT_STOP", nullptr, QueueSource, 0x165B); // 0x837DF8
						WideChar const * const message =
							StringTable::LoadString("TXT_OUT_OF_SYNC", nullptr, QueueSource, 0x165A); // 0x837DE8
						box.Process(message, stop, nullptr, nullptr, false); // 0x5D3490
						--session.Suspended;
						return 0;
					}
				}
				Mark_Executed(event);
				continue;
			} else {
				Game::Network::LastEventAge = Platform_TimeGetTime() - DoList.Timings[slot]; // 0x8373A0; 0xA70204
				if (type == EventType::MegaMission) {
					// Kept for the grouping below (dropped when the queue
					// holds 256). LIBRARY Performance UnitLimit= (YR OS):
					// as many as the plugin allows.
					if (!(Library::Points && MegaMissionList.Count >= Library::Performance::Mega_Mission_Limit())) {
						MegaMissionList.Add(event); // 0xA83ED0, inlined
					}
				} else {
					event.Execute(); // 0x4C6CB0
				}
				Mark_Executed(event);
				continue;
			}

			if (ownOrOther) {
				if (id == HouseClass::CurrentPlayer->ArrayIndex) { // 0xA83D4C +0x30
					Game::Network::LastEventAge = Platform_TimeGetTime() - DoList.Timings[slot];
					event.Execute();
				} else if (type == EventType::Exit) {
					// "Processing EXIT event on frame %d" (0x820E0C).
					int const mode = session.GameMode;
					if (mode == 1 || mode == 2) {
						SessionClass::Destroy_Null_Connection(h, 0); // 0x5F0180
					} else if ((mode == 3 || mode == 4) && connections != nullptr) {
						int index = Manager_Connection_Index(connections, h); // slot 6
						if (index != -1) {
							// The caller's per-connection records (0x18 bytes
							// each) after this one's move up a place.
							if (table2 != nullptr) {
								unsigned char * const records = static_cast<unsigned char *>(table2);
								while (index < Manager_Num_Connections(connections) - 1) { // slot 4, asked each time
									std::memmove(records + index * 0x18, records + (index + 1) * 0x18, 0x18);
									++index;
								}
							}
							SessionClass::Destroy_Connection(h, 0); // 0x5DA750
						}
					}
					if ((Unsorted::RecordingFlag & 2) != 0) { // 0xA8D5F8; the kind asked again
						Make_Computer(house);
					}
				}
			}
			Mark_Executed(event);
		}

		// Runs of MegaMission events with the same mission, target and
		// destination are grouped (two or more).
		int start = 0;
		int lastMission = -1;
		int lastTarget = 0;
		unsigned char lastTargetKind = 0;
		int lastDestination = 0;
		unsigned char lastDestinationKind = 0;
		for (int i = 0; i < MegaMissionList.Count; ++i) { // 0xA83ED0, read each time
			EventClass const & order = MegaMissionList[(MegaMissionList.Head + i) & MegaMask]; // 0xA83ED4
			bool changed = false;
			if (lastMission != -1) {
				changed = order.MegaMission.Mission != static_cast<unsigned char>(lastMission) // +0x0C
					|| order.MegaMission.Target.RTTI != lastTargetKind               // +0x12
					|| order.MegaMission.Target.ID != lastTarget                     // +0x0E
					|| order.MegaMission.Destination.RTTI != lastDestinationKind     // +0x17
					|| order.MegaMission.Destination.ID != lastDestination;          // +0x13
			}
			lastMission = static_cast<signed char>(order.MegaMission.Mission); // movsx
			lastTarget = order.MegaMission.Target.ID;
			lastTargetKind = order.MegaMission.Target.RTTI;
			lastDestination = order.MegaMission.Destination.ID;
			lastDestinationKind = order.MegaMission.Destination.RTTI;
			if (changed) {
				if (i - start > 1) {
					Group_MegaMissions(start, i - start); // 0x64CDA0
				}
				start = i;
			} else if (i == MegaMissionList.Count - 1 && i - start + 1 > 1) {
				Group_MegaMissions(start, i - start + 1);
			}
		}
		// Then each executed and taken off the front.
		while (MegaMissionList.Count != 0) {
			At(MegaMissionList, MegaMissionList.Head).Execute();
			if (MegaMissionList.Count == 0) {
				break;
			}
			MegaMissionList.Head = (MegaMissionList.Head + 1) & MegaMask;
			--MegaMissionList.Count;
		}
	}
	return 1;
}

namespace {

// The zero cell at 0xAC6640 (its static initializer 0x646C20; nothing
// writes it).
CellStruct const ZeroCell{0, 0};

// The cell flag the grouping marks the cells it hands out with while it
// works (0x8000, YRpp's Veinhole), cleared again at its end.
unsigned const Taken = 0x8000;

// The order `index` places behind MegaMissionList's Head.
EventClass & Order(int index)
{
	return At(EventClass::MegaMissionList, (EventClass::MegaMissionList.Head + index) & MegaMask); // 0xA83ED4
}

// The first order from `first` to `last` (both counted) given by `whom`
// sent to `destination` instead.
void Redirect(int first, int last, TargetClass const & whom, TargetClass const & destination)
{
	for (int j = first; j <= last; ++j) {
		EventClass & order = Order(j);
		if (order.MegaMission.Whom.RTTI == whom.m_RTTI && order.MegaMission.Whom.ID == whom.m_ID) { // +0x0B, +0x07
			order.MegaMission.Destination.ID = destination.m_ID; // +0x13
			order.MegaMission.Destination.RTTI = destination.m_RTTI; // +0x17
			return;
		}
	}
}

// A TargetClass with the five bytes an event carries.
TargetClass Held(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held;
}

bool OnBridge(CellClass const * cell)
{
	return ((cell->Flags >> 8) & 1) != 0; // +0x140, BridgeHead
}

} // namespace

// gamemd 0x64CD30 EventClass::Redirect_MegaMission(int, int, TargetClass, TargetClass const *) (?)
// (?) no caller in the executable.
void EventClass::Redirect_MegaMission(int start, int span, TargetClass whom, TargetClass const * destination)
{
	// The bound as the executable adds it (lea), wrapping.
	int const last = static_cast<int>(static_cast<unsigned>(start) + static_cast<unsigned>(span));
	Redirect(start, last, whom, *destination);
}

// gamemd 0x64CDA0 EventClass::Group_MegaMissions(int, int) (?)
void EventClass::Group_MegaMissions(int start, int count)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The group's destination: a cell, on the map, not the zero cell.
	EventClass const & first = Order(start);
	if (first.MegaMission.Destination.RTTI != 0xB) { // +0x17; Cell
		return;
	}
	CellClass const * const destinationCell = Held(first.MegaMission.Destination).As_Cell(); // 0x6E7C20
	if (destinationCell == nullptr || destinationCell == &MapClass::InvalidCell) { // 0xABDC50
		return;
	}
	CellStruct destination = destinationCell->MapCoords; // +0x24
	if (destination.X == ZeroCell.X && destination.Y == ZeroCell.Y) {
		return;
	}

	// The members: the orders' units that are foot soldiers or vehicles
	// (AbstractFlags Foot) not in a tunnel.
	DynamicVectorClass<ObjectClass *> members; // 0x4D0440, vtable 0x7E4F64
	int const last = start + count;
	for (int i = start; i < last; ++i) {
		TechnoClass * const techno = Held(Order(i).MegaMission.Whom).As_Techno(); // 0x6E6F20
		if (techno == nullptr || ((techno->AbstractFlags >> 2) & 1) == 0) { // +0x14
			continue;
		}
		if (static_cast<FootClass *>(techno)->TubeIndex >= 0) { // +0x684
			continue;
		}
		members.AddItem(techno); // in line
	}
	if (members.Count <= 0) {
		return;
	}

	// The members ordered by their distance (in leptons, Math::Length) from
	// the one nearest their average place, each keyed distance * 1000 plus
	// its place (IndexClass<ObjectClass *>: Add_Index in line, growing
	// through 0x6525A0, sorted with qsort 0x7C8B48 and the comparator
	// 0x652630 in line).
	CoordStruct center;
	ObjectClass::AverageLocation(&center, members); // 0x5F6790
	ObjectClass * const nearest = ObjectClass::NearestTo(members, center); // 0x5F6810
	IndexClass<ObjectClass *> byDistance;
	for (int i = 0; i < members.Count; ++i) {
		CoordStruct here;
		members.Items[i]->GetCoords(&here); // slot 18
		Vector3D<int> const away(here.X - nearest->Location.X, here.Y - nearest->Location.Y,
			here.Z - nearest->Location.Z); // +0x9C; 0x41C230
		int const length = Math::Length(away); // 0x41C380
		byDistance.Add_Index(static_cast<int>(static_cast<unsigned>(i) + static_cast<unsigned>(length) * 1000u),
			members.Items[i]);
	}
	members.Clear(); // in line
	// Each member's cell (the destination for now) and whether it has one.
	DynamicVectorClass<CellStruct> cells; // 0x42FCB0, vtable 0x7E3890
	DynamicVectorClass<bool> placed;      // 0x510920, vtable 0x7EAA7C
	for (int n = 0; n < byDistance.IndexCount; ++n) {
		byDistance.Sort_Table();
		members.AddItem(byDistance.IndexTable[n].Data);
		cells.AddItem(destination);
		placed.AddItem(false);
	}

	CellStruct nearestCell;
	nearest->GetMapCoords(&nearestCell); // slot 110
	for (int i = 0; i < members.Count; ++i) {
		ObjectClass * const unit = members.Items[i];
		CellStruct chosen = destination;
		if (i == 0) {
			// The first, the nearest one, takes the destination itself.
			map.GetCellAt(destination)->Flags |= Taken; // 0x5657A0
			placed.Items[0] = true;
		} else if (!placed.Items[i]) {
			// The others step from the destination away from the nearest
			// member's cell, toward their own goals, a cell at a time (at
			// most six), for a cell on the map in the destination's zone,
			// not handed out yet, at most two levels from the destination's
			// and that the unit may enter; the destination (or the last
			// handed-out cell met) failing that.
			CellStruct fallback = destination;
			CoordStruct goal;
			unit->GetDestination(&goal, nullptr); // slot 19
			int const goalX = goal.X / 256;
			int const goalY = goal.Y / 256;
			int const level = map.GetCellAt(destination)->Level // +0x11B
				+ (OnBridge(map.GetCellAt(destination)) ? 4 : 0);
			float x = FPU::Chop_To_Float(FPU::Chop_Add(destination.X, 0.5)); // 0x7E1738
			float y = FPU::Chop_To_Float(FPU::Chop_Add(destination.Y, 0.5));
			float z = 0.0f;
			float const awayX = static_cast<float>(static_cast<short>(goalX) - nearestCell.X);
			float const awayY = static_cast<float>(static_cast<short>(goalY) - nearestCell.Y);
			double const length = Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(awayY, awayY),
				FPU::Chop_Multiply(awayX, awayX))); // 0x4CAC40
			float stepX = awayX;
			float stepY = awayY;
			float stepZ = 0.0f;
			if (!(length == 0.0) && length == length) { // fcom 0x7E2800: equal or unordered keeps the step
				stepX = FPU::Chop_To_Float(FPU::Chop_Divide(awayX, length));
				stepY = FPU::Chop_To_Float(FPU::Chop_Divide(awayY, length));
				stepZ = FPU::Chop_To_Float(FPU::Chop_Divide(0.0, length));
			}
			TechnoTypeClass * const type = unit->GetTechnoType(); // slot 33
			MovementZone const zone = static_cast<MovementZone>(type->MovementZone); // +0x5B4
			int const destinationZone = map.GetMovementZoneType(destination, zone, true); // 0x56D230
			bool blocked = false;
			for (int tries = 0; tries < 6; ++tries) {
				x = FPU::Chop_To_Float(FPU::Chop_Add(stepX, x));
				y = FPU::Chop_To_Float(FPU::Chop_Add(stepY, y));
				z = FPU::Chop_To_Float(FPU::Chop_Add(stepZ, z));
				CellStruct const candidate{static_cast<short>(FPU::Ftol(x)), static_cast<short>(FPU::Ftol(y))}; // 0x7C5F00
				CellClass * const cell = map.GetCellAt(candidate);
				if (!map.IsWithinUsableArea(candidate, true)) { // 0x578460
					break;
				}
				int const candidateZone = map.GetMovementZoneType(candidate, zone, OnBridge(cell));
				int const move = unit->IsCellOccupied(cell, static_cast<FacingType>(-1), level, nullptr, true); // slot 107
				if (candidateZone != destinationZone) {
					blocked = true;
					continue;
				}
				if ((cell->Flags & Taken) != 0) {
					fallback = candidate;
					continue;
				}
				int const rise = OnBridge(cell) ? level - cell->Level - 4 : level - cell->Level;
				if (rise < -2 || rise > 2) {
					break;
				}
				if (move >= 4 && move != 6) {
					blocked = true;
					continue;
				}
				if (blocked) {
					// A cell met past a blocked one: the path finder is asked
					// for the way from it to the destination (the larger axis
					// distance plus 3 is computed and stored, not used) and
					// the answer dropped; the fallback is taken.
					AStarClass::Instance.AttemptPath(const_cast<CellStruct *>(&candidate), &destination,
						static_cast<FootClass *>(unit), OnBridge(cell), OnBridge(map.GetCellAt(destination)),
						static_cast<MovementZone>(-1)); // 0x87E8B8; 0x42D170
					break;
				}
				fallback = candidate; // taken: the candidate itself
				break;
			}
			chosen = fallback;
			cells.Items[i] = chosen;
			Redirect(start, last, TargetClass(unit), TargetClass(map.GetCellAt(chosen))); // 0x6E6AB0
			map.GetCellAt(chosen)->Flags |= Taken;
			placed.Items[i] = true;
		}
		// Those standing on this member's cell go where it goes.
		for (int k = i + 1; k < members.Count; ++k) {
			if (placed.Items[k]) {
				continue;
			}
			CellStruct there;
			CellStruct here;
			members.Items[k]->GetMapCoords(&there); // slot 110
			unit->GetMapCoords(&here);
			if (here.X == there.X && here.Y == there.Y) {
				Redirect(start, last, TargetClass(members.Items[k]), TargetClass(map.GetCellAt(chosen)));
				placed.Items[k] = true;
			}
		}
	}
	// The marks taken off the cells handed out (a veinhole mark there goes
	// too).
	for (int n = 0; n < cells.Count; ++n) {
		map.GetCellAt(cells.Items[n])->Flags &= ~Taken;
	}
}
