#pragma once

// Element types of vector instantiations in 0x401000-0x4FFFFF that the tree
// has no other use for yet (wave 15b, lower range); lowervectors.cpp holds
// the instantiations.

// A COM connection point's sink record (RTTI tagCONNECTDATA, 8 bytes): the
// sink's interface and the cookie it was advised under. The executable's
// vectors of it (vtables 0x7E5C84 and 0x7E5CC4) compare both words, the
// cookie first.
struct ConnectionData
{
	void * Sink = nullptr;  // +0x00 pUnk
	unsigned long Cookie = 0; // +0x04 dwCookie

	friend bool operator==(ConnectionData const & left, ConnectionData const & right)
	{
		return left.Cookie == right.Cookie && left.Sink == right.Sink;
	}
};
