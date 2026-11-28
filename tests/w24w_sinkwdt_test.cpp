// The net-util sink's world domination state (wave 24w): a failure or an
// empty packet sets event 5 only; a NACK (no grid) sets event 11 and keeps
// both states; a current cycle's state becomes CurrentWDTState with
// NextWDTStateTime now plus its TICC; a previous cycle's becomes
// PreviousWDTState; each sets event 11. The sink is W20wSinks's, its slot
// called by its qualified name. Expected values by hand from the
// disassembly.
// VERIFIES 0x7A2FE0
#include "packet/fieldclass.h"
#include "packet/packetclass.h"
#include "platform/window.h"
#include "session/wol.h"
#include "w20w_sinks.h"
#include "wol/eventsinks.h"
#include "wol/wdt.h"

#include <cstdio>
#include <ctime>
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

char EventMarks[18];
std::vector<int> Sets;

using Bytes = std::vector<unsigned char>;

std::vector<unsigned char> Wire(PacketClass & packet)
{
	int size = 0;
	char * const wire = packet.Create_Comms_Packet(size);
	std::vector<unsigned char> copy(wire, wire + size);
	::operator delete(wire);
	return copy;
}

void Add_Blob(PacketClass & packet, char const * id, Bytes const & bytes)
{
	packet.AddField(new FieldClass(id, bytes.data(), static_cast<int>(bytes.size())));
}

long State(W20wSinks::NetUtilSink * sink, int res, std::vector<unsigned char> & wire)
{
	return sink->WOL::CNetUtilEventSink::OnWDTState(res, wire.data(), static_cast<int>(wire.size()));
}

} // namespace

int main()
{
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	auto * const sink = new W20wSinks::NetUtilSink;

	// A failure, an empty packet: event 5.
	std::vector<unsigned char> none;
	Check("failure: 0", sink->WOL::CNetUtilEventSink::OnWDTState(-1, nullptr, 4) == 0);
	Check("empty: 0", State(sink, 0, none) == 0);
	Check("failure, empty: event 5 twice", Sets == std::vector<int>{5, 5});

	// A NACK: no grid, both states kept.
	Sets.clear();
	PacketClass nack;
	nack.AddField(new FieldClass("NACK", static_cast<unsigned long>(1)));
	std::vector<unsigned char> nackWire = Wire(nack);
	WOL::NextWDTStateTime = 5;
	Check("nack: 0", State(sink, 0, nackWire) == 0);
	Check("nack: event 11, nothing kept", Sets == std::vector<int>{11} && WOL::CurrentWDTState.Pointer == nullptr
		&& WOL::PreviousWDTState.Pointer == nullptr && WOL::NextWDTStateTime == 5);

	// A current cycle's state.
	Sets.clear();
	PacketClass current;
	current.AddField(new FieldClass("CRTK", static_cast<unsigned long>(0)));
	current.AddField(new FieldClass("TICC", static_cast<unsigned long>(300)));
	Add_Blob(current, "HSVC", Bytes{0});
	std::vector<unsigned char> currentWire = Wire(current);
	int const before = static_cast<int>(std::time(nullptr));
	Check("current: 0", State(sink, 0, currentWire) == 0);
	int const after = static_cast<int>(std::time(nullptr));
	auto const * const kept = static_cast<WDTState const *>(WOL::CurrentWDTState.Pointer);
	Check("current: kept", kept != nullptr && kept->unknown_28 == 300 && !kept->Is_Previous_Cycle()
		&& WOL::PreviousWDTState.Pointer == nullptr);
	Check("current: the next ask", WOL::NextWDTStateTime >= before + 300 && WOL::NextWDTStateTime <= after + 300);
	Check("current: event 11", Sets == std::vector<int>{11});

	// A previous cycle's state.
	Sets.clear();
	PacketClass previous;
	previous.AddField(new FieldClass("TOTK", static_cast<unsigned long>(0)));
	previous.AddField(new FieldClass("CRTK", static_cast<unsigned long>(0)));
	Add_Blob(previous, "HSVC", Bytes(8, 0)); // 30 territories, one turn
	std::vector<unsigned char> previousWire = Wire(previous);
	WOL::NextWDTStateTime = 7;
	Check("previous: 0", State(sink, 0, previousWire) == 0);
	auto const * const old = static_cast<WDTState const *>(WOL::PreviousWDTState.Pointer);
	Check("previous: kept", old != nullptr && old->Is_Previous_Cycle() && WOL::CurrentWDTState.Pointer == kept);
	Check("previous: no next ask", WOL::NextWDTStateTime == 7);
	Check("previous: event 11", Sets == std::vector<int>{11});
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	WOL::CurrentWDTState.Assign(nullptr);
	WOL::PreviousWDTState.Assign(nullptr);
	WOL::CurrentCampaign.Assign(nullptr);
	WOL::PreviousCampaign.Assign(nullptr);
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	if (failures == 0) {
		std::printf("w24w_sinkwdt: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
