#include "ipx/ipxaddressclass.h"

#include <cstdio>
#include <cstring>

int IPXAddressClass::Protocol = 1; // as the executable's data has it

namespace {

// The shared text buffer at 0xAA047C. Its size in the executable is not
// known; both formats stay under 32 characters.
char AddressText[64];

// The original's `repz cmpsb` over the ten bytes with the sign taken from
// the first difference: -1, 0 or 1.
int CompareBytes(IPXAddressClass const & left, IPXAddressClass const & right)
{
	unsigned char const * const a = left.NetworkNumber;
	unsigned char const * const b = right.NetworkNumber;
	for (int i = 0; i < 4; ++i) {
		if (a[i] != b[i]) {
			return a[i] < b[i] ? -1 : 1;
		}
	}
	for (int i = 0; i < 6; ++i) {
		if (left.NodeAddress[i] != right.NodeAddress[i]) {
			return left.NodeAddress[i] < right.NodeAddress[i] ? -1 : 1;
		}
	}
	return 0;
}

bool NetworkIsZero(IPXAddressClass const & address)
{
	return address.NetworkNumber[0] == 0 && address.NetworkNumber[1] == 0
		&& address.NetworkNumber[2] == 0 && address.NetworkNumber[3] == 0;
}

} // namespace

// gamemd 0x53ECB0 IPXAddressClass::IPXAddressClass() (?)
IPXAddressClass::IPXAddressClass()
{
	std::memset(NetworkNumber, 0xFF, sizeof(NetworkNumber));
	std::memset(NodeAddress, 0xFF, sizeof(NodeAddress));
}

// gamemd 0x53ECE0 IPXAddressClass::IPXAddressClass(unsigned char const *, unsigned char const *, unsigned short) (?)
IPXAddressClass::IPXAddressClass(unsigned char const * network, unsigned char const * node, unsigned short port)
{
	Set(network, node, port);
}

// gamemd 0x53ED20 IPXAddressClass::Set(unsigned char const *, unsigned char const *, unsigned short) (?)
void IPXAddressClass::Set(unsigned char const * network, unsigned char const * node, unsigned short port)
{
	std::memcpy(NodeAddress, node, sizeof(NodeAddress));
	if (Protocol == ProtocolNetwork) {
		std::memcpy(NetworkNumber, network, sizeof(NetworkNumber));
		return;
	}
	NetworkNumber[0] = static_cast<unsigned char>(port & 0xFF);
	NetworkNumber[1] = static_cast<unsigned char>(port >> 8);
	NetworkNumber[2] = 0;
	NetworkNumber[3] = 0;
}

// gamemd 0x53ED60 IPXAddressClass::Get(unsigned char *, unsigned char *, unsigned short *) const (?)
void IPXAddressClass::Get(unsigned char * network, unsigned char * node, unsigned short * port) const
{
	std::memcpy(node, NodeAddress, sizeof(NodeAddress));
	if (Protocol == ProtocolNetwork) {
		std::memcpy(network, NetworkNumber, sizeof(NetworkNumber));
		return;
	}
	*port = static_cast<unsigned short>(NetworkNumber[0] | (NetworkNumber[1] << 8));
}

// gamemd 0x53EDA0 IPXAddressClass::Get(unsigned char *, unsigned char *) const (?)
void IPXAddressClass::Get(unsigned char * network, unsigned char * node) const
{
	std::memcpy(node, NodeAddress, sizeof(NodeAddress));
	std::memcpy(network, NetworkNumber, sizeof(NetworkNumber));
}

// gamemd 0x53EDC0 IPXAddressClass::GetNode(unsigned char *) const (?)
void IPXAddressClass::GetNode(unsigned char * node) const
{
	std::memcpy(node, NodeAddress, sizeof(NodeAddress));
}

// gamemd 0x53EDE0 IPXAddressClass::SetNode(unsigned char const *) (?)
void IPXAddressClass::SetNode(unsigned char const * node)
{
	std::memcpy(NodeAddress, node, sizeof(NodeAddress));
}

// gamemd 0x53EE00 IPXAddressClass::IsBroadcast() const (?)
bool IPXAddressClass::IsBroadcast() const
{
	if (Protocol == ProtocolNetwork) {
		for (unsigned char const byte : NetworkNumber) {
			if (byte != 0xFF) {
				return false;
			}
		}
	}
	for (unsigned char const byte : NodeAddress) {
		if (byte != 0xFF) {
			return false;
		}
	}
	return true;
}

