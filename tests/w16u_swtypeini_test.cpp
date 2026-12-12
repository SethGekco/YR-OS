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
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/library.h"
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

	// Library Alpha 1 (RockPatch 1.04b): Type=NewParaDrop and its lists,
	// read at the end; the executable's Type stays as it was.
	{
		SuperWeaponTypeClass * const drop = new SuperWeaponTypeClass("W16UDROP");
		InfantryTypeClass * const trooper = new InfantryTypeClass("W16UINF");
		CCINIClass clone;
		clone.WriteString("W16UDROP", "Type", "newparadrop");
		clone.WriteString("W16UDROP", "ParaDropInf", "W16UINF,none,W16UINF");
		clone.WriteString("W16UDROP", "ParaDropNum", "3,2");
		Check("no library: read, no clone", drop->LoadFromINI(&clone) && drop->Type == -1
			&& Library::Alpha1::Para_Drop_Clone(drop) == nullptr);
		Library::Select(Library::Id::Alpha1);
		Check("alpha1: read", drop->LoadFromINI(&clone) && drop->Type == -1);
		Library::Alpha1::ParaDropClone const * made = Library::Alpha1::Para_Drop_Clone(drop);
		Check("alpha1: the clone, case ignored; none passed over; PDPLANE by default", made != nullptr
			&& made->Infantry.Count == 2 && made->Infantry.Items[0] == trooper && made->Infantry.Items[1] == trooper
			&& made->Numbers.Count == 2 && made->Numbers.Items[0] == 3 && made->Numbers.Items[1] == 2
			&& std::strcmp(made->Plane, "PDPLANE") == 0);
		CCINIClass later;
		later.WriteString("W16UDROP", "ParaDropPlane", "W16UPLANE");
		later.WriteString("W16UDROP", "ParaDropNum", "5");
		Check("alpha1: a later read", drop->LoadFromINI(&later));
		made = Library::Alpha1::Para_Drop_Clone(drop);
		Check("alpha1: missing keys keep their values", made != nullptr && made->Infantry.Count == 2
			&& made->Numbers.Count == 1 && made->Numbers.Items[0] == 5 && std::strcmp(made->Plane, "W16UPLANE") == 0);
		Check("alpha1: another superweapon is no clone", Library::Alpha1::Para_Drop_Clone(type) == nullptr);
		CCINIClass other;
		other.WriteString("W16UDROP", "Type", "AmerParaDrop");
		Check("alpha1: Type= of a kind ends the clone", drop->LoadFromINI(&other) && drop->Type == 6
			&& Library::Alpha1::Para_Drop_Clone(drop) == nullptr);
		Library::Clear();
	}

	// Library Alpha 2 (RockPatch 1.05): a clone's own EVA lines; another
	// superweapon, and Alpha 1, keep the executable's.
	{
		SuperWeaponTypeClass * const drop = new SuperWeaponTypeClass("W16UEVA");
		CCINIClass eva;
		eva.WriteString("W16UEVA", "Type", "NewParaDrop");
		eva.WriteString("W16UEVA", "EvaReady", "EVA_W16UReady");
		eva.WriteString("W16UEVA", "EvaDetected", "EVA_W16UDetected");
		eva.WriteString("W16UEVA", "EvaActivated", "EVA_W16UActivated");
		eva.WriteString("W16USW", "EvaReady", "EVA_W16UNotAClone");
		Library::Select(Library::Id::Alpha2);
		Check("alpha2 EVA: read", drop->LoadFromINI(&eva) && type->LoadFromINI(&eva));
		Check("alpha2 EvaReady, EvaDetected: the clone's own",
			std::strcmp(Library::Alpha2::Eva_Ready(drop, "D"), "EVA_W16UReady") == 0
			&& std::strcmp(Library::Alpha2::Eva_Detected(drop, "D"), "EVA_W16UDetected") == 0);
		Check("alpha2 EvaActivated: Dominator clones only", std::strcmp(Library::Alpha2::Eva_Activated(drop, "D"), "D") == 0);
		Check("alpha2 EVA: not a clone, the line given", std::strcmp(Library::Alpha2::Eva_Ready(type, "D"), "D") == 0);
		CCINIClass later;
		later.WriteString("W16UEVA", "EvaDetected", "EVA_W16ULater");
		Check("alpha2 EVA: a later read", drop->LoadFromINI(&later));
		Check("alpha2 EVA: a missing key keeps its value", std::strcmp(Library::Alpha2::Eva_Ready(drop, "D"), "EVA_W16UReady") == 0
			&& std::strcmp(Library::Alpha2::Eva_Detected(drop, "D"), "EVA_W16ULater") == 0);
		Library::Select(Library::Id::Alpha1);
		Check("alpha1: no EVA keys", std::strcmp(Library::Alpha2::Eva_Ready(drop, "D"), "D") == 0
			&& std::strcmp(Library::Alpha2::Eva_Detected(drop, "D"), "D") == 0);
		Library::Clear();
		Check("cleared: the lines given", std::strcmp(Library::Alpha2::Eva_Ready(drop, "D"), "D") == 0);
	}

	std::remove(IconName);
	if (failures == 0) {
		std::printf("w16u_swtypeini_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
