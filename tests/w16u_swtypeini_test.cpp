// SuperWeaponTypeClass slot 25 (wave 16b, upper range): the type's rules
// read from its INI section over the current values. Expected values by
// hand from the disassembly of 0x6CEA20. INIClass::ReadDouble scans a
// float, so Range 2.7 is 2.7f and RechargeTime 0.3 minutes is 0.3f times
// 900 = 270.0000107..., 270 frames (a float times 900 is exact in a
// double, so the chopped product is the plain one here). While the sound
// system is not started every sound is named "Invalid Voc"
// (VocClass::FindIndex), so that is the name the test reads. The sidebar
// shape comes from MixFileClass::Retrieve, which finds a file on disk: the
// test writes "W16USWIC.SHP".
// VERIFIES 0x6CEA20
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"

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

char const * const IconName = "W16USWIC.SHP";

bool WriteIcon()
{
	unsigned char bytes[8 + 0x18] = {0, 0, 4, 0, 4, 0, 1, 0};
	std::FILE * file = std::fopen(IconName, "wb");
	if (file == nullptr) {
		return false;
	}
	std::fwrite(bytes, 1, sizeof bytes, file);
	std::fclose(file);
	return true;
}

} // namespace

int main()
{
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W16USW");
	WeaponTypeClass * const gun = new WeaponTypeClass("W16UGUN");
	BuildingTypeClass * const aux = new BuildingTypeClass("W16UAUX");
	VocClass * const sound = new VocClass("W16USND");
	int const soundIndex = VocClass::FindIndex("Invalid Voc");
	Check("the sound is listed", soundIndex >= 0 && VocClass::Array.Items[soundIndex] == sound);

	// No section: AbstractTypeClass's part fails, nothing is read.
	CCINIClass empty;
	Check("no section: false", !type->LoadFromINI(&empty));
	Check("no section: the constructor's values", type->RechargeTime == 4500 && type->Type == -1
		&& type->IsPowered && type->WeaponType == nullptr);

	CCINIClass ini;
	char const * const s = "W16USW";
	ini.WriteString(s, "WeaponType", "W16UGUN");
	ini.WriteString(s, "Action", "ChronoSphere");
	ini.WriteString(s, "IsPowered", "no");
	ini.WriteString(s, "DisableableFromShell", "yes");
	ini.WriteString(s, "FlashSidebarTabFrames", "30");
	ini.WriteString(s, "AIDefendAgainst", "yes");
	ini.WriteString(s, "PreClick", "yes");
	ini.WriteString(s, "PostClick", "yes");
	ini.WriteString(s, "ShowTimer", "yes");
	ini.WriteString(s, "SpecialSound", "Invalid Voc");
	ini.WriteString(s, "StartSound", "W16UNOSUCHSOUND");
	ini.WriteString(s, "Range", "2.7");
	ini.WriteString(s, "LineMultiplier", "3");
	ini.WriteString(s, "Type", "chronowarp");
	ini.WriteString(s, "PreDependent", "Bogus");
	ini.WriteString(s, "AuxBuilding", "W16UAUX");
	ini.WriteString(s, "UseChargeDrain", "yes");
	ini.WriteString(s, "ManualControl", "yes");
	ini.WriteString(s, "RechargeTime", "0.3");
	ini.WriteString(s, "SidebarImage", "W16USWICONLONGNAME_1234567890");
	type->zero_E4 = 7;
	Check("read: true", type->LoadFromINI(&ini));
	Check("WeaponType found", type->WeaponType == gun);
	Check("Action ChronoSphere (39)", type->Action == 39);
	Check("flags", !type->IsPowered && type->DisableableFromShell && type->AIDefendAgainst && type->PreClick
		&& type->PostClick && type->ShowTimer && type->UseChargeDrain && type->ManualControl);
	Check("FlashSidebarTabFrames 30", type->FlashSidebarTabFrames == 30);
	Check("SpecialSound found", type->SpecialSound == soundIndex);
	Check("StartSound unknown: kept", type->StartSound == -1);
	float const below = 2.7f; // the scanned float
	Check("Range: 2.7f", type->Range == below);
	Check("LineMultiplier 3", type->LineMultiplier == 3);
	Check("Type ChronoWarp (4), case ignored", type->Type == 4);
	Check("PreDependent unknown: kept", type->PreDependent == -1);
	Check("AuxBuilding found", type->AuxBuilding == aux);
	Check("RechargeTime 0.3 minutes: 270 frames", type->RechargeTime == 270);
	Check("SidebarImage cut to 24 characters", std::memcmp(type->SidebarImageFile, "W16USWICONLONGNAME_12345", 24) == 0
		&& type->zero_E4 == 0);
	Check("no such picture: the XXICON fallback", type->SidebarImage == MixFileClass::Retrieve("XXICON.SHP", false));

	// The second read: keys missing keep the values; RechargeTime 0 keeps
	// it; a short sidebar name zero-pads and finds the picture.
	CCINIClass second;
	second.WriteString(s, "RechargeTime", "0");
	second.WriteString(s, "SidebarImage", "W16USWIC");
	second.WriteString(s, "Type", "PsychicReveal");
	second.WriteString(s, "PreDependent", "MultiMissile");
	Check("wrote the picture", WriteIcon());
	type->zero_E4 = 9;
	Check("second read: true", type->LoadFromINI(&second));
	Check("missing keys keep the values", type->WeaponType == gun && type->Action == 39 && !type->IsPowered
		&& type->FlashSidebarTabFrames == 30 && type->SpecialSound == soundIndex && type->Range == below
		&& type->AuxBuilding == aux && type->ManualControl);
	Check("RechargeTime 0: kept", type->RechargeTime == 270);
	Check("Type PsychicReveal (11), PreDependent MultiMissile (0)", type->Type == 11 && type->PreDependent == 0);
	bool padded = std::strcmp(type->SidebarImageFile, "W16USWIC") == 0;
	for (std::size_t i = 8; i < sizeof type->SidebarImageFile; ++i) {
		padded = padded && type->SidebarImageFile[i] == '\0';
	}
	Check("short name zero-padded, zero_E4 cleared", padded && type->zero_E4 == 0);
	void * const picture = MixFileClass::Retrieve(IconName, false);
	Check("the picture found", picture != nullptr && type->SidebarImage == picture);

	// A third read without SidebarImage: its own name is the default, kept.
	CCINIClass third;
	third.WriteString(s, "WeaponType", "W16UGUN");
	type->SidebarImage = nullptr;
	Check("third read: true", type->LoadFromINI(&third));
	Check("SidebarImage missing: the name kept, the picture found again", std::strcmp(type->SidebarImageFile, "W16USWIC") == 0
		&& type->SidebarImage == picture);

	std::remove(IconName);
	if (failures == 0) {
		std::printf("w16u_swtypeini_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
