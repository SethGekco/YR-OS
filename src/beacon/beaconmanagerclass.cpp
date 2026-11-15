#include "beacon/beaconmanagerclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "beacon/beaconclass.h"
#include "file/rawfileclass.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "house/houseclass.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"

#include <cstring>
#include <new>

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