// gamemd 0x53EE70 IPXAddressClass::operator==(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator==(IPXAddressClass const & other) const
{
	if (Protocol == ProtocolPort) {
		return std::memcmp(NodeAddress, other.NodeAddress, 4) == 0
			&& NetworkNumber[0] == other.NetworkNumber[0] && NetworkNumber[1] == other.NetworkNumber[1];
	}
	if (NetworkIsZero(*this) || NetworkIsZero(other)) {
		return std::memcmp(NodeAddress, other.NodeAddress, sizeof(NodeAddress)) == 0;
	}
	return std::memcmp(NodeAddress, other.NodeAddress, sizeof(NodeAddress)) == 0
		&& std::memcmp(NetworkNumber, other.NetworkNumber, sizeof(NetworkNumber)) == 0;
}

// gamemd 0x53EF30 IPXAddressClass::IsSameNode(IPXAddressClass const &) const (?)
bool IPXAddressClass::IsSameNode(IPXAddressClass const & other) const
{
	return std::memcmp(NodeAddress, other.NodeAddress, Protocol != ProtocolPort ? 6 : 4) == 0;
}

// The same tests as operator== written out again, with the answers turned
// round.
// gamemd 0x53EF60 IPXAddressClass::operator!=(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator!=(IPXAddressClass const & other) const
{
	if (Protocol == ProtocolPort) {
		return !(std::memcmp(NodeAddress, other.NodeAddress, 4) == 0
			&& NetworkNumber[0] == other.NetworkNumber[0] && NetworkNumber[1] == other.NetworkNumber[1]);
	}
	if (NetworkIsZero(*this) || NetworkIsZero(other)) {
		return std::memcmp(NodeAddress, other.NodeAddress, sizeof(NodeAddress)) != 0;
	}
	return !(std::memcmp(NodeAddress, other.NodeAddress, sizeof(NodeAddress)) == 0
		&& std::memcmp(NetworkNumber, other.NetworkNumber, sizeof(NetworkNumber)) == 0);
}

// gamemd 0x53F020 IPXAddressClass::operator>(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator>(IPXAddressClass const & other) const
{
	return CompareBytes(*this, other) > 0;
}

// gamemd 0x53F050 IPXAddressClass::operator<(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator<(IPXAddressClass const & other) const
{
	return CompareBytes(*this, other) < 0;
}

// gamemd 0x53F080 IPXAddressClass::operator>=(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator>=(IPXAddressClass const & other) const
{
	return CompareBytes(*this, other) >= 0;
}

// gamemd 0x53F0B0 IPXAddressClass::operator<=(IPXAddressClass const &) const (?)
bool IPXAddressClass::operator<=(IPXAddressClass const & other) const
{
	return CompareBytes(*this, other) <= 0;
}

// gamemd 0x53F0E0 IPXAddressClass::AsString(IPXAddressClass const *) const (?)
char const * IPXAddressClass::AsString(IPXAddressClass const * address) const
{
	if (address == nullptr) {
		address = this;
	}
	unsigned char const * const node = address->NodeAddress;
	if (Protocol == ProtocolNetwork) {
		unsigned char const * const network = address->NetworkNumber;
		std::snprintf(AddressText, sizeof(AddressText), "%02X %02X %02X %02X : %02X %02X %02X %02X %02X %02X",
			network[0], network[1], network[2], network[3],
			node[0], node[1], node[2], node[3], node[4], node[5]);
		return AddressText;
	}
	// Quirk: the port is read through `this`, not through `address`.
	unsigned const port = static_cast<unsigned>(NetworkNumber[0] | (NetworkNumber[1] << 8));
	std::snprintf(AddressText, sizeof(AddressText), "%d.%d.%d.%d ; %d",
		node[0], node[1], node[2], node[3], static_cast<int>(port));
	return AddressText;
}

// gamemd 0x53F1F0 IPXAddressClass::SetProtocol(int) (?)
void IPXAddressClass::SetProtocol(int protocol)
{
	Protocol = protocol;
}

// gamemd 0x53F200 IPXAddressClass::SetPort(unsigned short) (?)
void IPXAddressClass::SetPort(unsigned short port)
{
	if (Protocol == ProtocolPort) {
		NetworkNumber[0] = static_cast<unsigned char>(port & 0xFF);
		NetworkNumber[1] = static_cast<unsigned char>(port >> 8);
	}
}
