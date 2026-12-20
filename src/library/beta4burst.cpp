// Library Beta 4 and Beta 5: NPatch Extended's UseROFAsBurstDelays= and
// UseAlternateFLH= (8); beta4.h.

#include "library/beta4.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

struct BurstKeys
{
	bool RofDelays = false;    // UseROFAsBurstDelays=
	bool AlternateFLH = false; // UseAlternateFLH=
};
std::unordered_map<TechnoTypeClass const *, BurstKeys> BurstTypes;

BurstKeys const * Burst_Of(TechnoClass const * techno)
{
	if (BurstTypes.empty() || !In_Series() || techno == nullptr) {
		return nullptr;
	}
	auto const found = BurstTypes.find(techno->GetTechnoType());
	return found == BurstTypes.end() ? nullptr : &found->second;
}

} // namespace

void Read_Burst_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		BurstTypes.erase(type);
	}
	if (!In_Series()) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "UseROFAsBurstDelays") && !ini->Exists(section, "UseAlternateFLH")) {
		return;
	}
	BurstKeys & own = BurstTypes[type];
	own.RofDelays = ini->ReadBool(section, "UseROFAsBurstDelays", own.RofDelays);
	own.AlternateFLH = ini->ReadBool(section, "UseAlternateFLH", own.AlternateFLH);
}

int Burst_Delay(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	BurstKeys const * const keys = Burst_Of(techno);
	if (keys == nullptr || !keys->RofDelays || weapon == nullptr || weapon->Burst <= 1) {
		return -1;
	}
	// As if BurstDelay0= to BurstDelay3= were the ROF, on any techno.
	int const shot = techno->CurrentBurstIndex;
	return shot > 0 && shot <= 4 ? weapon->ROF : -1;
}

bool Alternate_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * offset)
{
	BurstKeys const * const keys = Burst_Of(techno);
	if (keys == nullptr || !keys->AlternateFLH || weaponIndex < 0) {
		return false;
	}
	WeaponStruct const * const weapon = const_cast<TechnoClass *>(techno)->GetWeapon(weaponIndex);
	if (weapon == nullptr || weapon->WeaponType == nullptr || weapon->WeaponType->Burst <= 1) {
		return false;
	}
	if (offset != nullptr) {
		int shot = techno->CurrentBurstIndex % 5;
		if (shot < 0) {
			shot += 5;
		}
		*offset = techno->GetTechnoType()->AlternativeFLH[shot];
	}
	return true;
}

void Reset_Burst()
{
	BurstTypes.clear();
}

} // namespace Beta4
} // namespace Library
