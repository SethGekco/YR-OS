// The route server's peer list (OwnerTalkClass), wave 17a network pass: the
// object made and destroyed, the records deleted, the list built from the
// houses and the lobby's nodes, the player list, shutdown and removal sent
// to the route server over the manager's second global connection (a real
// queue: nothing leaves it), the router's address changes read into
// events, the look-ups by id and name; then the checks behind the list
// vector's instantiations (tests/w9v_vectors.h, whose counting operator new
// also watches the records deleted). Expected values by hand from the
// pseudocode of each function.
// VERIFIES 0x663800 (OwnerTalkClass::OwnerTalkClass())
// VERIFIES 0x663960 (OwnerTalkClass::~OwnerTalkClass())
// VERIFIES 0x663910 (OwnerTalkClass::Reset())
// VERIFIES 0x6639D0 (OwnerTalkClass::Send_Player_List())
// VERIFIES 0x663B40 (OwnerTalkClass::Build_Player_List())
// VERIFIES 0x6640E0 (OwnerTalkClass::Service())
// VERIFIES 0x664240 (OwnerTalkClass::Set_Address(int, IPXAddressClass const *))
// VERIFIES 0x6642A0 (OwnerTalkClass::Address_Of(char const *))
// VERIFIES 0x664390 (OwnerTalkClass::Port_Of(char const *) const)
// VERIFIES 0x6643E0 (OwnerTalkClass::Name_At(int) const)
// VERIFIES 0x664400 (OwnerTalkClass::Set_Port(int, unsigned short))
// VERIFIES 0x664530 (OwnerTalkClass::Send_Shutdown())
// VERIFIES 0x6646C0 (OwnerTalkClass::Remove_Player(int))
// VERIFIES 0x664A70 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::~VectorClass(), deleting)
// VERIFIES 0x664AC0 (DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x664810 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::operator==)
// VERIFIES 0x664850 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity)
// VERIFIES 0x664990 (DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity)
// VERIFIES 0x664900 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear)
// VERIFIES 0x6647B0 (DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear)
// VERIFIES 0x664930 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex)
// VERIFIES 0x664A40 (DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex)
// VERIFIES 0x664970 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItemIndex)
// VERIFIES 0x6647E0 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x664800 (VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItem)
#include "w9v_vectors.h"
#include "w19l_callbackprobe.h"

#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"

#include <cstring>
#include <string>

namespace {

using w9v::Check;
using Record = OwnerTalkClass::ConnectionListStruct;

unsigned short const Magic = 0x4444;
unsigned short const Product = 0x00BB;
int const TalkSize = 0x152;

// The manager's second global connection, a peer's connection (id 3) and
// the houses and lobby nodes the list is built from; everything set back
// when the world goes. The global channel is there and empty: Game::
// CallBack services it in a LAN game (Game::Service_Global_Channel, real
// since wave 19a, reads its packets unchecked).
struct World
{
	IPXGlobalConnClass Global{4, 4, 0x200, Product, 0x1111};
	IPXGlobalConnClass Second{4, 4, 0x200, Product, Magic};
	IPXConnClass Peer;
	HouseClass * Houses[4] = {};
	NodeNameType Nodes[2] = {};
	int Callbacks = 0;
	std::string Captured; // the data of the packet queued when the game last waited

	World()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		Global.Init();
		manager.GlobalChannel = &Global;
		Second.Init();
		manager.IPXGlobalConn2 = &Second;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		Peer.ID = 3;
		manager.Connection[0] = &Peer;
		manager.NumConnections = 1;

		WideChar const * names[4] = {u"Ann", u"Cal", u"Dee", u"Bob"};
		for (int i = 0; i < 4; ++i) {
			Houses[i] = new HouseClass;
			Houses[i]->ArrayIndex = i;
			Houses[i]->IsHumanPlayer = true;
			std::memcpy(Houses[i]->UIName, names[i], 8);
		}
		Houses[1]->IsHumanPlayer = false; // the computer's: not listed
		Houses[2]->IsGameOver = true;     // out of the game: not listed
		HouseClass::ArrayItems = Houses;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = Houses[1];
		SessionClass::Instance.GameMode = 3;
		SessionClass::Instance.MasterPlayerID = 3;

