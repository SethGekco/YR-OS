// VERIFIES 0x76AC90
// VERIFIES 0x76ABA0
// VERIFIES 0x76B180
// VERIFIES 0x76B7B0
// VERIFIES 0x7B0220
// VERIFIES 0x7B02A0
// VERIFIES 0x7B0090
// VERIFIES 0x7B00D0
// VERIFIES 0x7B0110
// VERIFIES 0x7B0150
// VERIFIES 0x7B0190
// VERIFIES 0x7B01D0
// The World Domination Tour state read from the server's packet (wave
// 24w): the fields of a current cycle's packet, its MPVC territory records
// and HSVC grid; a previous cycle's (TOTK); a NACK; the territory vector's
// copy; the online code's current and previous states and campaigns; the
// static pointers empty at the start. Expected values by hand from the
// disassembly (the record bytes each field comes from are in wol/wdt.h).
#include "packet/fieldclass.h"
#include "packet/packetclass.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Bytes = std::vector<unsigned char>;

// One MPVC record of 0x2C bytes.
Bytes Record(unsigned char seed)
{
	Bytes record(0x2C, 0);
	record[0] = 0x01;
	record[1] = seed;
	record[2] = 0x85;          // UnitCount 5
	record[3] = 0x87;          // TechLevel 7
	record[4] = 0x27;          // unknown_10 0x2710
	record[5] = 0x10;
	record[6] = 0x80 + 0x21;   // kind 0x21: unknown_1C 1, unknown_1D 2
	record[7] = 0x83;          // unknown_1E 3
	record[8] = 0x81;
	record[9] = 0x82;
	record[10] = 0x84;
	record[11] = 0x8A;         // Resources 10
	for (int i = 12; i < 36; ++i) {
		record[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i < 24 ? 0x80 + i : i); // the top bit cleared
	}
	record[36] = 0x11;
	record[37] = 0x22;
	record[38] = 0x33;
	record[39] = 0x44;         // unknown_3C 0x11223344
	record[40] = 0x00;
	record[41] = 0x00;
	record[42] = 0x07;
	record[43] = seed;         // unknown_38 0x700 + seed
	return record;
}

std::vector<char> Wire(PacketClass & packet)
{
	int size = 0;
	char * const wire = packet.Create_Comms_Packet(size);
	std::vector<char> copy(wire, wire + size);
	::operator delete(wire);
	return copy;
}

void Add_Blob(PacketClass & packet, char const * id, Bytes const & bytes)
{
	packet.AddField(new FieldClass(id, bytes.data(), static_cast<int>(bytes.size())));
}

