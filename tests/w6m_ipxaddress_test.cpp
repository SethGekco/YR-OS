// VERIFIES 0x53ECB0 (IPXAddressClass::IPXAddressClass)
// VERIFIES 0x53ECE0 (IPXAddressClass::IPXAddressClass, from an address)
// VERIFIES 0x53ED20 (IPXAddressClass::Set)
// VERIFIES 0x53ED60 (IPXAddressClass::Get, with the port)
// VERIFIES 0x53EDA0 (IPXAddressClass::Get)
// VERIFIES 0x53EDC0 (IPXAddressClass::GetNode)
// VERIFIES 0x53EDE0 (IPXAddressClass::SetNode)
// VERIFIES 0x53EE00 (IPXAddressClass::IsBroadcast)
// VERIFIES 0x53EE70 (IPXAddressClass::operator==)
// VERIFIES 0x53EF30 (IPXAddressClass::IsSameNode)
// VERIFIES 0x53EF60 (IPXAddressClass::operator!=)
// VERIFIES 0x53F020 (IPXAddressClass::operator>)
// VERIFIES 0x53F050 (IPXAddressClass::operator<)
// VERIFIES 0x53F080 (IPXAddressClass::operator>=)
// VERIFIES 0x53F0B0 (IPXAddressClass::operator<=)
// VERIFIES 0x53F0E0 (IPXAddressClass::AsString)
// VERIFIES 0x53F1F0 (IPXAddressClass::SetProtocol)
// VERIFIES 0x53F200 (IPXAddressClass::SetPort)
// Expected values by hand, from the pseudocode and the two format strings
// in the executable's data (0x828158, 0x828144).
#include "ipx/ipxaddressclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Bytes(IPXAddressClass const & address, unsigned char const (&expected)[10])
{
	return std::memcmp(address.NetworkNumber, expected, 4) == 0
		&& std::memcmp(address.NodeAddress, expected + 4, 6) == 0;
}

