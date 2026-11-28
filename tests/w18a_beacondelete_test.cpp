// The beacons' deletion (wave 18a, foundation pass): BeaconManagerClass::
// DeleteBeacon by slot and of the selected beacon (-1, -1), DeleteAllBeacons,
// and the delete command's helper Game::DeletePlanningNodeOrBeacon, on the
// manager instance (the radar drawing reads it). Beacons are placed with
// PlaceBeacon in a campaign (nobody told). A beacon the player sees is
// cleared off the radar: with the radar of w17a_beacon_test (a 64 x 64
// picture, a 4 x 3 beacon box, frame 11 mod 8 = 3, past the frames, so
// only a clear draws) the twelve pixels of the box are queued. The packets
// go to a global channel whose Send_Packet (slot 11) records them, as in
// w16a_clicks_test. Expected values by hand from the disassembly.
// VERIFIES 0x4311C0
// VERIFIES 0x431410
// VERIFIES 0x731A10
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/uicommands.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A global channel that records what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass const * Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), address, ack_req});
		return 1;
	}
	std::vector<Sent> Packets;
};

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

// The radar (as w17a_beacon_test): the queued pixels show a clear.
unsigned char Queued[64 * 64 / 8] = {};

void ResetRadar(Surface * picture)
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_121C = picture;
	radar.unknown_1274 = Queued;
	std::memset(Queued, 0, sizeof Queued);
	radar.unknown_points_125C.Clear();
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.unknown_rect_149C = RectangleStruct{100, 50, 64, 64};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
}

int Refreshed()
{
	return RadarClass::Instance.unknown_points_125C.Count;
}

// Radar pixels (10, 30) and (20, 40).
CoordStruct const Spot{5120, 2560, 0};
CoordStruct const Elsewhere{7680, 2560, 0};

} // namespace

