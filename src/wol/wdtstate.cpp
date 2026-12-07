// The World Domination Tour state read from the server's packet, its
// territories and the online code's current and previous states (wol/
// wdt.h), wave 24w.

#include "wol/wdt.h"

#include <cstring>
#include <initializer_list>
#include <new>

#include "game/initialvalues.h"
#include "packet/packetclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"

namespace
{

// A block of `size` bytes (operator new 0x7C8E17, even for 0; null when it
// fails), zeroed unchecked (`rep stosd`, then `rep stosb`: through null, a
// fault). The sizes are a packet field's, 0xFFFF at most.
unsigned char * New_Zeroed(int size)
{
	auto * const block = static_cast<unsigned char *>(::operator new(static_cast<unsigned>(size), std::nothrow));
	if constexpr (Fixes::Enabled) {
		// FIX WDTStateBlockNoMemory (see the constructor): no zeroing of a
		// block not made.
		if (block == nullptr) {
			return nullptr;
		}
	}
	std::memset(block, 0, static_cast<unsigned>(size));
	return block;
}

// A record byte: the executable reads it whatever `length` says (only 0x1C
// bytes of a record are checked), on past the block when the last record
// is short.
unsigned char Record_Byte(unsigned char const * data, int length, int at)
{
	if constexpr (Fixes::Enabled) {
		// FIX WDTShortTerritoryRecord: the executable reads a short last
		// record's bytes past the MPVC block; this reads them as 0.
		if (at >= length) {
			return 0;
		}
	}
	(void)length;
	return data[at];
}

// A byte with its top bit cleared (`cmp 0x7F; jbe; add 0x80`).
unsigned char Low_Seven(unsigned char value)
{
	return value > 0x7F ? static_cast<unsigned char>(value + 0x80) : value;
}

} // namespace

// gamemd 0x76AC90 WDTState::WDTState(char const *) (?)
WDTState::WDTState(char const * packet)
{
	// RefCounted's part (+0x04 0), the territory vector's fields (Items and
	// Capacity 0, IsInitialized set, IsAllocated clear, its vtable 0x7F7260,
	// CapacityIncrement 10, Count 0) and the vtable 0x7F7250: the members'
	// initializers. The executable's operator new (0x7C8E17, 0x0C bytes)
	// answers null when it fails (the constructor is skipped) and the reads
	// below go through it.
	auto * const fields = new (std::nothrow) PacketClass(packet); // 0x625AF0
	if constexpr (Fixes::Enabled) {
		// FIX WDTStateNoPacket: the executable reads the fields through a
		// packet operator new could not make (null: a fault); this leaves
		// the state as initialized.
		if (fields == nullptr) {
			return;
		}
	}
	int sizeWURL = 0;
	int sizeHSVC = 0;
	int sizeSDSC = 0;
	int sizeLDSC = 0;
	int sizeMPVC = 0;
	int nack = 0;
	// unknown_08 .. Grid zeroed (+0x08 .. +0x28, +0x44): their initializers.
	if (!fields->Get_Field("NACK", nullptr, nack)) { // 0x848D00; 0x625FB0, the size only
		unsigned value = static_cast<unsigned>(unknown_1C);
		if (!fields->Get_Field("TOTK", value)) { // 0x848CF8; 0x625F60 into +0x1C
			PreviousCycle = false;                // +0x48
			unsigned turns = static_cast<unsigned>(unknown_24);
			fields->Get_Field("CRTK", turns);     // 0x848CF0
			unknown_24 = static_cast<int>(turns) + 1; // +0x24
			unsigned length = value;
			fields->Get_Field("CYLN", length);    // 0x848CE8
			unknown_1C = static_cast<int>(length) + 1; // +0x1C
		} else {
			PreviousCycle = true;
			unknown_1C = static_cast<int>(value) + 1;
			unknown_24 = static_cast<int>(value) + 1;
		}
		fields->Get_Field("WURL", nullptr, sizeWURL); // 0x848CE0
		fields->Get_Field("SDSC", nullptr, sizeSDSC); // 0x848CD8
		fields->Get_Field("LDSC", nullptr, sizeLDSC); // 0x848CD0
		if (!PreviousCycle) {
			fields->Get_Field("MPVC", nullptr, sizeMPVC); // 0x848CC8
		}
		fields->Get_Field("HSVC", nullptr, sizeHSVC); // 0x848CC0
		unknown_08 = New_Zeroed(sizeSDSC); // +0x08 (made, then zeroed after the others)
		unknown_0C = New_Zeroed(sizeLDSC); // +0x0C
		unknown_10 = New_Zeroed(sizeWURL); // +0x10
		unsigned char * const grid = New_Zeroed(sizeHSVC);
		unsigned char * territories = nullptr;
		if (!PreviousCycle) {
			territories = New_Zeroed(sizeMPVC);
		}
		if constexpr (Fixes::Enabled) {
			// FIX WDTStateBlockNoMemory: the executable zeroes the five
			// blocks and reads the packet's fields into them unchecked, so
			// one operator new could not make is written through (null: a
			// fault); this frees the blocks made and leaves the state as
			// read so far.
			if (unknown_08 == nullptr || unknown_0C == nullptr || unknown_10 == nullptr || grid == nullptr
				|| (!PreviousCycle && territories == nullptr)) {
				for (unsigned char ** const block : {&unknown_08, &unknown_0C, &unknown_10}) {
					::operator delete(*block);
					*block = nullptr;
				}
				::operator delete(grid);
				::operator delete(territories);
				delete fields;
				return;
			}
		}
		fields->Get_Field("CMID", Europe); // 0x848CB8; 0x625DB0 into +0x14
		unsigned campaign = static_cast<unsigned>(unknown_18);
		fields->Get_Field("CYID", campaign); // 0x848CB0
		unknown_18 = static_cast<int>(campaign); // +0x18
		if (!PreviousCycle) {
			unsigned ticc = static_cast<unsigned>(unknown_28);
			fields->Get_Field("TICC", ticc); // 0x848CA8
			unknown_28 = static_cast<int>(ticc); // +0x28
		} else {
			unknown_28 = 0;
		}
		fields->Get_Field("SDSC", unknown_08, sizeSDSC);
		fields->Get_Field("LDSC", unknown_0C, sizeLDSC);
		fields->Get_Field("WURL", unknown_10, sizeWURL);
		if (!PreviousCycle) {
			fields->Get_Field("MPVC", territories, sizeMPVC);
		}
		fields->Get_Field("HSVC", grid, sizeHSVC);
		if (!PreviousCycle) {
			Read_Territories(territories, sizeMPVC); // 0x76B180
		} else {
			unknown_20 = 30; // +0x20
		}
		Build_Grid(grid, static_cast<unsigned>(sizeHSVC)); // 0x76B0A0
		::operator delete(grid); // 0x7C8B3D
		if (!PreviousCycle) {
			::operator delete(territories);
		}
	}
	delete fields; // 0x625AB0, 0x7C8B3D
}