		// Node 0 is house 3's, node 1 house 0's: the address's node bytes
		// follow the four of the network number.
		unsigned char const bob[10] = {9, 9, 9, 9, 192, 168, 1, 5, 0x77, 0x88};
		unsigned char const ann[10] = {8, 8, 8, 8, 10, 0, 0, 7, 0x55, 0x66};
		std::memcpy(Nodes[0].Address, bob, 10);
		std::memcpy(Nodes[1].Address, ann, 10);
		Nodes[0].HouseIndex = 3;
		Nodes[1].HouseIndex = 0;
		NodeNameType::Array.AddItem(&Nodes[0]);
		NodeNameType::Array.AddItem(&Nodes[1]);
		SessionClass::Instance.Ports[0] = 0x1111;
		SessionClass::Instance.Ports[1] = 0x2222;
	}

	~World()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = nullptr;
		manager.IPXGlobalConn2 = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.Connection[0] = nullptr;
		manager.NumConnections = 0;
		manager.SendOverflows = 0;
		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		HouseClass::CurrentPlayer = nullptr;
		for (HouseClass * house : Houses) {
			delete house;
		}
		NodeNameType::Array.Clear();
		SessionClass::Instance.Ports[0] = 0;
		SessionClass::Instance.Ports[1] = 0;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MasterPlayerID = -1;
	}

	// The data of the last packet queued on the second connection.
	std::string Last_Sent() const
	{
		CommBufferClass * queue = Second.Queue;
		if (queue->SendQueued == 0) {
			return std::string();
		}
		CommBufferClass::SendEntry const * entry = queue->Get_Send(queue->SendQueued - 1);
		return std::string(entry->Buffer + 0x10, static_cast<std::size_t>(entry->BufLen - 0x10));
	}

	unsigned char Last_Code() const
	{
		CommBufferClass * queue = Second.Queue;
		CommBufferClass::SendEntry const * entry = queue->Get_Send(queue->SendQueued - 1);
		return static_cast<unsigned char>(entry->Buffer[2]);
	}

	// A packet from the route server as it arrives (no acknowledgement
	// asked), with `data` after the header and the product id.
	void Arrive(unsigned id, unsigned char const * data, int length)
	{
		CommHeaderType header;
		header.MagicNumber = Magic;
		header.Code = CommHeaderType::PACKET_DATA_NOACK;
		header.PacketID = id;
		std::string packet(reinterpret_cast<char const *>(&header), sizeof(header));
		packet.append(reinterpret_cast<char const *>(&Product), 2);
		packet.append(reinterpret_cast<char const *>(data), static_cast<std::size_t>(length));
		IPXAddressClass const from;
		Second.Receive_Packet(packet.data(), static_cast<int>(packet.size()), &from, 0);
	}
};

Record * Make(int id, char const * name, unsigned short port)
{
	Record * record = new Record;
	record->ID = static_cast<signed char>(id);
	std::strcpy(record->Name, name);
	record->Port = port;
	return record;
}

void TestMakeAndDestroy()
{
	int const before = w9v::blocksAlive;
	OwnerTalkClass * talk = new OwnerTalkClass;
	Check("constructor: no storage, growth 10", talk->Connections.Items == nullptr
		&& talk->Connections.Capacity == 0 && talk->Connections.Count == 0
		&& talk->Connections.CapacityIncrement == 10 && talk->Connections.IsInitialized
		&& !talk->Connections.IsAllocated);
	Check("constructor: the flags cleared", !talk->unknown_18 && talk->RouterProcess == nullptr);
	talk->Connections.AddItem(Make(1, "a", 0));
	talk->Connections.AddItem(Make(2, "b", 0));
	Check("two records and the storage", w9v::blocksAlive == before + 4);
	delete talk;
	Check("destructor: the records, the storage and the object freed", w9v::blocksAlive == before);

	OwnerTalkClass reset;
	int router = 0;
	reset.unknown_18 = true;
	reset.RouterProcess = &router;
	int const empty = w9v::blocksAlive;
	reset.Connections.AddItem(Make(1, "a", 0));
	reset.Connections.AddItem(Make(2, "b", 0));
	reset.Connections.AddItem(Make(3, "c", 0));
	reset.Reset();
	Check("Reset: the records deleted, the storage kept", reset.Connections.Count == 0
		&& reset.Connections.Items != nullptr && w9v::blocksAlive == empty + 1);
	Check("Reset: the flags cleared", !reset.unknown_18 && reset.RouterProcess == nullptr);
}

