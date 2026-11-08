#pragma once

// The rules of a unit, building, aircraft or infantry type. Only the field
// the converted method reads is declared; names from YRpp's
// TechnoTypeClass.h (HasMultipleTurrets is its inline of the same test).
// MERGE: the ObjectTypeClass/AbstractTypeClass bases belong to the
// 0x401000-0x5fffff conversion.
class TechnoTypeClass
{
public:
	// TurretCount > 0: the type's art has per-turret voxels (%sTUR, %sBARL).
	bool HasMultipleTurrets() const;

	int TurretCount;  // +0x808
};
