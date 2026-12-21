#include "beacon/beaconmanagerclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "beacon/beaconclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "house/houseclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x430190 BeaconManagerClass::Instance initializer (?)
// gamemd 0x4301C0 BeaconManagerClass::Instance exit routine (?)
BeaconManagerClass BeaconManagerClass::Instance;
SHPStruct * BeaconManagerClass::BeaconArt = nullptr;      // 0x89C474
SHPStruct * BeaconManagerClass::RadarBeaconArt = nullptr; // 0x89C478

// gamemd 0x4309D0 BeaconManagerClass::LoadArt()
void BeaconManagerClass::LoadArt()
{
	// Two RawFileClass objects on the stack (0x65CA80), destroyed at the
	// end, the second first (0x65CA00).
	RawFileClass beaconFile("PBEACON.SHP"); // 0x818A5C
	BeaconArt = static_cast<SHPStruct *>(beaconFile.ReadWholeFile()); // 0x4A3890
	if (BeaconArt == nullptr) {
		BeaconArt = static_cast<SHPStruct *>(MixFileClass::Retrieve("PBEACON.SHP", false)); // 0x5B40B0
	}
	if (BeaconArt != nullptr) {
		BeaconSize.X = BeaconArt->Width;       // +0x64 from +0x02
		BeaconSize.Y = BeaconArt->Height;      // +0x68 from +0x04
		BeaconFrameCount = BeaconArt->Frames;  // +0x6C from +0x06
	}
	// else "Failed to load BeaconArt" (0x4068E0, dropped).

	RawFileClass radarFile("RDRBEACN.SHP"); // 0x818A30
	RadarBeaconArt = static_cast<SHPStruct *>(radarFile.ReadWholeFile());
	if (RadarBeaconArt == nullptr) {
		RadarBeaconArt = static_cast<SHPStruct *>(MixFileClass::Retrieve("RDRBEACN.SHP", false));
	}
	if (RadarBeaconArt != nullptr) {
		RadarBeaconSize.X = RadarBeaconArt->Width;      // +0x70
		RadarBeaconSize.Y = RadarBeaconArt->Height;     // +0x74
		RadarBeaconFrameCount = RadarBeaconArt->Frames; // +0x78
		RadarBeaconAnimPeriod = RadarBeaconFrameCount << 2; // +0x7C
	}
	// else "Failed to load RadarBeaconArt" (dropped).
}

// gamemd 0x430910 BeaconManagerClass::BeaconManagerClass()
BeaconManagerClass::BeaconManagerClass()
{
	for (int house = 0; house < 8; ++house) {
		for (int slot = 0; slot < 3; ++slot) {
			Beacons[house][slot] = nullptr;
		}
	}
	AllocatedCount = 0;
	RadarBeaconAnimPeriod = 0;
}

// gamemd 0x430930 BeaconManagerClass::~BeaconManagerClass()
BeaconManagerClass::~BeaconManagerClass()
{
	// The body is Reset's, inlined.
	Reset();
}

// gamemd 0x430980 BeaconManagerClass::Reset()
void BeaconManagerClass::Reset()
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				if (Beacons[house][slot] != nullptr) {
					::operator delete(static_cast<void *>(Beacons[house][slot]));
					Beacons[house][slot] = nullptr;
				}
			}
		}
		AllocatedCount = 0;
	}
}

// gamemd 0x430F30 BeaconManagerClass::CanPlaceBeacon(int)
bool BeaconManagerClass::CanPlaceBeacon(int houseIndex) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AutoRemoveEarliestBeacon= (Phobos 0.5): room is
		// made.
		if (Library::Delta6::Auto_Remove_Beacon()) {
			return true;
		}
	}
	for (int slot = 0; slot < 3; ++slot) {
		if (Beacons[houseIndex][slot] == nullptr) {
			return true;
		}
	}
	return false;
}

// gamemd 0x431060 BeaconManagerClass::DeselectAll() (?)
void BeaconManagerClass::DeselectAll()
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				if (Beacons[house][slot] != nullptr) {
					Beacons[house][slot]->Bitfield &= 0xFD;
				}
			}
		}
	}
}

// gamemd 0x431090 BeaconManagerClass::BeaconAt(int, int, int) const (?)
BeaconClass * BeaconManagerClass::BeaconAt(int x, int y, int z) const
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass const * const beacon = Beacons[house][slot];
				if (beacon != nullptr) {
					double const dy = static_cast<double>(y - beacon->Coord.Y);
					double const dz = static_cast<double>(z - beacon->Coord.Z);
					double const dx = static_cast<double>(x - beacon->Coord.X);
					double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), FPU::Chop_Multiply(dz, dz)), FPU::Chop_Multiply(dx, dx));
					if (FPU::Ftol(Math::sqrt(sum)) < 0x80) {
						return Beacons[house][slot];
					}
				}
			}
		}
	}
	return nullptr;
}