void TestBuild()
{
	World world;
	OwnerTalkClass talk;
	talk.unknown_18 = true;
	talk.Connections.AddItem(Make(9, "old", 0x99));
	int const before = w9v::blocksAlive;
	talk.Build_Player_List();
	Check("Build_Player_List: two humans in the game listed, the old record deleted",
		talk.Connections.Count == 2 && w9v::blocksAlive == before + 1);
	Record const * ann = talk.Connections.Items[0];
	Record const * bob = talk.Connections.Items[1];
	unsigned char const annAddress[4] = {10, 0, 0, 7};
	unsigned char const bobAddress[4] = {192, 168, 1, 5};
	Check("Build_Player_List: house 0 from node 1", ann->ID == 0 && std::strcmp(ann->Name, "Ann") == 0
		&& std::memcmp(ann->Address, annAddress, 4) == 0 && ann->Port == 0x2222);
	Check("Build_Player_List: house 0 not the host, channel 1", !ann->IsHost && ann->Channel == 1 && ann->IsActive);
	Check("Build_Player_List: house 3 from node 0", bob->ID == 3 && std::strcmp(bob->Name, "Bob") == 0
		&& std::memcmp(bob->Address, bobAddress, 4) == 0 && bob->Port == 0x1111);
	Check("Build_Player_List: house 3 the host, channel 8", bob->IsHost && bob->Channel == 8 && bob->IsActive);
	Check("Build_Player_List: the flag kept", talk.unknown_18);

	// A house no node has: no address, no port.
	world.Nodes[1].HouseIndex = 5;
	talk.Build_Player_List();
	unsigned char const none[4] = {};
	Check("Build_Player_List: no node", talk.Connections.Count == 2
		&& std::memcmp(talk.Connections.Items[0]->Address, none, 4) == 0 && talk.Connections.Items[0]->Port == 0);
}