void TestCurrentCycle()
{
	PacketClass packet;
	packet.AddField(new FieldClass("CRTK", static_cast<unsigned long>(2)));
	packet.AddField(new FieldClass("CYLN", static_cast<unsigned long>(7)));
	packet.AddField(new FieldClass("CMID", static_cast<unsigned char>(1)));
	packet.AddField(new FieldClass("CYID", static_cast<unsigned long>(42)));
	packet.AddField(new FieldClass("TICC", static_cast<unsigned long>(9)));
	Add_Blob(packet, "WURL", Bytes{'u', 'r', 'l', 0});
	Add_Blob(packet, "SDSC", Bytes{'s', 0});
	Add_Blob(packet, "LDSC", Bytes{'l', 'o', 0});
	Bytes territories = Record(2);
	Bytes const second = Record(3);
	territories.insert(territories.end(), second.begin(), second.end());
	Add_Blob(packet, "MPVC", territories);
	// Two territories, three turns: rows of one byte (cells of two bits
	// from the low end).
	Add_Blob(packet, "HSVC", Bytes{0x09, 0x06, 0x00});
	std::vector<char> const wire = Wire(packet);

	rc_ptr<WDTState> made;
	Check("make: answers the result", WDTState::Make(&made, wire.data()) == &made); // 0x76ABA0
	auto * const state = static_cast<WDTState *>(made.Pointer);
	Check("make: a state held once", state != nullptr && state->RefCount == 1);
	if (state == nullptr) {
		return;
	}
	Check("current cycle", !state->PreviousCycle && !state->Is_Previous_Cycle());
	Check("turns: CRTK + 1, length CYLN + 1", state->unknown_24 == 3 && state->unknown_1C == 8);
	Check("CMID, CYID, TICC", state->Europe == 1 && state->unknown_18 == 42 && state->unknown_28 == 9);
	Check("the blocks", std::strcmp(reinterpret_cast<char *>(state->unknown_10), "url") == 0
		&& std::strcmp(reinterpret_cast<char *>(state->unknown_08), "s") == 0
		&& std::strcmp(reinterpret_cast<char *>(state->unknown_0C), "lo") == 0);
	Check("two territories", state->unknown_20 == 2 && state->Territories.Count == 2);
	auto const * const first = static_cast<WDTTerritory const *>(state->Territories.Items[0].Pointer);
	auto const * const other = static_cast<WDTTerritory const *>(state->Territories.Items[1].Pointer);
	Check("territories: keys in order", first != nullptr && other != nullptr && first->Key == 0 && other->Key == 1);
	if (first != nullptr && other != nullptr) {
		Check("territory: words", first->unknown_0C == 0x0102 && other->unknown_0C == 0x0103
			&& first->unknown_10 == 10000);
		Check("territory: bytes less 0x80", first->UnitCount == 5 && first->TechLevel == 7 && first->unknown_12 == 1
			&& first->unknown_13 == 2 && first->unknown_14 == 4 && first->unknown_1E == 3 && first->Resources == 10);
		Check("territory: the kind's nibbles", first->unknown_1C == 1 && first->unknown_1D == 2);
		// [12..20] -> +0x1F.., [21..26] -> [12..17], [27..29] -> [9..11],
		// [30..35] -> [18..23]; 0x80 + i read as i.
		bool order = true;
		for (int i = 0; i < 9; ++i) {
			order = order && first->unknown_1F[i] == 12 + i;
		}
		for (int i = 0; i < 6; ++i) {
			order = order && first->unknown_1F[12 + i] == (21 + i < 24 ? 21 + i : 21 + i);
		}
		for (int i = 0; i < 3; ++i) {
			order = order && first->unknown_1F[9 + i] == 27 + i;
		}
		for (int i = 0; i < 6; ++i) {
			order = order && first->unknown_1F[18 + i] == 30 + i;
		}
		Check("territory: the 24 bytes in the record's order", order);
		Check("territory: the big-endian words", first->unknown_3C == 0x11223344 && first->unknown_38 == 0x702
			&& other->unknown_38 == 0x703);
		Check("territory: held by the state and the vector", first->RefCount == 1);
	}
	Check("grid: rows of the turns", state->Has_Grid() && state->Grid[0][0] == 1 && state->Grid[0][1] == 2
		&& state->Grid[1][0] == 2 && state->Grid[1][1] == 1 && state->Grid[2][0] == 0 && state->Grid[2][1] == 0);

	// The vector copy (0x76B7B0): the items Assigned, the capacity copied.
	VectorClass<WDTTerritoryPointer> copy;
	copy = state->Territories;
	Check("copy: capacity and items", copy.Capacity == state->Territories.Capacity && copy.IsAllocated
		&& copy.Items[0].Pointer == state->Territories.Items[0].Pointer
		&& copy.Items[1].Pointer == state->Territories.Items[1].Pointer);
	Check("copy: references raised", first != nullptr && first->RefCount == 2);
	VectorClass<WDTTerritoryPointer> empty;
	copy = empty;
	Check("copy of an empty vector: no block", copy.Capacity == 0 && copy.Items == nullptr && !copy.IsAllocated);
	Check("copy: references dropped", first != nullptr && first->RefCount == 1);

	// Read_Territories again: short data.
	Check("records: below 0x1C bytes false", !state->Read_Territories(territories.data(), 0x1B)
		&& state->unknown_20 == 0);
	int const before = state->Territories.Count;
	Check("records: a short second record false, the first kept",
		!state->Read_Territories(territories.data(), 0x2C + 0x10) && state->unknown_20 == 1
		&& state->Territories.Count == before + 1);
}

