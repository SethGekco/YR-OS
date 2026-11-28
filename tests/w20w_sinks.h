#pragma once

// The online event sinks the WOL tests drive (wave 20a, WOL pass; the
// slot rule's fakes, kept here and not in tests/fakes.h: MERGE into
// fakes.h at the reconciliation). Every event slot of both sinks is
// converted since wave 24w, so the stand-ins fill none: they are the real
// objects, the tests calling their slots by qualified name. Stub and
// Unconverted are kept for the tests that check no stub was reached (none
// can be now). The objects are made with new (Release frees them with
// operator delete) and have no members of their own to destroy.
#include "wol/eventsinks.h"

namespace W20wSinks {

inline int & Unconverted()
{
	static int calls = 0;
	return calls;
}

inline long Stub()
{
	++Unconverted();
	return 0x7FFFFFFF;
}

class ChatSink final : public WOL::ChatEventSinkObject
{
};

class NetUtilSink final : public WOL::NetUtilEventSinkObject
{
};

} // namespace W20wSinks