void TestSend()
{
	World world;
	OwnerTalkClass talk;
	talk.Build_Player_List();
	// Game::CallBack (real since wave 19a) also services the global channel
	// in GameMode 3 and 4 (Game::Service_Global_Channel, 0x48D1E0, real
	// since wave 19a: the world's empty channel).
	CallBackProbe::Probe callback{[&world]() {
		++world.Callbacks;
		world.Captured = world.Last_Sent();
		world.Second.Queue->Init(); // the router took it
	}};

	Check("Send_Player_List: no route server", talk.Send_Player_List() == 0
		&& world.Second.Queue->SendQueued == 0 && world.Callbacks == 0);

	talk.unknown_18 = true;
	Check("Send_Player_List", talk.Send_Player_List() == 1);
	Check("Send_Player_List: waited once until sent", world.Callbacks == 1 && world.Second.Queue->SendQueued == 0);
	std::string const & list = world.Captured;
	Check("Send_Player_List: the packet's size", list.size() == static_cast<std::size_t>(TalkSize));
	Check("Send_Player_List: the kind and the count", list[0] == 1 && list[1] == 2);
	Record ann;
	Record bob;
	std::memcpy(&ann, list.data() + 2, sizeof(Record));
	std::memcpy(&bob, list.data() + 2 + sizeof(Record), sizeof(Record));
	// House 0 has no connection and is not the player's here (house 1):
	// sent inactive. House 3 has the peer's connection.
	Check("Send_Player_List: no connection, sent inactive", ann.ID == 0 && std::strcmp(ann.Name, "Ann") == 0
		&& !ann.IsActive && !ann.IsHost && ann.Port == 0x2222 && ann.Channel == 1);
	Check("Send_Player_List: the list itself unchanged", talk.Connections.Items[0]->IsActive);
	Check("Send_Player_List: a connection, sent as listed", bob.ID == 3 && bob.IsActive && bob.IsHost
		&& bob.Port == 0x1111 && bob.Channel == 8);
	Check("Send_Player_List: the rest zero", list[2 + 2 * sizeof(Record)] == 0 && list[TalkSize - 1] == 0);

	// The player's own house goes as listed.
	HouseClass::CurrentPlayer = world.Houses[0];
	talk.Send_Player_List();
	std::memcpy(&ann, world.Captured.data() + 2, sizeof(Record));
	Check("Send_Player_List: the player's own house active", ann.IsActive && world.Callbacks == 2);

	// Shutdown: only with a router running.
	Check("Send_Shutdown: no router", (talk.Send_Shutdown(), world.Second.Queue->SendQueued == 0 && world.Callbacks == 2));
	int router = 0;
	talk.RouterProcess = &router;
	talk.Send_Shutdown();
	Check("Send_Shutdown", world.Callbacks == 3 && world.Captured.size() == static_cast<std::size_t>(TalkSize)
		&& world.Captured[0] == 3 && world.Captured.find_first_not_of('\0', 1) == std::string::npos);
	talk.unknown_18 = false;
	talk.Send_Shutdown();
	Check("Send_Shutdown: no route server", world.Second.Queue->SendQueued == 0 && world.Callbacks == 3);

	// Removal: the records lose their flags; told to the router when one
	// is in use, without waiting.
	talk.Remove_Player(3);
	Check("Remove_Player: the flags cleared", !talk.Connections.Items[1]->IsActive && !talk.Connections.Items[1]->IsHost
		&& talk.Connections.Items[0]->IsActive);
	Check("Remove_Player: no route server, nothing sent", world.Second.Queue->SendQueued == 0);
	talk.unknown_18 = true;
	talk.Remove_Player(0);
	std::string const removal = world.Last_Sent();
	Check("Remove_Player: sent, an acknowledgement asked", world.Second.Queue->SendQueued == 1
		&& world.Last_Code() == CommHeaderType::PACKET_DATA_ACK && removal.size() == static_cast<std::size_t>(TalkSize)
		&& removal[0] == 2 && removal[1] == 0 && world.Callbacks == 3);
	Check("Remove_Player: that record", !talk.Connections.Items[0]->IsActive);
	world.Second.Queue->Init();
	talk.Remove_Player(-2);
	Check("Remove_Player: the id's low byte", world.Last_Sent()[1] == static_cast<char>(0xFE));
	world.Second.Queue->Init();
}

void TestService()
{
	World world;
	OwnerTalkClass talk;
	HouseClass::CurrentPlayer = world.Houses[3];
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;

	unsigned char const change[6] = {5, 2, 1, 2, 3, 4};
	world.Arrive(1, change, 6);
	Unsorted::CurrentFrame = 0;
	talk.Service();
	Check("Service: not before the first frame", EventClass::OutList.Count == 0
		&& (world.Second.Queue->Get_Receive(0)->Flags & CommBufferClass::FlagDone) == 0);

	Unsorted::CurrentFrame = 7;
	talk.Service();
	EventClass const & event = EventClass::OutList[0];
	unsigned address = 0;
	std::memcpy(&address, change + 2, 4);
	Check("Service: an address change queued", EventClass::OutList.Count == 1
		&& event.Type == EventType::AddressChange && event.HouseIndex == 3 && event.Frame == 7);
	Check("Service: the player and the address", event.AddressChange.PlayerID == 2
		&& event.AddressChange.Address == address);

	// Another kind is read and dropped; a player byte is signed.
	world.Second.Service_Receive_Queue();
	unsigned char const hello[2] = {4, 1};
	world.Arrive(2, hello, 2);
	talk.Service();
	Check("Service: a hello ignored", EventClass::OutList.Count == 1
		&& (world.Second.Queue->Get_Receive(0)->Flags & CommBufferClass::FlagDone) != 0);
	world.Second.Service_Receive_Queue();
	unsigned char const minus[6] = {5, 0xFE, 9, 9, 9, 9};
	world.Arrive(3, minus, 6);
	talk.Service();
	Check("Service: the player sign-extended", EventClass::OutList.Count == 2
		&& EventClass::OutList[1].AddressChange.PlayerID == -2);

	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	Unsorted::CurrentFrame = 0;
}