void TestPreviousCycle()
{
	PacketClass packet;
	packet.AddField(new FieldClass("TOTK", static_cast<unsigned long>(4)));
	packet.AddField(new FieldClass("CRTK", static_cast<unsigned long>(1)));
	packet.AddField(new FieldClass("TICC", static_cast<unsigned long>(9)));
	packet.AddField(new FieldClass("MPVC", Record(2).data(), 0x2C));
	// 30 territories, five turns: eight bytes a row.
	Bytes grid(40, 0);
	grid[8] = 0x03; // turn 1, territory 0: 3
	Add_Blob(packet, "HSVC", grid);
	std::vector<char> const wire = Wire(packet);
	rc_ptr<WDTState> made;
	WDTState::Make(&made, wire.data());
	auto * const state = static_cast<WDTState *>(made.Pointer);
	Check("previous: made", state != nullptr);
	if (state == nullptr) {
		return;
	}
	Check("previous: the flag", state->PreviousCycle && state->Is_Previous_Cycle());
	Check("previous: TOTK + 1 both", state->unknown_1C == 5 && state->unknown_24 == 5);
	Check("previous: 30 territories, none read, TICC 0", state->unknown_20 == 30 && state->Territories.Count == 0
		&& state->unknown_28 == 0);
	Check("previous: the grid", state->Has_Grid() && state->Grid[1][0] == 3 && state->Grid[0][0] == 0);
	Check("previous: empty blocks", state->unknown_08 != nullptr && state->unknown_0C != nullptr
		&& state->unknown_10 != nullptr);
}

void TestNack()
{
	PacketClass packet;
	packet.AddField(new FieldClass("NACK", static_cast<unsigned long>(1)));
	packet.AddField(new FieldClass("CRTK", static_cast<unsigned long>(5)));
	std::vector<char> const wire = Wire(packet);
	rc_ptr<WDTState> made;
	WDTState::Make(&made, wire.data());
	auto * const state = static_cast<WDTState *>(made.Pointer);
	Check("nack: nothing read", state != nullptr && state->unknown_24 == 0 && state->unknown_08 == nullptr
		&& !state->Has_Grid() && state->Territories.Count == 0 && !state->PreviousCycle);
}

void TestCurrentAndPrevious()
{
	PacketClass packet;
	packet.AddField(new FieldClass("CRTK", static_cast<unsigned long>(0)));
	packet.AddField(new FieldClass("CYID", static_cast<unsigned long>(12)));
	Add_Blob(packet, "HSVC", Bytes{0});
	std::vector<char> const wire = Wire(packet);
	rc_ptr<WDTState> made;
	WDTState::Make(&made, wire.data());
	WOL::Set_Current_WDT_State(made); // 0x7B0220
	Check("current: the state", WOL::CurrentWDTState.Pointer == made.Pointer && made.Pointer->RefCount >= 2);
	auto const * const current = static_cast<WorldDominationTour::Campaign const *>(WOL::CurrentCampaign.Pointer);
	Check("current: a campaign of it", current != nullptr && current->Properties.Pointer != nullptr
		&& static_cast<WorldDominationTour::CampaignProperties const *>(current->Properties.Pointer)->State.Pointer
			== made.Pointer);
	Check("current: the campaign held once", current != nullptr && current->RefCount == 1);
	Check("current: the previous untouched", WOL::PreviousWDTState.Pointer == nullptr
		&& WOL::PreviousCampaign.Pointer == nullptr);
	WOL::Set_Previous_WDT_State(made); // 0x7B02A0
	auto const * const previous = static_cast<WorldDominationTour::Campaign const *>(WOL::PreviousCampaign.Pointer);
	Check("previous: the state and a campaign", WOL::PreviousWDTState.Pointer == made.Pointer && previous != nullptr
		&& previous != current
		&& static_cast<WorldDominationTour::CampaignProperties const *>(previous->Properties.Pointer)->State.Pointer
			== made.Pointer);
	WOL::Set_Current_WDT_State(rc_ptr<WDTState>());
	Check("current: none, no campaign", WOL::CurrentWDTState.Pointer == nullptr
		&& WOL::CurrentCampaign.Pointer != nullptr);
	WOL::PreviousWDTState.Assign(nullptr);
	WOL::PreviousCampaign.Assign(nullptr);
	WOL::CurrentCampaign.Assign(nullptr);
}

} // namespace

int main()
{
	// The static initializers: every pointer and block empty.
	Check("statics: empty at the start", WOL::CurrentWDTState.Pointer == nullptr
		&& WOL::PreviousWDTState.Pointer == nullptr && WOL::CurrentCampaign.Pointer == nullptr
		&& WOL::PreviousCampaign.Pointer == nullptr && WOL::WDTBlockA.Block == nullptr
		&& WOL::WDTBlockB.Block == nullptr);
	::mkdir("w24w_wdtstate.d", 0755);
	Check("the test's directory", ::chdir("w24w_wdtstate.d") == 0);
	TestCurrentCycle();
	TestPreviousCycle();
	TestNack();
	TestCurrentAndPrevious();
	Check("back out", ::chdir("..") == 0);
	if (failures == 0) {
		std::printf("w24w_wdtstate: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