int main()
{
	BSurface picture(64, 64);
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.RadarBeaconSize = Point2D{4, 3};
	manager.RadarBeaconFrameCount = 2;
	manager.RadarBeaconAnimPeriod = 8;
	Unsorted::CurrentFrame = 11;

	// Houses 2 (the player), 3 (an ally both ways) and 4 (no ally).
	HouseClass * houses[8] = {};
	for (int i = 2; i <= 4; ++i) {
		houses[i] = new HouseClass; // kept: the executable's houses live on
		houses[i]->ArrayIndex = i;
	}
	HouseClass * const player = houses[2];
	player->Allies = 1u << 3;
	houses[3]->Allies = 1u << 2;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 8;
	HouseClass::CurrentPlayer = player;
	SessionClass::Instance.GameMode = 0;

	// Nothing allocated: nothing, even with a beacon in the slot.
	manager.PlaceBeacon(2, Spot, -1);
	manager.AllocatedCount = 0;
	ResetRadar(&picture);
	manager.DeleteBeacon(2, 0);
	Check("none counted: nothing", manager.Beacons[2][0] != nullptr && Refreshed() == 0);
	manager.AllocatedCount = 1;

	// By slot, the player's own (seen): off the radar, freed, the count down.
	manager.DeleteBeacon(2, 0);
	Check("own by slot: deleted", manager.Beacons[2][0] == nullptr && manager.AllocatedCount == 0);
	Check("own by slot: cleared off the radar", Refreshed() == 12);
	// An empty slot: nothing.
	ResetRadar(&picture);
	manager.PlaceBeacon(4, Spot, -1);
	manager.DeleteBeacon(2, 1);
	Check("empty slot: nothing", manager.AllocatedCount == 1 && Refreshed() == 0);
	// Another house's that the player does not see: deleted, the radar left.
	manager.DeleteBeacon(4, 0);
	Check("unseen by slot: deleted, not drawn", manager.Beacons[4][0] == nullptr && manager.AllocatedCount == 0
		&& Refreshed() == 0);
	// An ally's (seen): off the radar too.
	manager.PlaceBeacon(3, Spot, 1);
	manager.DeleteBeacon(3, 1);
	Check("ally by slot: deleted, cleared off the radar", manager.Beacons[3][1] == nullptr && Refreshed() == 12);
	// A defeated ally's: not seen.
	ResetRadar(&picture);
	houses[3]->Defeated = true;
	manager.PlaceBeacon(3, Spot, -1);
	manager.DeleteBeacon(3, 0);
	Check("defeated ally: deleted, not drawn", manager.Beacons[3][0] == nullptr && Refreshed() == 0);
	houses[3]->Defeated = false;
	// No radar surface (asked unchecked in the original): not drawn here.
	ResetRadar(nullptr);
	manager.PlaceBeacon(2, Spot, -1);
	manager.DeleteBeacon(2, 0);
	Check("no radar surface: deleted, not drawn", manager.Beacons[2][0] == nullptr && Refreshed() == 0);
	ResetRadar(&picture);

	// The selected one: none selected, nothing.
	manager.PlaceBeacon(3, Spot, -1);
	manager.PlaceBeacon(2, Spot, -1);
	BeaconClass * const allyBeacon = manager.Beacons[3][0];
	BeaconClass * const ownBeacon = manager.Beacons[2][0];
	manager.DeleteBeacon(-1, -1);
	Check("selected, none: nothing", manager.AllocatedCount == 2 && Refreshed() == 0);
	// Another house's selected: only deselected, HasHouse cleared with it.
	allyBeacon->Bitfield |= BeaconClass::Flag2;
	manager.DeleteBeacon(-1, -1);
	Check("selected, another house's: deselected, HasHouse gone", manager.Beacons[3][0] == allyBeacon
		&& allyBeacon->Bitfield == 0 && manager.AllocatedCount == 2 && Refreshed() == 0);
	Check("selected, another house's: the player's untouched", manager.Beacons[2][0] == ownBeacon
		&& ownBeacon->Bitfield == BeaconClass::HasHouse);
	// Two selected: the first house by house is the one (house 2 before
	// house 3), here the player's own, deleted in the campaign.
	allyBeacon->Bitfield |= BeaconClass::Flag2;
	ownBeacon->Bitfield |= BeaconClass::Flag2;
	manager.DeleteBeacon(-1, -1);
	Check("selected, two: the lower house's deleted, the other still selected", manager.Beacons[2][0] == nullptr
		&& manager.Beacons[3][0] == allyBeacon && (allyBeacon->Bitfield & BeaconClass::Flag2) != 0
		&& manager.AllocatedCount == 1 && Refreshed() == 12);
	allyBeacon->Bitfield &= 0xFD;
	ResetRadar(&picture);
	manager.PlaceBeacon(2, Spot, 0);
	manager.Beacons[2][0]->Bitfield |= BeaconClass::Flag2;

	// A LAN game with three players: the player's selected beacon deleted
	// and the deletion sent to the two other nodes. (Two more of the
	// player's placed first, in the campaign: PlaceBeacon tells too.)
	manager.PlaceBeacon(2, Spot, 1);
	manager.PlaceBeacon(2, Spot, 2);
	SessionClass::Instance.GameMode = 3;
	NodeNameType nodes[3]{};
	char16_t const * const names[3] = {u"Me", u"You", u"Them"};
	for (int i = 0; i < 3; ++i) {
		for (int c = 0; names[i][c] != 0; ++c) {
			nodes[i].Name[c] = static_cast<WideChar>(names[i][c]);
		}
		nodes[i].Address[4] = static_cast<unsigned char>(0x10 + i);
		NodeNameType::Array.AddItem(&nodes[i]);
	}
	Channel channel;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	unsigned char const savedStatus = ipx.IPXStatus;
	unsigned char const savedListening = ipx.Listening;
	IPXGlobalConnClass * const savedChannel = ipx.GlobalChannel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;
	// The selected one is the player's in slot 0: delete it.
	manager.DeleteBeacon(-1, -1);
	Check("selected own, LAN: deleted, cleared off the radar", manager.Beacons[2][0] == nullptr
		&& manager.AllocatedCount == 3 && Refreshed() == 12);
	Check("selected own, LAN: sent to the two others", channel.Packets.size() == 2);
	if (channel.Packets.size() == 2) {
		for (int i = 0; i < 2; ++i) {
			Channel::Sent const & sent = channel.Packets[static_cast<std::size_t>(i)];
			std::vector<unsigned char> const & bytes = sent.Bytes;
			Check("selected own, LAN: to the node, acknowledged",
				sent.Address == reinterpret_cast<IPXAddressClass const *>(nodes[i + 1].Address) && sent.Ack == 1);
			Check("selected own, LAN: 0x3D bytes, command 0x21, the name, slot 0, house 2", bytes.size() == 0x3D
				&& Word(bytes, 0) == 0x21 && std::memcmp(bytes.data() + 4, "Me", 3) == 0 && bytes[0x3B] == 0
				&& bytes[0x3C] == 2);
		}
	}
	// The slot sent is the one in the house's row (slot 2 here).
	ResetRadar(&picture);
	channel.Packets.clear();
	manager.Beacons[2][2]->Bitfield |= BeaconClass::Flag2;
	manager.DeleteBeacon(-1, -1);
	Check("selected own in slot 2, LAN: slot 2 sent", channel.Packets.size() == 2
		&& channel.Packets[0].Bytes.size() == 0x3D && channel.Packets[0].Bytes[0x3B] == 2
		&& manager.Beacons[2][2] == nullptr);
	// By slot (not the selected form): deleted, nothing sent.
	channel.Packets.clear();
	manager.DeleteBeacon(2, 1);
	Check("own by slot, LAN: nothing sent", manager.Beacons[2][1] == nullptr && channel.Packets.empty());
	// A skirmish sends nothing.
	SessionClass::Instance.GameMode = 0;
	manager.PlaceBeacon(2, Spot, 0);
	SessionClass::Instance.GameMode = 5;
	manager.Beacons[2][0]->Bitfield |= BeaconClass::Flag2;
	manager.DeleteBeacon(-1, -1);
	Check("selected own, skirmish: deleted, nothing sent", manager.Beacons[2][0] == nullptr
		&& channel.Packets.empty());
	SessionClass::Instance.GameMode = 0;

	// A beacon not in its house's row: the executable frees it and leaves
	// it in the table (a dangling pointer); FIX BeaconDeleteNotInRow leaves
	// it alone, not freed.
	if constexpr (Fixes::Enabled) {
		manager.PlaceBeacon(4, Spot, 0);
		BeaconClass * const stray = manager.Beacons[4][0];
		stray->HouseID = 5;
		int const before = manager.AllocatedCount;
		manager.DeleteBeacon(4, 0);
		Check("not in its house's row: left", manager.Beacons[4][0] == stray && manager.AllocatedCount == before);
		stray->HouseID = 4;
		manager.DeleteBeacon(4, 0);
		Check("back in its row: deleted", manager.Beacons[4][0] == nullptr);
	}

	// Every beacon of a house: an empty slot skipped, the others' kept.
	manager.Reset();
	manager.PlaceBeacon(2, Spot, 0);
	manager.PlaceBeacon(2, Elsewhere, 2); // other pixels: a pixel is queued once
	manager.PlaceBeacon(4, Spot, 1);
	ResetRadar(&picture);
	manager.DeleteAllBeacons(2);
	Check("all of house 2: deleted, both cleared off the radar", manager.Beacons[2][0] == nullptr
		&& manager.Beacons[2][2] == nullptr && manager.AllocatedCount == 1 && Refreshed() == 24);
	Check("all of house 2: house 4's kept", manager.Beacons[4][1] != nullptr);
	// Nothing counted: nothing.
	manager.AllocatedCount = 0;
	manager.DeleteAllBeacons(4);
	Check("all, none counted: nothing", manager.Beacons[4][1] != nullptr);
	manager.AllocatedCount = 1;
	manager.DeleteAllBeacons(4);
	Check("all of house 4", manager.Beacons[4][1] == nullptr && manager.AllocatedCount == 0);

	// The delete command: the node the planning mode points at is asked
	// to queue its deletion (a node whose order aims at nothing queues
	// nothing), and the selected beacon stays; without one the selected
	// beacon is deleted.
	manager.PlaceBeacon(2, Spot, 0);
	manager.Beacons[2][0]->Bitfield |= BeaconClass::Flag2;
	alignas(EventClass) unsigned char block[sizeof(EventClass)] = {};
	EventClass * const order = new (block) EventClass(0, EventType::MegaMission);
	PlanningMemberClass member;
	member.Packet = order;
	PlanningNodeClass * const node = new PlanningNodeClass;
	node->PlanningMembers.AddItem(&member);
	PlanningNodeClass::unknown_AC4BF0 = node;
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	Game::DeletePlanningNodeOrBeacon();
	Check("delete command, a node: the beacon stays, nothing queued", manager.Beacons[2][0] != nullptr
		&& EventClass::OutList.Count == 0);
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	Game::DeletePlanningNodeOrBeacon();
	Check("delete command, no node: the selected beacon deleted", manager.Beacons[2][0] == nullptr
		&& manager.AllocatedCount == 0);
	node->PlanningMembers.Clear();
	delete node;

	manager.Reset();
	ipx.IPXStatus = savedStatus;
	ipx.Listening = savedListening;
	ipx.GlobalChannel = savedChannel;
	NodeNameType::Array.Clear();
	RadarClass::Instance.unknown_121C = nullptr;
	RadarClass::Instance.unknown_1274 = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
