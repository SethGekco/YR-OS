#pragma once

// The network address of a player's computer (YRpp IPX.h: ten bytes, four
// of network number and six of node address, in an object of twelve; YRpp names no methods, so the
// names here are by behavior). What the ten bytes mean depends on the
// protocol the game talks, a global every method consults:
//   1  the full address: network number and node (the value the
//      executable starts with);
//   2  the first two bytes are a port and the first four node bytes an
//      internet address ("%d.%d.%d.%d ; %d"); the other four bytes are
//      carried along and compared by nothing but the ordering operators.
// Converted from gamemd 0x53ECB0-0x53F200. Nothing here touches the
// network.
class IPXAddressClass
{
public:
	// (?) The two protocol values the methods test for.
	enum { ProtocolNetwork = 1, ProtocolPort = 2 };

	// (?) The protocol in force. Named by behavior.
	static int Protocol; // 0x828140

	// The broadcast address: all ten bytes 0xFF.
	IPXAddressClass();

	// As Set.
	IPXAddressClass(unsigned char const * network, unsigned char const * node, unsigned short port);

	// The node's six bytes are taken always. Under protocol 1 the network
	// number is the four bytes at `network` and `port` is ignored; under
	// any other the network number is zeroed and its first two bytes get
	// `port` (low byte first), `network` not being read.
	void Set(unsigned char const * network, unsigned char const * node, unsigned short port);

	// The reverse: `node` always; `network` under protocol 1, else `*port`
	// (the other pointer is not written).
	void Get(unsigned char * network, unsigned char * node, unsigned short * port) const;

	// Network number and node, whatever the protocol.
	void Get(unsigned char * network, unsigned char * node) const;

	void GetNode(unsigned char * node) const;
	void SetNode(unsigned char const * node);

	// Whether this is the broadcast address: under protocol 1 all ten
	// bytes 0xFF, under any other the six node bytes.
	bool IsBroadcast() const;

	// Protocol 2: the same internet address (the first four node bytes)
	// and the same port. Otherwise: the same node, and the same network
	// number unless either side's network number is all zero ("any
	// network").
	bool operator==(IPXAddressClass const & other) const;
	bool operator!=(IPXAddressClass const & other) const;

	// (?) Whether the two are the same computer: the first four node bytes
	// under protocol 2, all six otherwise.
	bool IsSameNode(IPXAddressClass const & other) const;

	// Ordering by the ten bytes as they stand, compared as unsigned bytes
	// from the first on, whatever the protocol.
	bool operator>(IPXAddressClass const & other) const;
	bool operator<(IPXAddressClass const & other) const;
	bool operator>=(IPXAddressClass const & other) const;
	bool operator<=(IPXAddressClass const & other) const;

	// The address as text, in a buffer every call shares (0xAA047C):
	// `address`, or this one when null. Protocol 1 prints the ten bytes in
	// hex ("%02X %02X %02X %02X : %02X ..."); any other prints the first
	// four node bytes in decimal and the port. Quirk: that port is always
	// this object's, also when another address was passed.
	char const * AsString(IPXAddressClass const * address) const;

	// Sets the protocol (the value arrives in ECX).
	static void SetProtocol(int protocol);

	// Under protocol 2 the first two bytes get `port`; nothing otherwise.
	void SetPort(unsigned short port);

	unsigned char NetworkNumber[4]; // +0x00
	unsigned char NodeAddress[6];   // +0x04
	// (?) Two bytes no method reads: the executable's object is twelve
	// bytes (copied as three words, held in arrays twelve bytes apart,
	// queued as twelve bytes of extra data). Zero here; the executable
	// leaves them as they were.
	unsigned char Unknown0A[2] = {}; // +0x0A
};
static_assert(sizeof(IPXAddressClass) == 12);
