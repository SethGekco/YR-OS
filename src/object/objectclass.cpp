#include "object/objectclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

// gamemd 0x5F5C60 ObjectClass::GetHealthPercentage() const (?)
double ObjectClass::GetHealthPercentage() const
{
	// Health is read before the type is fetched through the vtable. A
	// Strength of zero gives the x87's infinity (or NaN for no health).
	int const health = Health;
	return FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(GetType()->Strength));
}

// gamemd 0x5F5C80 ObjectClass::SetHealthPercentage(double)
void ObjectClass::SetHealthPercentage(double percentage)
{
	// The x87 compare against the zero at 0x7E2800: below, equal or
	// unordered all empty the object.
	if (!(percentage > 0.0)) {
		Health = 0;
		return;
	}
	Health = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetType()->Strength), percentage));
	if (Health == 0) {
		Health = 1;
	}
}

// gamemd 0x5F5CD0 ObjectClass::IsRedHP() const
bool ObjectClass::IsRedHP() const
{
	return GetHealthPercentage() <= RulesClass::Instance->ConditionRed && 0 < Health;
}

// gamemd 0x5F5D20 ObjectClass::IsYellowHP() const
bool ObjectClass::IsYellowHP() const
{
	// The quotient is computed afresh for each compare in the original.
	if (RulesClass::Instance->ConditionRed < GetHealthPercentage()) {
		if (GetHealthPercentage() <= RulesClass::Instance->ConditionYellow) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F5D90 ObjectClass::IsGreenHP() const
bool ObjectClass::IsGreenHP() const
{
	return RulesClass::Instance->ConditionYellow < GetHealthPercentage();
}

// gamemd 0x5F5DD0 ObjectClass::GetHealthStatus() const
HealthState ObjectClass::GetHealthStatus() const
{
	RulesClass const & rules = *RulesClass::Instance;
	if (GetHealthPercentage() <= rules.ConditionRed && 0 < Health) {
		return HealthState::Red;
	}
	// Each compare recomputes the quotient, as in the original; a NaN
	// quotient (no health, no strength) falls through to green.
	if (rules.ConditionRed < GetHealthPercentage() && GetHealthPercentage() <= rules.ConditionYellow) {
		return HealthState::Yellow;
	}
	return HealthState::Green;
}

// gamemd 0x5F6B60 ObjectClass::IsOnFloor()
bool ObjectClass::IsOnFloor() const
{
	// Below two cell levels above the ground. The height goes through the
	// vtable (slot 114).
	if (IsOnMap) {
		if (GetHeight() < Unsorted::LevelHeight * 2) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F6B90 ObjectClass::IsInAir()
bool ObjectClass::IsInAir() const
{
	// The complement of IsOnFloor for an object on the map; off the map it
	// is neither.
	if (IsOnMap) {
		if (Unsorted::LevelHeight * 2 <= GetHeight()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F6C10 ObjectClass::IsSurfaced()
bool ObjectClass::IsSurfaced() const
{
	return -20 < GetHeight();
}

// ObjectClass::GetUIName() const at 0x4263C0: no pseudocode (vtable-only);
// from the disassembly, `mov eax, 0x8182E0; ret`, the string L"No name".
WideChar const * ObjectClass::GetUIName() const
{
	static WideChar const NoName[] = u"No name";
	return NoName;
}

// gamemd 0x5F65A0 ObjectClass::GetCoords(CoordStruct *) const
CoordStruct * ObjectClass::GetCoords(CoordStruct * result) const
{
	result->X = Location.X;
	result->Y = Location.Y;
	result->Z = Location.Z;
	return result;
}

// gamemd 0x41BE00 ObjectClass::GetRenderCoords(CoordStruct *) const
// (the ObjectClass slot; the class is converted here although the function
// lies in the lower range)
CoordStruct * ObjectClass::GetRenderCoords(CoordStruct * result) const
{
	CoordStruct coords;
	*result = *GetCoords(&coords);
	return result;
}

// ObjectClass::GetFLH(CoordStruct *, int, CoordStruct) const at 0x4263D0: no
// pseudocode (vtable-only); from the disassembly it calls GetCoords (slot
// 18) and adds 50 to Z. The weapon index and the base coordinates are not
// read.
CoordStruct * ObjectClass::GetFLH(CoordStruct * result, int, CoordStruct) const
{
	CoordStruct coords;
	GetCoords(&coords);
	result->X = coords.X;
	result->Y = coords.Y;
	result->Z = coords.Z + 50;
	return result;
}

// gamemd 0x5F6BD0 ObjectClass::GetYSort() const
int ObjectClass::GetYSort() const
{
	// Two calls, the first one's Y plus the second one's X.
	CoordStruct first;
	CoordStruct second;
	int const y = GetRenderCoords(&first)->Y;
	return y + GetRenderCoords(&second)->X;
}

// gamemd 0x41BEA0 ObjectClass::GetMapCoords(CellStruct *) const
// (Ghidra's FUN_0041bea0; the name is the slot's in YRpp's ObjectClass.h)
CellStruct * ObjectClass::GetMapCoords(CellStruct * result) const
{
	// Leptons to cells, divided by 256 toward zero: a negative coordinate
	// has 255 added before the arithmetic shift.
	int const x = Location.X;
	int const y = Location.Y;
	result->X = static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8);
	result->Y = static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8);
	return result;
}

// ObjectClass::GetCell() const at 0x5F6960: no pseudocode (Ghidra made no
// function there); written from the disassembly.
CellClass * ObjectClass::GetCell() const
{
	// The original calls MapClass::GetTargetCell on Location twice and
	// keeps the second answer; the calls have the same effect.
	return MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y});
}

// gamemd 0x5F5F00 ObjectClass::GetCellLevel() const
int ObjectClass::GetCellLevel() const
{
	CellClass const * cell = GetCell();
	return (OnBridge ? 4 : 0) + static_cast<int>(cell->Level);
}

// gamemd 0x5F5B50 ObjectClass::AttachTrigger(TagClass*)
bool ObjectClass::AttachTrigger(TagClass * tag)
{
	TagClass * const old = AttachedTag;
	if (old != nullptr) {
		--old->InstanceCount;
		AttachedTag = nullptr;
	}
	if (tag != nullptr) {
		AttachedTag = tag;
		++tag->InstanceCount;
		return true;
	}
	return false;
}

// gamemd 0x5F5B4C ObjectClass::ReplaceTag(TagClass*)
bool ObjectClass::ReplaceTag(TagClass * tag)
{
	// The executable's entry is four bytes before AttachTrigger and runs
	// into its body: the two names share one function.
	return AttachTrigger(tag);
}

// gamemd 0x5F6CD0 ObjectClass::IsCrushable(TechnoClass*)
bool ObjectClass::IsCrushable(TechnoClass const * crusher) const
{
	bool const isTechno = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
	if (crusher != nullptr) {
		// An OmniCrusher runs over any techno that does not resist it, except
		// buildings, allies and iron-curtained objects.
		if (crusher->GetTechnoType()->OmniCrusher && isTechno) {
			if (!GetTechnoType()->OmniCrushResistant) {
				if (WhatAmI() != AbstractType::Building) {
					// The ally test is the crusher's owner's (0x5F6D1A reads
					// [edi+0x21C]). The original calls through a null owner;
					// here none means not allied.
					HouseClass const * const owner = crusher->Owner;
					if (owner == nullptr || !owner->IsAlliedWith(this)) {
						if (!IsIronCurtained()) {
							return true;
						}
					}
				}
			}
		}
	}
	// The type's Crushable flag is tested first, before `this` is checked
	// for null (as the original does; `this` is never null here).
	if (GetType()->Crushable && isTechno && !static_cast<TechnoClass const *>(this)->Uncrushable) {
		// Quirk: with no crusher the original reads the owner from a null
		// pointer; here no crusher means not allied.
		HouseClass const * const owner = crusher != nullptr ? crusher->Owner : nullptr;
		if (owner == nullptr || !owner->IsAlliedWith(this)) {
			if (!IsIronCurtained()) {
				return true;
			}
		}
	}
	return false;
}