// gamemd 0x76ABA0 WDTState::Make(rc_ptr<WDTState> *, char const *) (?)
rc_ptr<WDTState> * WDTState::Make(rc_ptr<WDTState> * result, char const * packet)
{
	WDTState * const state = new (std::nothrow) WDTState(packet); // 0x7C8E17, 0x4C bytes; 0x76AC90
	result->Assign(state); // 0x65D430, 0x7F70EC, 0x65D480
	return result;
}

// gamemd 0x76B180 WDTState::Read_Territories(unsigned char const *, int) (?)
bool WDTState::Read_Territories(unsigned char const * data, int length)
{
	unknown_20 = 0; // +0x20
	if (length < 0x1C) {
		return false;
	}
	for (int at = 0; at < length; at += 0x2C) {
		if (length < at + 0x1C) { // quirk kept: the record is 0x2C bytes
			return false;
		}
		// operator new (0x7C8E17, 0x40 bytes; 0x76AAF0), null when it
		// fails.
		WDTTerritory * const made = GameNew<WDTTerritory>();
		if constexpr (Fixes::Enabled) {
			// FIX WDTTerritoryAllocFailed: the executable writes the
			// record through the null a failed allocation gives (a fault);
			// this stops reading the territories.
			if (made == nullptr) {
				return false;
			}
		}
		rc_ptr<WDTTerritory> const territory(made); // 0x76B790
		auto const byte = [data, length, at](int index) {
			return Record_Byte(data, length, at + index);
		};
		made->Key = unknown_20; // +0x08
		made->unknown_0C = static_cast<short>((byte(0) << 8) + byte(1)); // +0x0C
		made->UnitCount = static_cast<unsigned char>(byte(2) - 0x80); // +0x0E
		made->TechLevel = static_cast<unsigned char>(byte(3) - 0x80); // +0x0F
		made->unknown_10 = static_cast<short>((byte(4) << 8) + byte(5)); // +0x10
		unsigned const kind = static_cast<unsigned>(byte(6)) - 0x80u;
		made->unknown_1C = static_cast<unsigned char>(kind & 0x0F);        // +0x1C
		made->unknown_1D = static_cast<unsigned char>((kind >> 4) & 0x0F); // +0x1D
		made->unknown_1E = static_cast<unsigned char>(byte(7) - 0x80);    // +0x1E
		made->unknown_12 = static_cast<unsigned char>(byte(8) - 0x80);    // +0x12
		made->unknown_13 = static_cast<unsigned char>(byte(9) - 0x80);    // +0x13
		made->unknown_14 = static_cast<unsigned char>(byte(10) - 0x80);   // +0x14
		made->Resources = static_cast<int>(static_cast<unsigned>(byte(11)) - 0x80u); // +0x18
		for (int i = 0; i < 9; ++i) { // +0x1F .. +0x27
			made->unknown_1F[i] = Low_Seven(byte(12 + i));
		}
		for (int i = 0; i < 6; ++i) { // +0x2B .. +0x30
			made->unknown_1F[12 + i] = Low_Seven(byte(21 + i));
		}
		for (int i = 0; i < 3; ++i) { // +0x28 .. +0x2A
			made->unknown_1F[9 + i] = Low_Seven(byte(27 + i));
		}
		for (int i = 0; i < 6; ++i) { // +0x31 .. +0x36
			made->unknown_1F[18 + i] = Low_Seven(byte(30 + i));
		}
		made->unknown_3C = static_cast<int>((static_cast<unsigned>(byte(36)) << 24) + (byte(37) << 16)
			+ (byte(38) << 8) + byte(39)); // +0x3C
		made->unknown_38 = static_cast<int>((static_cast<unsigned>(byte(40)) << 24) + (byte(41) << 16)
			+ (byte(42) << 8) + byte(43)); // +0x38
		// AddItem in line on the vector at +0x2C.
		if (Territories.Count < Territories.Capacity
			|| ((Territories.IsAllocated || Territories.Capacity == 0) && Territories.CapacityIncrement > 0
				&& Territories.SetCapacity(Territories.Capacity + Territories.CapacityIncrement, nullptr))) { // slot 2
			int const slot = Territories.Count++;
			Territories.Items[slot].Assign(territory.Pointer); // 0x65D480
		}
		++unknown_20;
	} // `territory` released (0x7EBFA4, 0x65D460)
	return true;
}

