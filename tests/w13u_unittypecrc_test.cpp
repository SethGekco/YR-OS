// UnitTypeClass::ComputeCRC (slot 13; wave 13b, upper range). Expected
// values by hand from the disassembly of 0x747F70: TechnoTypeClass's sum,
// then MovementRestrictedTo as an int and nine of the vehicle flags as
// bools, +0xE14 (IsTilter) before +0xE13 (IsSimpleDeployer); DeployToFire
// (+0xE12) is not summed. The expected value is a second engine fed the
// same entries by hand.
// VERIFIES 0x747F70
#include "cell/cellclass.h"
#include "runtime/crc.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned CrcOf(UnitTypeClass const & type)
{
	CRCEngine crc;
	type.ComputeCRC(crc);
	return crc();
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	UnitTypeClass type;
	std::strcpy(type.ID, "W13UVEH");
	type.MovementRestrictedTo = LandType::Water;
	type.Passive = true;
	type.CrateGoodie = false;
	type.Harvester = true;
	type.Weeder = false;
	type.unknown_E10 = true;
	type.HasTurret = true;
	type.IsSimpleDeployer = false;
	type.IsTilter = true;
	type.UseTurretShadow = false;

	CRCEngine expected;
	type.TechnoTypeClass::ComputeCRC(expected);
	expected(2); // MovementRestrictedTo (Water)
	expected(true);  // Passive
	expected(false); // CrateGoodie
	expected(true);  // Harvester
	expected(false); // Weeder
	expected(true);  // unknown_E10
	expected(true);  // HasTurret
	expected(true);  // IsTilter (+0xE14)
	expected(false); // IsSimpleDeployer (+0xE13)
	expected(false); // UseTurretShadow
	unsigned const sum = CrcOf(type);
	Check("the entries in order", sum == expected());

	// The other order of the two swapped flags gives another sum, so the
	// order above is the one checked.
	CRCEngine swapped;
	type.TechnoTypeClass::ComputeCRC(swapped);
	swapped(2);
	swapped(true);
	swapped(false);
	swapped(true);
	swapped(false);
	swapped(true);
	swapped(true);
	swapped(false); // +0xE13 first
	swapped(true);
	swapped(false);
	Check("+0xE14 before +0xE13 matters", swapped() != sum);

	// DeployToFire is left out; each summed flag counts.
	type.DeployToFire = true;
	Check("DeployToFire left out", CrcOf(type) == sum);
	type.UseTurretShadow = true;
	Check("UseTurretShadow counts", CrcOf(type) != sum);
	type.UseTurretShadow = false;
	type.MovementRestrictedTo = static_cast<LandType>(-1);
	Check("MovementRestrictedTo counts", CrcOf(type) != sum);
	type.MovementRestrictedTo = LandType::Water;
	Check("back to the sum", CrcOf(type) == sum);
	// The base's entries count too.
	std::strcpy(type.ID, "W13UVEI");
	Check("the base's id counts", CrcOf(type) != sum);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
