// Library Beta 2 (NPatch SE): custom beams (Custom_beams.htm, BVG.htm):
// IsBeam= and BeamValue= as read, the channels a beam's ripple shades.

#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/library.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

void TestRead()
{
	WeaponTypeClass & beam = *new WeaponTypeClass; // kept: types outlive the arrays
	std::strcpy(beam.ID, "B2BEAM");
	WeaponTypeClass & plain = *new WeaponTypeClass;
	std::strcpy(plain.ID, "B2PLAIN");
	CCINIClass ini;
	ini.WriteString("B2BEAM", "IsBeam", "yes");
	ini.WriteString("B2BEAM", "BeamValue", "67");
	ini.WriteString("B2PLAIN", "BeamValue", "12");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Weapon_Type(&beam, &ini);
	Check("beta1: not read", !beam.IsSonic && Library::Beta2::Beam_Value_Of(&beam) == -1);

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Read_Weapon_Type(&beam, &ini);
	Library::Read_Weapon_Type(&plain, &ini);
	Check("beta2: a beam is a sonic weapon", beam.IsSonic && Library::Beta2::Beam_Value_Of(&beam) == 67);
	Check("BeamValue= without IsBeam=: no beam", !plain.IsSonic && Library::Beta2::Beam_Value_Of(&plain) == -1);
	CCINIClass again;
	again.WriteString("B2BEAM", "BeamValue", "60");
	Library::Read_Weapon_Type(&beam, &again);
	Check("a later read keeps IsBeam=", Library::Beta2::Beam_Value_Of(&beam) == 60);
	Check("no wave: none", Library::Beta2::Beam_Value(nullptr) == -1
		&& Library::Beta2::Beam_Damages_Along(nullptr));
	Library::Clear();
	Check("cleared: none", Library::Beta2::Beam_Value_Of(&beam) == -1);
}

void TestChannels()
{
	// 67 = 0x43: red raised, damage along; green and blue kept.
	Check("red raised", Library::Beta2::Beam_Channel(67, 0, 100, 128) == 150);
	Check("green kept", Library::Beta2::Beam_Channel(67, 1, 100, 128) == 100);
	Check("blue kept", Library::Beta2::Beam_Channel(67, 2, 100, 128) == 100);
	// 0x01: red lowered.
	Check("red lowered", Library::Beta2::Beam_Channel(1, 0, 100, 128) == 50);
	Check("cut at 255", Library::Beta2::Beam_Channel(0x03, 0, 250, 256) == 255);
	Check("cut at 0", Library::Beta2::Beam_Channel(0x01, 0, 10, 512) == 0);
	// 60: gamemd's sonic ripple, green and blue raised.
	Check("60: green and blue raised, red kept", Library::Beta2::Beam_Channel(60, 0, 80, 64) == 80
		&& Library::Beta2::Beam_Channel(60, 1, 80, 64) == 80 + (80 * 64 >> 8)
		&& Library::Beta2::Beam_Channel(60, 2, 80, 64) == 80 + (80 * 64 >> 8));
}

} // namespace

int main()
{
	TestRead();
	TestChannels();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