// gamemd 0x431170 BeaconManagerClass::SelectedBeacon(int) const (?)
BeaconClass * BeaconManagerClass::SelectedBeacon(int houseIndex) const
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass * const beacon = Beacons[house][slot];
				if (beacon != nullptr && (beacon->Bitfield & 2) != 0) {
					if (houseIndex == -1 || houseIndex == beacon->HouseID) {
						return beacon;
					}
				}
			}
		}
	}
	return nullptr;
}

// gamemd 0x430F70 BeaconManagerClass::SelectBeaconAt(int, int, int) (?)
bool BeaconManagerClass::SelectBeaconAt(int x, int y, int z)
{
	if (AllocatedCount != 0) { // +0x60
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass * const beacon = Beacons[house][slot];
				if (beacon != nullptr) {
					// The x87 sums x, then z, then y squared.
					double const dy = static_cast<double>(y - beacon->Coord.Y);
					double const dz = static_cast<double>(z - beacon->Coord.Z);
					double const dx = static_cast<double>(x - beacon->Coord.X);
					double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
						FPU::Chop_Multiply(dy, dy));
					if (FPU::Ftol(Math::sqrt(sum)) < 0x80) { // 0x4CAC40, 0x7C5F00
						// The slot is read again (house * 3 + slot): the
						// same beacon, so its null test cannot fail.
						MapClass::UnselectAll(); // 0x48DC90
						beacon->Bitfield |= 2; // +0x0C
						return true;
					}
				}
			}
		}
	}
	return false;
}

// gamemd 0x430BA0 BeaconManagerClass::PlaceBeacon(int, CoordStruct, int)
void BeaconManagerClass::PlaceBeacon(int houseIndex, CoordStruct coords, int houseBeaconId)
{
	BeaconClass ** const row = Beacons[houseIndex]; // the house index is not checked
	bool freeSlot = false;
	for (int slot = 0; slot < 3; ++slot) {
		if (row[slot] == nullptr) {
			freeSlot = true;
			break;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AutoRemoveEarliestBeacon= (Phobos 0.5): the
		// earliest goes to make room.
		if (!freeSlot && houseBeaconId == -1 && Library::Delta6::Auto_Remove_Beacon()) {
			int const earliest = Library::Delta6::Earliest_Beacon(row, 3);
			if (earliest >= 0) {
				DeleteBeacon(houseIndex, earliest);
				freeSlot = row[earliest] == nullptr;
			}
		}
	}
	if (!freeSlot && houseBeaconId == -1) {
		return;
	}
	// The constructor (0x430210) in line; a failed allocation goes on with
	// no beacon in the executable (and faults at the first store).
	BeaconClass * const beacon = new BeaconClass();
	if (houseBeaconId == -1) {
		houseBeaconId = 0;
		while (row[houseBeaconId] != nullptr) {
			++houseBeaconId;
			if (houseBeaconId > 2) {
				// Not reached: a free slot was seen above.
				::operator delete(static_cast<void *>(beacon));
				return;
			}
		}
		row[houseBeaconId] = beacon;
	} else {
		BeaconClass *& slot = row[houseBeaconId]; // the id is not checked either
		if (slot != nullptr) {
			// Freed raw, as Reset does: no destructor runs.
			::operator delete(static_cast<void *>(slot));
			--AllocatedCount; // +0x60
		}
		slot = beacon;
	}
	beacon->SetCoordAndHouse(coords, houseIndex); // 0x430590's body in line
	++AllocatedCount;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AutoRemoveEarliestBeacon= (Phobos 0.5).
		Library::Delta6::Beacon_Placed(beacon);
	}

	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5) {
		return; // a campaign or a skirmish: nobody to tell
	}
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (houseIndex == player->ArrayIndex) { // +0x30
		// The player's own beacon: the help lines, the EVA and the sound,
		// then the placement sent to every other node.
		MessageListClass::Instance.AddMessage(nullptr, 0, // 0xA8BC60; 0x5D3BA0
			StringTable::LoadString("TXT_BEACON_HELP1", nullptr, "D:\\ra2mdpost\\Beacon.CPP", 0x32B), // 0x734E60
			player->ColorSchemeIndex, 0x4046, 0xE1, false); // +0x16054
		MessageListClass::Instance.AddMessage(nullptr, 0,
			StringTable::LoadString("TXT_BEACON_HELP2", nullptr, "D:\\ra2mdpost\\Beacon.CPP", 0x32C),
			player->ColorSchemeIndex, 0x4046, 0xE1, false);
		VoxClass::Play("EVA_BeaconPlaced", -1, -1); // 0x752700
		VocClass::PlayGlobal(RulesClass::Instance->PlaceBeaconSound, 0x2000, 1.0f, nullptr); // +0x1CC; 0x750920

		// The global packet (0x3D bytes of a 0x1C8-byte buffer): the
		// command 0x20, the first node's name (as narrow text, copied
		// whole), the position at +0x2F, the slot at +0x3B and the house
		// at +0x3C. The executable leaves the bytes after the name's end
		// as the stack held them; zero here.
		unsigned char packet[0x1C8] = {};
		int const command = 0x20;
		std::memcpy(packet, &command, sizeof(command));
		char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78; 0x7350C0
		std::size_t const length = std::strlen(name) + 1;
		std::memcpy(packet + 4, name, length < sizeof(packet) - 4 ? length : sizeof(packet) - 4); // unbounded in the executable
		std::memcpy(packet + 0x2F, &coords.X, 4);
		std::memcpy(packet + 0x33, &coords.Y, 4);
		std::memcpy(packet + 0x37, &coords.Z, 4);
		packet[0x3B] = static_cast<unsigned char>(houseBeaconId);
		packet[0x3C] = static_cast<unsigned char>(houseIndex);
		// The count is read again each round; a debug print of each node's
		// name (0x4068E0, empty) is dropped.
		for (int node = 1; node < NodeNameType::Array.Count; ++node) { // 0xA8DA84
			IPXManagerClass::Instance.Send_Global_Message(packet, 0x3D, 1, // 0xA8E9C0; 0x5410F0
				reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[node]->Address), 0, 0); // +0x28
		}
		return;
	}
	// Another house's beacon the player sees (BeaconClass::VisibleToPlayer
	// in line): a radar event at its cell, and the EVA when there was one.
	if (beacon->VisibleToPlayer()) {
		CellStruct const cell(static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)); // toward zero
		if (RadarEventClass::Create(0xB, cell)) { // 0x65FA70
			VoxClass::Play("EVA_BeaconDetected", -1, -1);
		}
	}
}