unsigned char const Net[4] = {0x01, 0x02, 0x03, 0x04};
unsigned char const Node[6] = {0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

void NetworkProtocol()
{
	Check("the protocol starts as 1", IPXAddressClass::Protocol == 1);

	IPXAddressClass broadcast;
	unsigned char const allOnes[10] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	Check("a new address is all ones", Bytes(broadcast, allOnes));
	Check("and is the broadcast address", broadcast.IsBroadcast());

	IPXAddressClass address(Net, Node, 0x1234);
	unsigned char const full[10] = {0x01, 0x02, 0x03, 0x04, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
	Check("network and node are taken, the port is not", Bytes(address, full));
	Check("not broadcast", !address.IsBroadcast());

	// One byte short of broadcast, in the network and in the node.
	IPXAddressClass nearly;
	nearly.NetworkNumber[2] = 0xFE;
	Check("a network byte counts", !nearly.IsBroadcast());
	nearly.NetworkNumber[2] = 0xFF;
	nearly.NodeAddress[5] = 0;
	Check("a node byte counts", !nearly.IsBroadcast());

	IPXAddressClass set;
	set.Set(Net, Node, 0xFFFF);
	Check("Set does the same", Bytes(set, full));

	unsigned char net[4] = {9, 9, 9, 9};
	unsigned char node[6] = {9, 9, 9, 9, 9, 9};
	unsigned short port = 0x7777;
	address.Get(net, node, &port);
	Check("Get: network and node, the port untouched", std::memcmp(net, Net, 4) == 0
		&& std::memcmp(node, Node, 6) == 0 && port == 0x7777);
	std::memset(net, 9, 4);
	std::memset(node, 9, 6);
	address.Get(net, node);
	Check("Get without port", std::memcmp(net, Net, 4) == 0 && std::memcmp(node, Node, 6) == 0);
	std::memset(node, 9, 6);
	address.GetNode(node);
	Check("GetNode", std::memcmp(node, Node, 6) == 0);
	unsigned char const other[6] = {1, 2, 3, 4, 5, 6};
	IPXAddressClass changed = address;
	changed.SetNode(other);
	unsigned char const changedBytes[10] = {0x01, 0x02, 0x03, 0x04, 1, 2, 3, 4, 5, 6};
	Check("SetNode leaves the network", Bytes(changed, changedBytes));

	// Equality: node and network, a zero network on either side matching
	// any.
	IPXAddressClass same(Net, Node, 0);
	Check("equal", address == same && !(address != same));
	Check("another node", !(address == changed) && address != changed);
	unsigned char const net2[4] = {0x01, 0x02, 0x03, 0x05};
	IPXAddressClass otherNet(net2, Node, 0);
	Check("another network", !(address == otherNet) && address != otherNet);
	unsigned char const zero[4] = {0, 0, 0, 0};
	IPXAddressClass anyNet(zero, Node, 0);
	Check("a zero network on the right matches", address == anyNet && !(address != anyNet));
	Check("a zero network on the left matches", anyNet == otherNet && !(anyNet != otherNet));
	IPXAddressClass anyNetOther(zero, other, 0);
	Check("a zero network still needs the node", !(address == anyNetOther) && address != anyNetOther);
	// The last two node bytes count under this protocol.
	IPXAddressClass tail = address;
	tail.NodeAddress[5] = 0x10;
	Check("node byte 5 counts", !(address == tail) && address != tail && !address.IsSameNode(tail));
	Check("same node, other network", address.IsSameNode(otherNet));

	// Ordering: the ten bytes as unsigned bytes, the network first.
	Check("less by the network", address < otherNet && address <= otherNet && !(address > otherNet)
		&& !(address >= otherNet));
	Check("greater by the network", otherNet > address && otherNet >= address && !(otherNet < address)
		&& !(otherNet <= address));
	Check("equal orders both ways", address <= same && address >= same && !(address < same) && !(address > same));
	Check("less by the last node byte", address < tail && tail > address);
	// 0x80 is above 0x7F: unsigned bytes.
	IPXAddressClass high = address;
	high.NetworkNumber[0] = 0x80;
	IPXAddressClass low = address;
	low.NetworkNumber[0] = 0x7F;
	Check("unsigned bytes", high > low && low < high && !(high <= low));
	// The first byte outweighs all later ones.
	Check("the first difference decides", anyNetOther < address && broadcast > address);

	Check("the text of this address", std::strcmp(address.AsString(nullptr), "01 02 03 04 : 0A 0B 0C 0D 0E 0F") == 0);
	Check("the text of another", std::strcmp(address.AsString(&broadcast), "FF FF FF FF : FF FF FF FF FF FF") == 0);
	Check("one shared buffer", address.AsString(nullptr) == broadcast.AsString(nullptr));

	// SetPort does nothing under this protocol.
	IPXAddressClass ported = address;
	ported.SetPort(0xBEEF);
	Check("SetPort is idle", Bytes(ported, full));
}

void PortProtocol()
{
	IPXAddressClass::SetProtocol(2);
	Check("the protocol is set", IPXAddressClass::Protocol == 2);

	IPXAddressClass address(Net, Node, 0x1234);
	unsigned char const ported[10] = {0x34, 0x12, 0x00, 0x00, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
	Check("the port replaces the network", Bytes(address, ported));
	IPXAddressClass set;
	set.Set(nullptr, Node, 0x1234);
	Check("Set does not read the network", Bytes(set, ported));

	unsigned char net[4] = {9, 9, 9, 9};
	unsigned char node[6] = {9, 9, 9, 9, 9, 9};
	unsigned short port = 0;
	address.Get(net, node, &port);
	Check("Get: node and port, the network untouched", std::memcmp(node, Node, 6) == 0 && port == 0x1234
		&& net[0] == 9 && net[3] == 9);
	address.Get(net, node);
	Check("Get without port still copies the four bytes", net[0] == 0x34 && net[1] == 0x12 && net[2] == 0
		&& net[3] == 0);

	// Broadcast: the node alone.
	IPXAddressClass broadcast;
	broadcast.SetPort(1234);
	Check("SetPort writes the first two bytes", broadcast.NetworkNumber[0] == 0xD2 && broadcast.NetworkNumber[1] == 0x04
		&& broadcast.NetworkNumber[2] == 0xFF && broadcast.NetworkNumber[3] == 0xFF);
	Check("broadcast by the node alone", broadcast.IsBroadcast());
	Check("an ordinary node is not", !address.IsBroadcast());

	// Equality: the first four node bytes and the port.
	IPXAddressClass tail = address;
	tail.NodeAddress[4] = 0x77;
	tail.NodeAddress[5] = 0x78;
	tail.NetworkNumber[2] = 0x55;
	tail.NetworkNumber[3] = 0x66;
	Check("the last node bytes and the upper network bytes do not count", address == tail && !(address != tail)
		&& address.IsSameNode(tail));
	IPXAddressClass otherPort = address;
	otherPort.SetPort(0x1235);
	Check("another port", !(address == otherPort) && address != otherPort && address.IsSameNode(otherPort));
	IPXAddressClass otherHost = address;
	otherHost.NodeAddress[3] = 0x0C;
	Check("another host", !(address == otherHost) && address != otherHost && !address.IsSameNode(otherHost));
	// A zero port is no wildcard.
	IPXAddressClass zeroPort = address;
	zeroPort.SetPort(0);
	Check("a zero port matches nothing else", !(address == zeroPort) && address != zeroPort);

	// The ordering still takes all ten bytes.
	Check("ordering by every byte", address < tail && tail > address && address <= tail && !(address >= tail));

	// Text: the first four node bytes and this object's port, also for
	// another address.
	Check("the text of this address", std::strcmp(address.AsString(nullptr), "10.11.12.13 ; 4660") == 0);
	unsigned char const host[6] = {192, 168, 0, 255, 1, 2};
	IPXAddressClass remote(nullptr, host, 80);
	Check("the text of the remote itself", std::strcmp(remote.AsString(nullptr), "192.168.0.255 ; 80") == 0);
	Check("another address is printed with this one's port", std::strcmp(address.AsString(&remote),
		"192.168.0.255 ; 4660") == 0);
	IPXAddressClass bigPort(nullptr, host, 0xFFFF);
	Check("the port is unsigned 16 bit", std::strcmp(bigPort.AsString(nullptr), "192.168.0.255 ; 65535") == 0);

	// Any value but 1 behaves as "not the network protocol" for Set, and
	// only 2 as the port protocol for the comparisons.
	IPXAddressClass::SetProtocol(0);
	IPXAddressClass odd(Net, Node, 0x0102);
	unsigned char const oddBytes[10] = {0x02, 0x01, 0x00, 0x00, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
	Check("protocol 0: Set stores the port", Bytes(odd, oddBytes));
	IPXAddressClass oddTail = odd;
	oddTail.NodeAddress[5] = 0;
	Check("protocol 0: the whole node is compared", !(odd == oddTail) && odd != oddTail && !odd.IsSameNode(oddTail));
	odd.SetPort(7);
	Check("protocol 0: SetPort is idle", Bytes(odd, oddBytes));
	IPXAddressClass oddBroadcast;
	oddBroadcast.NetworkNumber[0] = 0;
	Check("protocol 0: broadcast by the node alone", oddBroadcast.IsBroadcast());

	IPXAddressClass::SetProtocol(1);
}

} // namespace

int main()
{
	NetworkProtocol();
	PortProtocol();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
