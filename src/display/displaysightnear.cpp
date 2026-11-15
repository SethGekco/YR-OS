// DisplayClass::SeeGroundObjectsNear: the ground layer's objects that
// sight a place seen again (wave 18, lower range).

#include "display/displayclass.h"

#include "house/houseclass.h"
#include "layer/layerclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

namespace {

// The difference of two coordinates in 32 bits (it wraps), as the x87
// loads it (fild).
double Difference(int a, int b)
{
	return static_cast<double>(static_cast<int>(static_cast<unsigned>(a) - static_cast<unsigned>(b)));
}

// Whether `techno` sights `distance`: its type's Sight cells (+0x5E8,
// slot 33 GetTechnoType) x 256 plus `extra`, a signed comparison.
bool Sights(TechnoClass * techno, int distance, int extra)
{
	int const range = static_cast<int>((static_cast<unsigned>(techno->GetTechnoType()->Sight) << 8) + static_cast<unsigned>(extra));
	return distance <= range;
}

} // namespace

// gamemd 0x4AE0B0 DisplayClass::SeeGroundObjectsNear(CoordStruct const &, int) (?)
void DisplayClass::SeeGroundObjectsNear(CoordStruct const & coords, int extra)
{
	LayerClass const & ground = LayerArray[2]; // 0x8A0390, the count read again every step
	for (int i = 0; i < ground.Count; ++i) {
		TechnoClass * const techno = AbstractClass::AsTechno(ground.Items[i]); // 0x40DD70
		if (techno == nullptr) {
			continue;
		}
		CoordStruct center;
		int distance;
		if (techno->Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			if (!techno->DiscoveredByCurrentPlayer) { // +0x41B
				continue;
			}
			techno->GetCoords(&center); // slot 18
			// coords less the center; (x x + y y) + z z on the x87 at 53
			// bits, chopped; stored as a double.
			double const dx = Difference(coords.X, center.X);
			double const dy = Difference(coords.Y, center.Y);
			double const dz = Difference(coords.Z, center.Z);
			double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy)),
				FPU::Chop_Multiply(dz, dz));
			distance = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40; 0x7C5F00
		} else {
			if (techno->WhatAmI() != AbstractType::Building || !RulesClass::Instance->AllyReveal // slot 11; +0x17E7
				|| !techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer)) { // 0xA83D4C; 0x4F9A50
				continue;
			}
			techno->GetCoords(&center);
			// The center less coords; here (x x + z z) + y y.
			double const dx = Difference(center.X, coords.X);
			double const dy = Difference(center.Y, coords.Y);
			double const dz = Difference(center.Z, coords.Z);
			double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
				FPU::Chop_Multiply(dy, dy));
			distance = FPU::Ftol(Math::sqrt(sum));
		}
		if (Sights(techno, distance, extra)) {
			techno->See(0, 0); // slot 72
		}
	}
}
