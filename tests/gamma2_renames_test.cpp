// Library Gamma 2 (Ares 0.2 to 0.2p2): the keys 0.2 renamed or changed
// from Gamma 1's (Damage.Deployed, SW.ActivationSound, File.LoadScreen
// without %s).

#include "w10a_world.h"
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

struct Soldier : FakeInfantry
{
	bool IsDeployed() const override { return Deployed; }
	bool Deployed = false;
};

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	return warhead;
}

void TestDeployed()
{
	WarheadTypeClass & renamed = Warhead("G2HALF");
	WarheadTypeClass & old = Warhead("G2OLDHALF");
	CCINIClass ini;
	ini.WriteString("G2HALF", "Damage.Deployed", "50%");
	ini.WriteString("G2OLDHALF", "Deployed.Damage", "50%");
	Soldier soldier;
	soldier.Deployed = true;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&renamed, &ini);
	Library::Read_Warhead_Type(&old, &ini);
	Check("gamma1: Deployed.Damage", Library::Gamma1::Deployed_Damage(&soldier, &old, 100) == 50
		&& Library::Gamma1::Deployed_Damage(&soldier, &renamed, 100) == 100);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Warhead_Type(&renamed, &ini);
	Library::Read_Warhead_Type(&old, &ini);
	Check("gamma2: Damage.Deployed", Library::Gamma1::Deployed_Damage(&soldier, &renamed, 100) == 50
		&& Library::Gamma1::Deployed_Damage(&soldier, &old, 100) == 100);
	Library::Clear();
}

void TestActivationSound()
{
	SuperWeaponTypeClass & renamed = *new SuperWeaponTypeClass; // kept, as the other tests' types
	std::strcpy(renamed.ID, "G2NUKE");
	SuperWeaponTypeClass & old = *new SuperWeaponTypeClass;
	std::strcpy(old.ID, "G2OLDNUKE");
	// The sounds' names are kept and answered only with the audio system
	// started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	VocClass * const siren = new VocClass("G2SIREN"); // never deleted
	int const sirenIndex = VocClass::IndexOf(siren);
	CCINIClass ini;
	ini.WriteString("G2NUKE", "SW.ActivationSound", "G2SIREN");
	ini.WriteString("G2OLDNUKE", "Nuke.Sound", "G2SIREN");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Super_Weapon_Type(&renamed, &ini);
	Library::Read_Super_Weapon_Type(&old, &ini);
	Check("gamma1: Nuke.Sound", sirenIndex != -1 && Library::Gamma1::Nuke_Sound(&old, 7) == sirenIndex
		&& Library::Gamma1::Nuke_Sound(&renamed, 7) == 7);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Super_Weapon_Type(&renamed, &ini);
	Library::Read_Super_Weapon_Type(&old, &ini);
	Check("gamma2: SW.ActivationSound", Library::Gamma1::Nuke_Sound(&renamed, 7) == sirenIndex
		&& Library::Gamma1::Nuke_Sound(&old, 7) == 7);
	Library::Clear();
	AudioController::SystemStarted = savedStarted;
}

void TestLoadScreen()
{
	HouseTypeClass * items[2];
	for (int i = 0; i < 2; ++i) {
		items[i] = new HouseTypeClass; // kept: types outlive the arrays they are lent to
		std::snprintf(items[i]->ID, sizeof(items[i]->ID), "G2Land%d", i);
		items[i]->Multiplay = true;
	}
	LentArray<HouseTypeClass *> lent(HouseTypeClass::Array, items, 2);
	CCINIClass ini;
	ini.WriteString("G2Land0", "File.LoadScreen", "ls%sustates.shp");
	ini.WriteString("G2Land1", "File.LoadScreen", "plain.shp");
	char name[0x40] = "";

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("gamma1: %s the width", Library::Gamma1::Load_Screen(0, "800", name, sizeof name)
		&& std::strcmp(name, "ls800ustates.shp") == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_General(&ini);
	Check("gamma2: the name as it is", Library::Gamma1::Load_Screen(0, "800", name, sizeof name)
		&& std::strcmp(name, "ls%sustates.shp") == 0);
	Check("gamma2: a plain name", Library::Gamma1::Load_Screen(1, "800", name, sizeof name)
		&& std::strcmp(name, "plain.shp") == 0);
	char tiny[4];
	Check("gamma2: too long for the buffer, none", !Library::Gamma1::Load_Screen(1, "800", tiny, sizeof tiny));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestDeployed();
	TestActivationSound();
	TestLoadScreen();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
