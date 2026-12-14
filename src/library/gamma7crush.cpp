// Library Gamma 7 (Ares 0.A): crushing; gamma7.h. [TechnoType]
// CrushDamage=, CrushDamage.Rookie=, .Veteran=, .Elite=,
// CrushDamage.Warhead= (new/crushdamage), OmniCrusher.Aggressive=
// (new/omnicrusher).

#include "library/gamma7.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

struct CrushKeys
{
	int Damage[3] = {0, 0, 0};          // rookie, veteran, elite
	WarheadTypeClass * Warhead = nullptr; // CrushDamage.Warhead=: none for C4Warhead
	bool Aggressive = true;             // OmniCrusher.Aggressive=
};

std::unordered_map<TechnoTypeClass const *, CrushKeys> Crush;

// A crush still to hurt the crusher: its damage, warhead and house.
struct Pending
{
	int Damage;
	WarheadTypeClass * Warhead;
	HouseClass * House;
};

std::vector<Pending> Hurts;

CrushKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Crush.empty()) {
		return nullptr;
	}
	auto const found = Crush.find(type);
	return found != Crush.end() ? &found->second : nullptr;
}

} // namespace

void Read_Crush_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const RankKeys[3] = {"CrushDamage.Rookie", "CrushDamage.Veteran", "CrushDamage.Elite"};
	bool any = ini->Exists(section, "CrushDamage") || ini->Exists(section, "CrushDamage.Warhead")
		|| ini->Exists(section, "OmniCrusher.Aggressive");
	for (int rank = 0; rank < 3 && !any; ++rank) {
		any = ini->Exists(section, RankKeys[rank]);
	}
	if (!any) {
		return;
	}
	CrushKeys & keys = Crush[type];
	// The base key resets the three ranks, each rank's key read after it
	// (the documentation's note).
	if (ini->Exists(section, "CrushDamage")) {
		int const damage = ini->ReadInteger(section, "CrushDamage", 0);
		for (int & each : keys.Damage) {
			each = damage;
		}
	}
	for (int rank = 0; rank < 3; ++rank) {
		keys.Damage[rank] = ini->ReadInteger(section, RankKeys[rank], keys.Damage[rank]);
	}
	char value[0x40];
	if (ini->ReadString(section, "CrushDamage.Warhead", "", value, sizeof value) != 0) {
		keys.Warhead = WarheadTypeClass::FindOrAllocate(value);
	}
	keys.Aggressive = ini->ReadBool(section, "OmniCrusher.Aggressive", keys.Aggressive);
}

int Crush_Damage(TechnoClass const * crushed)
{
	if (crushed == nullptr) {
		return 0;
	}
	CrushKeys const * const keys = Keys_Of(crushed->GetTechnoType());
	if (keys == nullptr) {
		return 0;
	}
	int const rank = crushed->Veterancy.IsElite() ? 2 : crushed->Veterancy.IsVeteran() ? 1 : 0;
	return keys->Damage[rank];
}

void Note_Crush(ObjectClass * crushed)
{
	if (!In_Series() || crushed == nullptr
		|| (crushed->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(crushed);
	int const damage = Crush_Damage(techno);
	if (damage == 0) {
		return;
	}
	CrushKeys const * const keys = Keys_Of(techno->GetTechnoType());
	WarheadTypeClass * const warhead = keys->Warhead != nullptr ? keys->Warhead : RulesClass::Instance->C4Warhead;
	Hurts.push_back(Pending{damage, warhead, techno->Owner});
}

void Crush_Hurt(TechnoClass * crusher)
{
	std::vector<Pending> hurts;
	hurts.swap(Hurts);
	for (Pending const & hurt : hurts) {
		if (crusher == nullptr || !crusher->IsAlive || crusher->Health <= 0 || hurt.Warhead == nullptr) {
			break;
		}
		int damage = hurt.Damage;
		crusher->ReceiveDamage(&damage, 0, hurt.Warhead, nullptr, false, false, hurt.House);
	}
}

bool Omni_Aggressive(UnitClass const * unit)
{
	if (!unit->Type->OmniCrusher) {
		return false;
	}
	CrushKeys const * const keys = Keys_Of(unit->Type);
	return keys == nullptr || keys->Aggressive;
}

void Reset_Crush()
{
	Crush.clear();
	Hurts.clear();
}

} // namespace Gamma7
} // namespace Library