// gamemd 0x4311C0 BeaconManagerClass::DeleteBeacon(int, int)
void BeaconManagerClass::DeleteBeacon(int houseId, int houseBeaconId)
{
	if (AllocatedCount == 0) { // +0x60
		return;
	}
	bool const selected = houseId == -1 && houseBeaconId == -1;
	BeaconClass * beacon = nullptr;
	if (selected) {
		// The first beacon with flag 2, house by house.
		for (int house = 0; house < 8 && beacon == nullptr; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass * const candidate = Beacons[house][slot];
				if (candidate != nullptr && (candidate->Bitfield & BeaconClass::Flag2) != 0) { // +0x0C
					beacon = candidate;
					break;
				}
			}
		}
	} else {
		beacon = Beacons[houseId][houseBeaconId]; // neither index checked
	}
	if (beacon == nullptr) {
		return;
	}
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	int const house = beacon->HouseID; // +0x110
	if (house != player->ArrayIndex && selected) { // +0x30
		// Another house's selected beacon: deselected only, HasHouse
		// cleared with it.
		beacon->Bitfield &= 0xFC;
		return;
	}
	// BeaconClass::VisibleToPlayer in line: off the radar.
	if (beacon->VisibleToPlayer()) {
		// The radar's surface (0x880A04) is asked unchecked in the
		// original; without one nothing is drawn here.
		Surface * const surface = RadarClass::Instance.unknown_121C;
		if (surface != nullptr) {
			RectangleStruct rect;
			surface->GetRect(&rect); // slot 30
			beacon->DrawRadar(surface, rect, true); // 0x430650
		}
	}
	// The beacon is freed, then its (stale) pointer looked for in its own
	// house's row: a beacon not there (not reached: PlaceBeacon files
	// every beacon under its house) stays in the table, a dangling
	// pointer.
	if constexpr (Fixes::Enabled) {
		// FIX BeaconDeleteNotInRow: the executable frees a beacon that is
		// not in its house's row and leaves it in the table (a dangling
		// pointer); this leaves such a beacon alone.
		int at = 0;
		while (Beacons[house][at] != beacon) {
			++at;
			if (at > 2) {
				return;
			}
		}
	}
	// Only the pointer's value is compared below, as the executable does.
	std::uintptr_t const stale = reinterpret_cast<std::uintptr_t>(beacon);
	::operator delete(static_cast<void *>(beacon)); // 0x7C8B3D, no destructor
	int slot = 0;
	while (reinterpret_cast<std::uintptr_t>(Beacons[house][slot]) != stale) {
		++slot;
		if (slot > 2) {
			return;
		}
	}
	Beacons[house][slot] = nullptr;
	--AllocatedCount;

	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5 || house != player->ArrayIndex || !selected) {
		return;
	}
	// The global packet (0x3D bytes of a 0x1C8-byte buffer): the command
	// 0x21, the first node's name (as narrow text, copied whole), the slot
	// at +0x3B and the house at +0x3C. The executable leaves the other
	// bytes as the stack held them; zero here.
	unsigned char packet[0x1C8] = {};
	int const command = 0x21;
	std::memcpy(packet, &command, sizeof(command));
	char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78; 0x7350C0
	std::size_t const length = std::strlen(name) + 1;
	std::memcpy(packet + 4, name, length < sizeof(packet) - 4 ? length : sizeof(packet) - 4); // unbounded in the executable
	packet[0x3B] = static_cast<unsigned char>(slot);
	packet[0x3C] = static_cast<unsigned char>(house);
	// The count is read again each round; the debug print of each node's
	// name ("Sending beacon delete to %s", 0x4068E0, empty) is dropped.
	for (int node = 1; node < NodeNameType::Array.Count; ++node) { // 0xA8DA84
		IPXManagerClass::Instance.Send_Global_Message(packet, 0x3D, 1, // 0xA8E9C0; 0x5410F0
			reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[node]->Address), 0, 0); // +0x28
	}
}

