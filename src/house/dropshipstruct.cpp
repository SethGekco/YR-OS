#include "house/dropshipstruct.h"

#include "game/globals.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/technotypeclass.h"

// gamemd 0x4B69B0 DropshipStruct::DropshipStruct()
DropshipStruct::DropshipStruct()
{
	Timer.StartTime = Unsorted::CurrentFrame;
	Timer.TimeLeft = 0x7FFFFFFF;
	unknown_C = 0;
	Count = 0;
	TotalCost = 0;
}

// gamemd 0x4B69D0 DropshipStruct::~DropshipStruct()
DropshipStruct::~DropshipStruct()
{
}

// gamemd 0x4B6BB0 DropshipStruct::Swizzle_Types() (?)
void DropshipStruct::Swizzle_Types()
{
	// A Count above five goes on past the fifth type into TotalCost and
	// the next drop ship.
	TechnoTypeClass ** const types = Types; // +0x14
	for (int i = 0; i < Count; ++i) { // +0x10
		if constexpr (Fixes::Enabled) {
			// FIX DropshipSwizzlePastFive: the executable swizzles words
			// past the five types (TotalCost, the next drop ship) for a
			// Count above five; this stops at the fifth.
			if (i >= 5) {
				break;
			}
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&types[i])); // 0xB0C110, 0x6CF240
	}
}

// gamemd 0x4B6AB0 DropshipStruct::Remove_Type(int) (?)
bool DropshipStruct::Remove_Type(int index)
{
	if (Count < 1 || index < 0 || index >= Count) { // +0x10
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX DropshipRemoveBound: the executable bounds the index by Count
		// alone and reads and writes past the five Types (into TotalCost
		// and the next drop ship) when Count is above five; false here for
		// an index of 5 or more, and the moves below stop at the fifth slot.
		if (index >= 5) {
			return false;
		}
	}
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230, unchecked
	if (scenario->AllowableUnits.Count != 0) { // +0x34E4
		for (int i = 0; i < scenario->AllowableUnits.Count; ++i) {
			if (scenario->AllowableUnits.Items[i] == Types[index]      // +0x34D8
				&& scenario->AllowableUnitMaximums.Items[i] != -1) { // +0x34F4
				--scenario->DropshipUnitCounts.Items[i];               // +0x3510
				break;
			}
		}
	}
	TotalCost -= Types[index]->GetCost(); // slot 43 (+0xAC); +0x28
	for (int i = index; i < Count - 1; ++i) { // Count read again each step
		if constexpr (Fixes::Enabled) {
			if (i + 1 >= 5) { // FIX DropshipRemoveBound
				break;
			}
		}
		Types[i] = Types[i + 1];
	}
	--Count;
	if constexpr (Fixes::Enabled) {
		if (Count >= 5) { // FIX DropshipRemoveBound
			return true;
		}
	}
	Types[Count] = nullptr; // +0x14, unchecked
	return true;
}

// gamemd 0x4B6B80 DropshipStruct::Clear() (?)
void DropshipStruct::Clear()
{
	int times = Count; // +0x10, read once
	unknown_C = 0;     // +0x0C
	for (; times > 0; --times) {
		Remove_Type(0); // 0x4B6AB0
	}
	Count = 0;
	TotalCost = 0; // +0x28
}

// gamemd 0x4B69E0 DropshipStruct::Add_Type(TechnoTypeClass *) (?)
bool DropshipStruct::Add_Type(TechnoTypeClass * type)
{
	if (Count > 4) { // +0x10
		return false;
	}
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230, unchecked
	int found = -1;
	int const count = scenario->AllowableUnits.Count; // +0x34E4, read once
	if (count != 0) {
		for (int i = 0; i < count; ++i) {
			if (scenario->AllowableUnits.Items[i] == type                // +0x34D8
				&& scenario->AllowableUnitMaximums.Items[i] != -1) { // +0x34F4
				if (scenario->AllowableUnitMaximums.Items[i] <= scenario->DropshipUnitCounts.Items[i]) { // +0x3510
					return false;
				}
				found = i;
				break;
			}
		}
	}
	Types[Count] = type; // +0x14
	++Count;
	TotalCost += type->GetCost(); // slot 43 (+0xAC); +0x28
	if (found != -1) {
		++scenario->DropshipUnitCounts.Items[found];
	}
	return true;
}

// gamemd 0x4B6BE0 DropshipStruct::Get_Type(int) const (?)
TechnoTypeClass * DropshipStruct::Get_Type(int index) const
{
	return Types[index]; // +0x14, unchecked
}

// gamemd 0x4B6BF0 DropshipStruct::Allowance_Index(TechnoTypeClass const *) (?)
int DropshipStruct::Allowance_Index(TechnoTypeClass const * type)
{
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230, unchecked
	int const count = scenario->AllowableUnits.Count; // +0x34E4
	if (count != 0) {
		for (int i = 0; i < count; ++i) {
			if (scenario->AllowableUnits.Items[i] == type && scenario->AllowableUnitMaximums.Items[i] != -1) {
				return i;
			}
		}
	}
	return -1;
}