void TestLookUps()
{
	OwnerTalkClass talk;
	talk.Connections.AddItem(Make(0, "Ann", 0x2222));
	talk.Connections.AddItem(Make(3, "Bob", 0x1111));
	talk.Connections.AddItem(Make(3, "Bob2", 0x3333));

	unsigned char const network[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {5, 6, 7, 8, 9, 10};
	IPXAddressClass const address(network, node, 0);
	talk.Set_Address(3, &address);
	unsigned char const expected[4] = {5, 6, 7, 8};
	unsigned char const none[4] = {};
	Check("Set_Address: the first record with the id", std::memcmp(talk.Connections.Items[1]->Address, expected, 4) == 0
		&& std::memcmp(talk.Connections.Items[2]->Address, none, 4) == 0
		&& std::memcmp(talk.Connections.Items[0]->Address, none, 4) == 0);
	talk.Set_Address(7, &address);
	Check("Set_Address: no record", std::memcmp(talk.Connections.Items[0]->Address, none, 4) == 0);

	talk.Set_Port(3, 0x4444);
	Check("Set_Port: the first record with the id", talk.Connections.Items[1]->Port == 0x4444
		&& talk.Connections.Items[2]->Port == 0x3333);
	talk.Set_Port(7, 1);
	Check("Set_Port: no record", talk.Connections.Items[0]->Port == 0x2222);

	Check("Port_Of: any case", talk.Port_Of("bOB") == 0x4444 && talk.Port_Of("ann") == 0x2222);
	Check("Port_Of: no record", talk.Port_Of("Zed") == 0);

	Check("Name_At", std::strcmp(talk.Name_At(0), "Ann") == 0 && std::strcmp(talk.Name_At(2), "Bob2") == 0);
	Check("Name_At: past the end", talk.Name_At(3) == nullptr);
	// A negative index reads before the list in the executable (FIX
	// TalkNameNegativeIndex): only under Fixes.
	if constexpr (Fixes::Enabled) {
		Check("Name_At: a negative index", talk.Name_At(-1) == nullptr);
	}

	// The shared address object: protocol 2's form. Its network number's
	// last two bytes stay as the broadcast constructor left them.
	IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolPort);
	IPXAddressClass const * none2 = talk.Address_Of("Zed");
	unsigned char const zeroNode[6] = {};
	unsigned char const zeroNet[4] = {0, 0, 0xFF, 0xFF};
	Check("Address_Of: no record", std::memcmp(none2->NodeAddress, zeroNode, 6) == 0
		&& std::memcmp(none2->NetworkNumber, zeroNet, 4) == 0);
	IPXAddressClass const * bob = talk.Address_Of("BOB");
	unsigned char const bobNode[6] = {5, 6, 7, 8, 0, 0};
	unsigned char const bobNet[4] = {0x44, 0x44, 0xFF, 0xFF};
	Check("Address_Of: the record's address and port", bob == none2
		&& std::memcmp(bob->NodeAddress, bobNode, 6) == 0 && std::memcmp(bob->NetworkNumber, bobNet, 4) == 0);
	talk.Address_Of("nobody");
	Check("Address_Of: cleared again", std::memcmp(bob->NodeAddress, zeroNode, 6) == 0
		&& std::memcmp(bob->NetworkNumber, zeroNet, 4) == 0);
	IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolNetwork);
}

} // namespace

int main()
{
	TestMakeAndDestroy();
	TestBuild();
	TestSend();
	TestService();
	TestLookUps();

	// 0x664AC0 ... the list vector's members.
	w9v::TestVector<Record *>("OwnerTalkClass::ConnectionListStruct *");
	w9v::TestDynamic<Record *>("OwnerTalkClass::ConnectionListStruct *");

	return w9v::Finish();
}