// gamemd 0x431410 BeaconManagerClass::DeleteAllBeacons(int)
void BeaconManagerClass::DeleteAllBeacons(int houseId)
{
	if (AllocatedCount == 0) { // +0x60, read once
		return;
	}
	for (int slot = 0; slot < 3; ++slot) {
		if (Beacons[houseId][slot] != nullptr) {
			DeleteBeacon(houseId, slot);
		}
	}
}

// gamemd 0x430AC0 BeaconManagerClass::Draw(Surface*, RectangleStruct)
void BeaconManagerClass::Draw(Surface * surface, RectangleStruct bounds)
{
	if (AllocatedCount == 0) { // +0x60
		return;
	}
	for (int house = 0; house < 8; ++house) {
		for (int slot = 0; slot < 3; ++slot) {
			BeaconClass * const beacon = Beacons[house][slot];
			// BeaconClass::VisibleToPlayer in line (HasHouse, both
			// alliances, the house not defeated).
			if (beacon != nullptr && beacon->VisibleToPlayer()) {
				beacon->Draw(surface, bounds); // 0x430250
			}
		}
	}
}

namespace {

// The frame test of DrawRadar and IsRadarBeaconShown (defined below
// DrawRadar, the function its fix is listed under).
bool RadarBeaconFrameShows(BeaconManagerClass const & manager);

} // namespace

// gamemd 0x431700 BeaconManagerClass::DrawRadar(Surface *, RectangleStruct)
void BeaconManagerClass::DrawRadar(Surface * surface, RectangleStruct bounds)
{
	if (AllocatedCount == 0 || !RadarBeaconFrameShows(*this)) {
		return;
	}
	for (int house = 0; house < 8; ++house) {
		for (int slot = 0; slot < 3; ++slot) {
			BeaconClass * const beacon = Beacons[house][slot];
			if (beacon != nullptr && beacon->VisibleToPlayer()) { // in line
				beacon->DrawRadar(surface, bounds, false); // 0x430650
			}
		}
	}
}

namespace {

// The frame test of DrawRadar and IsRadarBeaconShown: the game frame
// (0xA8ED84) modulo the period (+0x7C, signed) below the radar beacon frame
// count plus one, which both read from the static instance (0x89C428), not
// through `this`. A period of 0 (the art not loaded) divides by zero.
bool RadarBeaconFrameShows(BeaconManagerClass const & manager)
{
	if constexpr (Fixes::Enabled) {
		// FIX BeaconManagerNoRadarPeriod: the executable divides the frame
		// by a RadarBeaconAnimPeriod of 0 (the art not loaded: an idiv
		// fault) in DrawRadar and IsRadarBeaconShown (0x431800); this
		// answers false then.
		if (manager.RadarBeaconAnimPeriod == 0) {
			return false;
		}
	}
	return Unsorted::CurrentFrame % manager.RadarBeaconAnimPeriod
		< BeaconManagerClass::Instance.RadarBeaconFrameCount + 1;
}

} // namespace

