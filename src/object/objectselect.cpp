// ObjectClass: which selected object acts on a cell or a target (wave 15b,
// middle range).

#include "object/objectclass.h"

#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

#include <climits>

// gamemd 0x5353D0 ObjectClass::SelectedObjectFor(CellStruct const *, ObjectClass *) (?)
ObjectClass * ObjectClass::SelectedObjectFor(CellStruct const * cell, ObjectClass * target)
{
	ObjectClass * best = nullptr;
	int bestReadiness = -1;
	int bestDistance = INT_MAX;
	// The count is read anew each time round (0xA8ECC8).
	for (int i = 0; i < CurrentObjects.Count; ++i) {
		ObjectClass * const object = CurrentObjects.Items[i]; // 0xA8ECBC
		int readiness = 0;
		if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			TechnoClass * const techno = static_cast<TechnoClass *>(object);
			readiness = 2;
			if (techno->Berzerk) { // +0x298
				readiness = 0;
			} else if (techno->IsUnderEMP()) { // slot 223
				readiness = 1;
			} else if (techno->IsArmed()) { // slot 171
				readiness = 3;
				if (techno->WhatAmI() != AbstractType::Building) { // slot 11
					readiness = 4;
					if (techno->CombatDamage(-1) > 0) { // 0x6F3970
						readiness = 5;
					}
				}
			}
		}
		if (readiness < bestReadiness) {
			continue;
		}
		int distance = INT_MAX;
		// FIX ObjectSelectNullEntry: the executable calls slot 18 through a
		// null entry when there is a cell or a target; this passes the
		// entry over (its distance the largest).
		if ((cell != nullptr || target != nullptr) && (!Fixes::Enabled || object != nullptr)) {
			CoordStruct here;
			object->GetCoords(&here); // slot 18
			CoordStruct there;
			if (cell != nullptr) {
				there = CoordStruct{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
			} else {
				target->GetCoords(&there); // slot 18
			}
			// Integer differences, squared and summed on the x87 (exact:
			// each square is below 2^53).
			double const dx = static_cast<double>(here.X - there.X);
			double const dy = static_cast<double>(here.Y - there.Y);
			double const dz = static_cast<double>(here.Z - there.Z);
			distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40, _ftol
		}
		if (readiness > bestReadiness) {
			bestReadiness = readiness;
		} else if (distance >= bestDistance) {
			continue;
		}
		bestDistance = distance;
		best = object;
	}
	return best;
}