// gamemd 0x7B0220 WOL::Set_Current_WDT_State(rc_ptr<WDTState> const &) (?)
void WOL::Set_Current_WDT_State(rc_ptr<WDTState> const & state)
{
	CurrentWDTState.Assign(state.Pointer); // 0xB77F58; 0x65D480
	rc_ptr<WorldDominationTour::CampaignProperties> properties;
	WorldDominationTour::CampaignProperties::Make(&properties, state); // 0x76BE90
	rc_ptr<WorldDominationTour::Campaign> campaign;
	WorldDominationTour::Campaign::Make(&campaign, InitialValues::g_b73e40, properties); // 0x764B30
	CurrentCampaign.Assign(campaign.Pointer); // 0xB77F68
} // the campaign (0x7F6F24) and the properties (0x7F6F6C) released (0x65D460)

// gamemd 0x7B02A0 WOL::Set_Previous_WDT_State(rc_ptr<WDTState> const &) (?)
void WOL::Set_Previous_WDT_State(rc_ptr<WDTState> const & state)
{
	PreviousWDTState.Assign(state.Pointer); // 0xB77F70
	rc_ptr<WorldDominationTour::CampaignProperties> properties;
	WorldDominationTour::CampaignProperties::Make(&properties, state);
	rc_ptr<WorldDominationTour::Campaign> campaign;
	WorldDominationTour::Campaign::Make(&campaign, InitialValues::g_b73e40, properties);
	PreviousCampaign.Assign(campaign.Pointer); // 0xB77F78
}

// gamemd 0x76ABE0 WDTState::WDTState() (?)
WDTState::WDTState()
{
	// RefCounted's part (count 0), the territory vector in line (vtable
	// 0x7F7260, CapacityIncrement 10), the vtable 0x7F7250.
	Europe = 0;          // +0x14
	unknown_18 = 0;      // +0x18
	unknown_20 = 0;      // +0x20
	unknown_24 = 0;      // +0x24
	unknown_28 = 1000000; // +0x28
	{
		DynamicVectorClass<rc_ptr<WDTTerritory>> empty; // in line, vtable 0x7F7260
		Territories.VectorClass<rc_ptr<WDTTerritory>>::operator=(empty); // 0x76B7B0
		Territories.Count = empty.Count;                         // +0x3C
		Territories.CapacityIncrement = empty.CapacityIncrement; // +0x40
	} // VectorClass's destructor in line (vtable 0x7F7230)
	Grid = nullptr; // +0x44
}
