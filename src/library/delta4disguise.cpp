// Library Delta 4 (Phobos 0.4): disguise logic additions (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [General] DisguiseBlinkingVisibility= (owner; none, owner/self,
// allies/ally, team, enemies/enemy, all): the players who see a disguise
// blink (Disguise_Blinks in TechnoClass::IsClearlyVisibleTo, where gamemd
// asks whether the player controls the owner, and in FootClass::GetImage,
// whose enemy branch shows the disguise without blinking). A house the
// player controls in a campaign counts as the player's own (gamemd's
// IsControlledByCurrentPlayer). Targeting is untouched.
// [TechnoType] UseDisguiseMovementSpeed= (no): a disguised techno moves at
// its disguise's Speed= (an infantry, vehicle or aircraft type; Disguise_
// Speed in TechnoClass::GetDefaultSpeed) while the disguise is on, seen
// through or not.
// Insignias (Disguise_Insignia in TechnoClass::DrawExtras, which in gamemd
// draws none while the player sees the disguise; Insignia_Disguise for
// delta4insignia.cpp): a disguise the player sees (not the observer, not
// blinking to the player, not clearly visible: IsClearlyVisibleTo) shows
// the disguise type's insignia, its house (GetDisguiseHouse, else the
// owner) for Insignia.ShowEnemy=; a disguise as no techno type none.
// Modelled: the techno's own veterancy under a disguise's insignia.

#include "library/delta4.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

int blinkMask = Delta3::HousesOwner; // DisguiseBlinkingVisibility=
std::unordered_set<TechnoTypeClass const *> disguiseSpeeds; // UseDisguiseMovementSpeed=yes

bool Moving_Type(ObjectTypeClass const * type)
{
	if (type == nullptr) {
		return false;
	}
	AbstractType const kind = type->WhatAmI();
	return kind == AbstractType::InfantryType || kind == AbstractType::UnitType || kind == AbstractType::AircraftType;
}

bool Techno_Type(ObjectTypeClass const * type)
{
	return Moving_Type(type) || (type != nullptr && type->WhatAmI() == AbstractType::BuildingType);
}

} // namespace

void Read_Disguise_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x80];
	if (ini->ReadString("General", "DisguiseBlinkingVisibility", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			blinkMask = mask;
		}
	}
}

void Read_Disguise_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "UseDisguiseMovementSpeed")) {
		return;
	}
	if (ini->ReadBool(type->ID, "UseDisguiseMovementSpeed", false)) {
		disguiseSpeeds.insert(type);
	} else {
		disguiseSpeeds.erase(type);
	}
}

bool Disguise_Blinks(TechnoClass const * techno)
{
	HouseClass const * const owner = techno != nullptr ? techno->Owner : nullptr;
	if (!In_Series()) {
		return owner != nullptr && owner->IsControlledByCurrentPlayer();
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (owner == nullptr || player == nullptr) {
		return false;
	}
	if (owner->IsControlledByCurrentPlayer()) {
		return (blinkMask & Delta3::HousesOwner) != 0;
	}
	return Delta3::House_Affected(blinkMask, player, owner);
}

int Disguise_Speed(TechnoClass const * techno, int stock)
{
	if (!In_Series() || techno == nullptr || disguiseSpeeds.empty() || !techno->IsDisguised()
		|| disguiseSpeeds.count(techno->GetTechnoType()) == 0 || !Moving_Type(techno->Disguise)) {
		return stock;
	}
	return static_cast<TechnoTypeClass const *>(techno->Disguise)->Speed;
}

bool Disguise_Insignia(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr;
}

bool Insignia_Disguise(TechnoClass const * techno, TechnoTypeClass const ** type, HouseClass const ** house)
{
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (!In_Series() || techno == nullptr || player == nullptr || !techno->IsDisguised() || Observer_Watching()
		|| Disguise_Blinks(techno) || techno->IsClearlyVisibleTo(player)) {
		return false;
	}
	ObjectTypeClass * const disguise = techno->GetDisguise(true);
	*type = Techno_Type(disguise) ? static_cast<TechnoTypeClass const *>(disguise) : nullptr;
	HouseClass const * const shown = techno->GetDisguiseHouse(true);
	*house = shown != nullptr ? shown : techno->Owner;
	return true;
}

void Reset_Disguise()
{
	blinkMask = Delta3::HousesOwner;
	disguiseSpeeds.clear();
}

} // namespace Delta4
} // namespace Library
