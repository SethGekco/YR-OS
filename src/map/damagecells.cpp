// A blast laid cell by cell (wave 23b, lower range). See map/damagecells.h.
#include "map/damagecells.h"

#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x48A700 Damage_Cells_Around(CoordStruct const &, int, int, TechnoClass *, WarheadTypeClass *) (?)
void Damage_Cells_Around(CoordStruct const & center, int radius, int damage, TechnoClass * source,
	WarheadTypeClass * warhead)
{
	if (warhead == nullptr) {
		return;
	}
	int const reach = (radius + 0xFF) / 256;
	short const centerX = static_cast<short>(center.X / 256);
	short const centerY = static_cast<short>(center.Y / 256);
	for (int dx = -reach; dx <= reach; ++dx) {
		int const x = centerX + dx;
		for (int dy = -reach; dy <= reach; ++dy) {
			int const y = centerY + dy;
			// `ja`: unsigned, above 0x200 only.
			if (static_cast<unsigned>(x) > 0x200 || static_cast<unsigned>(y) > 0x200) {
				continue;
			}
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (!MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300 on 0x87F7E8
				continue;
			}
			int const distance = FPU::Ftol(Math::sqrt(static_cast<double>(dx * dx + dy * dy))); // 0x4CAC40, 0x7C5F00
			double scale = 1.0; // 0x7E1718
			if (distance > 0) {
				scale = FPU::Chop_Divide(1.0, FPU::Chop_Divide(static_cast<double>(reach), static_cast<double>(distance)));
			}
			CoordStruct const where{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, center.Z};
			int const dealt = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), scale));
			MapClass::DamageArea(where, dealt, source, warhead, true, nullptr); // 0x489280
		}
	}
}
