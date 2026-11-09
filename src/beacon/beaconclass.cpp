#include "beacon/beaconclass.h"

// gamemd 0x430210 BeaconClass::BeaconClass()
BeaconClass::BeaconClass()
{
	// The position is copied from the CoordStruct at 0x89C430, storage
	// nothing initializes: (0, 0, 0). Only the two low bits of the flags
	// are cleared; the rest keep their memory (zero for a fresh object).
	Coord = CoordStruct{0, 0, 0};
	Bitfield &= static_cast<unsigned char>(~(HasHouse | Flag2));
	for (WideChar & c : Text) {
		c = 0;
	}
}

// gamemd 0x430590 BeaconClass::SetCoordAndHouse(CoordStruct, int)
void BeaconClass::SetCoordAndHouse(CoordStruct coords, int houseIndex)
{
	if (coords.X != 0 || coords.Y != 0 || coords.Z != 0) {
		Coord = coords;
	}
	if (houseIndex < 8) {
		HouseID = houseIndex;
		Bitfield |= HasHouse;
	}
}

// gamemd 0x430620 BeaconClass::SetText(const wchar_t*)
void BeaconClass::SetText(WideChar const * text)
{
	for (WideChar & c : Text) {
		c = 0;
	}
	if (text != nullptr) {
		// wcsncpy(Text, text, 0x7F): up to 127 characters; the zero fill
		// above is what its padding would leave, and the 128th character
		// stays the terminator.
		for (int i = 0; i < 0x7F && text[i] != 0; ++i) {
			Text[i] = text[i];
		}
	}
}

#include "house/houseclass.h"

// gamemd 0x4308B0 BeaconClass::VisibleToPlayer()
bool BeaconClass::VisibleToPlayer() const
{
	if ((Bitfield & HasHouse) == 0) {
		return false;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (!player->IsAlliedWith(HouseID)) {
		return false;
	}
	HouseClass const * const house = HouseClass::ArrayItems[HouseID];
	if (!house->IsAlliedWith(player)) {
		return false;
	}
	return !house->Defeated;
}