// gamemd 0x431800 BeaconManagerClass::IsRadarBeaconShown() (?)
bool BeaconManagerClass::IsRadarBeaconShown() const
{
	if (AllocatedCount == 0) {
		return false;
	}
	// Every house's row is looked at; a row stops at its first beacon the
	// player sees.
	bool seen = false;
	for (int house = 0; house < 8; ++house) {
		for (int slot = 0; slot < 3; ++slot) {
			BeaconClass const * const beacon = Beacons[house][slot];
			if (beacon != nullptr && beacon->VisibleToPlayer()) { // in line
				seen = true;
				break;
			}
		}
	}
	return seen && RadarBeaconFrameShows(*this);
}

// gamemd 0x431450 BeaconManagerClass::SetBeaconText(wchar_t const *, int, int, bool) (?)
void BeaconManagerClass::SetBeaconText(WideChar const * text, int houseIndex, int slot, bool send)
{
	bool const selected = houseIndex == -1 && slot == -1;
	BeaconClass * beacon = nullptr;
	if (selected) {
		if (AllocatedCount == 0) { // +0x60
			return;
		}
		// The first beacon with flag 2, house by house.
		for (int house = 0; house < 8 && beacon == nullptr; ++house) {
			for (int column = 0; column < 3; ++column) {
				BeaconClass * const candidate = Beacons[house][column];
				if (candidate != nullptr && (candidate->Bitfield & BeaconClass::Flag2) != 0) { // +0x0C
					beacon = candidate;
					break;
				}
			}
		}
	} else {
		beacon = Beacons[houseIndex][slot]; // neither index checked
	}
	if (beacon == nullptr) {
		return;
	}
	beacon->SetText(text); // 0x430620's body in line: the 256 bytes cleared, wcsncpy of 0x7F (0x7CA422)

	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5) {
		return;
	}
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (selected && beacon->HouseID == player->ArrayIndex && send) { // +0x110; +0x30
		// The global packet (0x1C7 bytes; the executable leaves what it
		// does not write as the stack held it, zero here): the command
		// 0x22, the first node's name (narrow, copied whole), the text.
		unsigned char packet[0x1C7] = {};
		int const command = 0x22;
		std::memcpy(packet, &command, sizeof(command));
		char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78; 0x7350C0
		std::size_t const length = std::strlen(name) + 1;
		std::memcpy(packet + 4, name, length < 0x2B ? length : 0x2B); // unbounded in the executable
		// wcsncpy (0x7CA422) of 0x80 characters, or wcscpy of the empty
		// narrow text (0x889F64) widened (0x735120).
		WideChar const * const source = text != nullptr ? text : CharToWideRing("");
		for (int i = 0; i < 0x80 && source[i] != 0; ++i) {
			std::memcpy(packet + 0x31 + i * 2, &source[i], 2);
		}
		packet[0x30] = static_cast<unsigned char>(player->ArrayIndex);
		// The beacon's slot among the player's three (the row by the house
		// index as a signed byte); 0xFF when it is in none.
		unsigned char column = 0xFF;
		BeaconClass * const * const row = Beacons[static_cast<signed char>(player->ArrayIndex)];
		for (int i = 0; i < 3; ++i) {
			if (row[i] == beacon) {
				column = static_cast<unsigned char>(i);
			}
		}
		packet[0x2F] = column;
		if (column == 0xFF) {
			return;
		}
		// The count is read again each round; a debug print of each node's
		// name (0x4068E0, "Sending beacon text to %s", empty) is dropped.
		for (int node = 1; node < NodeNameType::Array.Count; ++node) { // 0xA8DA84
			IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1, // 0xA8E9C0; 0x5410F0
				reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[node]->Address), 0, 0); // +0x28
		}
		return;
	}
	if (beacon->HouseID == player->ArrayIndex) {
		return;
	}
	// Another house's beacon the player sees (BeaconClass::VisibleToPlayer
	// in line): a radar event at its cell.
	if (beacon->VisibleToPlayer()) {
		CellStruct const cell(static_cast<short>(beacon->Coord.X / 256), static_cast<short>(beacon->Coord.Y / 256)); // toward zero
		RadarEventClass::Create(0xB, cell); // 0x65FA70
	}
}

