// SuperWeaponTypeClass::ComputeCRC (slot 13; wave 13b, upper range).
// Expected values by hand from the pseudocode of 0x6CE910:
// AbstractTypeClass's sum, then ArrayIndex, Action, the four voices,
// IsPowered, DisableableFromShell, PreClick, PostClick, PreDependent,
// ShowTimer, RechargeTime, Type, UseChargeDrain and ManualControl; Range
// and LineMultiplier are not summed. The expected value is a second engine
// fed the same entries by hand. The destructor (0x6CEFE0), by hand: the
// type leaves Array, the later entries move down; one not in Array
// changes nothing.
// VERIFIES 0x6CE910
// VERIFIES 0x6CEFE0
#include "runtime/crc.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned CrcOf(SuperWeaponTypeClass const & type)
{
	CRCEngine crc;
	type.ComputeCRC(crc);
	return crc();
}

} // namespace

int main()
{
	SuperWeaponTypeClass type;
	std::strcpy(type.ID, "W13USW");
	type.ArrayIndex = 3;
	type.Action = 19;
	type.RechargeVoice = 11;
	type.ChargingVoice = 12;
	type.ImpatientVoice = 13;
	type.SuspendVoice = 14;
	type.IsPowered = true;
	type.DisableableFromShell = false;
	type.PreClick = true;
	type.PostClick = false;
	type.PreDependent = 2;
	type.ShowTimer = true;
	type.RechargeTime = 9000;
	type.Type = 4;
	type.UseChargeDrain = false;
	type.ManualControl = true;

	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	expected(3);     // ArrayIndex
	expected(19);    // Action
	expected(11);    // RechargeVoice
	expected(12);    // ChargingVoice
	expected(13);    // ImpatientVoice
	expected(14);    // SuspendVoice
	expected(true);  // IsPowered
	expected(false); // DisableableFromShell
	expected(true);  // PreClick
	expected(false); // PostClick
	expected(2);     // PreDependent
	expected(true);  // ShowTimer
	expected(9000);  // RechargeTime
	expected(4);     // Type
	expected(false); // UseChargeDrain
	expected(true);  // ManualControl
	unsigned const sum = CrcOf(type);
	Check("the entries in order", sum == expected());

	// Action is summed second, not in field order: the field order gives
	// another sum.
	CRCEngine fieldOrder;
	type.AbstractTypeClass::ComputeCRC(fieldOrder);
	fieldOrder(3);
	fieldOrder(11);
	fieldOrder(12);
	fieldOrder(13);
	fieldOrder(14);
	fieldOrder(19);
	fieldOrder(true);
	fieldOrder(false);
	fieldOrder(true);
	fieldOrder(false);
	fieldOrder(2);
	fieldOrder(true);
	fieldOrder(9000);
	fieldOrder(4);
	fieldOrder(false);
	fieldOrder(true);
	Check("the order matters", fieldOrder() != sum);

	// Range and LineMultiplier are left out; the others count.
	type.Range = 7.5f;
	type.LineMultiplier = 5;
	Check("Range and LineMultiplier left out", CrcOf(type) == sum);
	type.ManualControl = false;
	Check("ManualControl counts", CrcOf(type) != sum);
	type.ManualControl = true;
	type.SuspendVoice = 15;
	Check("SuspendVoice counts", CrcOf(type) != sum);
	type.SuspendVoice = 14;
	Check("back to the sum", CrcOf(type) == sum);
	std::strcpy(type.ID, "W13USX");
	Check("the base's id counts", CrcOf(type) != sum);

	// The destructor.
	int const before = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass * const first = new SuperWeaponTypeClass("W13UA");
	SuperWeaponTypeClass * const second = new SuperWeaponTypeClass("W13UB");
	SuperWeaponTypeClass * const third = new SuperWeaponTypeClass("W13UC");
	Check("dtor: three listed", SuperWeaponTypeClass::Array.Count == before + 3);
	delete second;
	Check("dtor: the middle one left, the last moved down", SuperWeaponTypeClass::Array.Count == before + 2
		&& SuperWeaponTypeClass::Array.Items[before] == first && SuperWeaponTypeClass::Array.Items[before + 1] == third);
	{
		SuperWeaponTypeClass unlisted;
	}
	Check("dtor: an unlisted type changes nothing", SuperWeaponTypeClass::Array.Count == before + 2
		&& SuperWeaponTypeClass::Array.Items[before] == first && SuperWeaponTypeClass::Array.Items[before + 1] == third);
	delete third;
	delete first;
	Check("dtor: all gone", SuperWeaponTypeClass::Array.Count == before);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
