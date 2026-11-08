#include "house/houseclass.h"

#include "housetype/housetypeclass.h"
#include "object/objectclass.h"

int Session::GameMode = 0;

HouseClass * HouseClass::CurrentPlayer = nullptr;
HouseClass ** HouseClass::ArrayItems = nullptr;
int HouseClass::ArrayCount = 0;

// gamemd 0x50B6F0 HouseClass::IsControlledByCurrentPlayer() const
bool HouseClass::IsControlledByCurrentPlayer() const
{
	if (Session::GameMode != 0) { // not a campaign game
		return this == CurrentPlayer;
	}
	return IsHumanPlayer || IsInPlayerControl;
}

// gamemd 0x50B730 HouseClass::IsControlledByHuman() const
bool HouseClass::IsControlledByHuman() const
{
	if (Session::GameMode == 0) { // a campaign game
		return IsHumanPlayer || IsInPlayerControl;
	}
	return IsHumanPlayer;
}

// gamemd 0x4F9A50 HouseClass::IsAlliedWith(HouseClass const *) const
bool HouseClass::IsAlliedWith(HouseClass const * house) const
{
	if (house == nullptr) {
		return false;
	}
	if (house == this) {
		return true;
	}
	int const index = house->ArrayIndex;
	if (index == ArrayIndex) {
		return true;
	}
	if (index == -1) {
		return false;
	}
	// The shift count is masked to five bits (x86 shl), so an index of 32
	// or more tests the bit of index mod 32.
	return (Allies & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x4F9A90 HouseClass::IsAlliedWith(ObjectClass const *) const
bool HouseClass::IsAlliedWith(ObjectClass const * object) const
{
	if (object == nullptr) {
		return false;
	}
	HouseClass const * owner = object->GetOwningHouse();
	if (owner == nullptr) {
		return false;
	}
	if (owner == this) {
		return true;
	}
	int const index = owner->ArrayIndex;
	if (index == ArrayIndex) {
		return true;
	}
	if (index == -1) {
		return false;
	}
	return (Allies & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x502D30 HouseClass::FindByCountryIndex(int)
HouseClass * HouseClass::FindByCountryIndex(int countryIndex)
{
	for (int i = 0; i < ArrayCount; ++i) {
		HouseClass * house = ArrayItems[i];
		if (house->Type->ArrayIndex == countryIndex) {
			return house;
		}
	}
	return nullptr;
}

// gamemd 0x510F60 HouseClass::Index_IsMP(int)
bool HouseClass::Index_IsMP(int index)
{
	return index >= 0x117B && index <= 0x1182;
}
