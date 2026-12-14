// Library Delta 3 (Phobos 0.3), batch d-4: the infantry keys. The art's
// Prone/Deployed<weapon>FireFLH= (by themselves and their bursts before
// the plain ones); DefaultDisguise= by itself and through
// InfantryClass::ClearDisguise; NotHuman.RandomDeathSequence= (Die1 to
// Die5, a warhead's NotHuman.DeathSequence= first);
// Slaved.OwnerWhenMasterKilled=; Ammo.Shared=, Ammo.Shared.Group=. Delta 2
// keeps gamemd's ways. TechnoClass::GetFLH and Init, the infantry death
// and SlaveManagerClass::Killed are checked by the code review. Expected
// values by hand.
#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <set>

using namespace W10a;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestStances()
{
	InfantryTypeClass & gi = *new InfantryTypeClass("D3IGI"); // kept
	gi.Deployer = true;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const image = gi.ImageFile;
	art.WriteString(image, "PronePrimaryFireFLH", "10,20,30");
	art.WriteString(image, "DeployedSecondaryFireFLH", "1,2,3");
	art.WriteString(image, "PronePrimaryFireFLH.Burst0", "5,5,5");
	art.WriteString(image, "ElitePronePrimaryFireFLH.Burst0", "6,6,6");
	CCINIClass ini;
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&gi, &ini);
	using namespace Library::Delta3;
	FakeInfantry & man = *new FakeInfantry; // kept
	man.Type = &gi;
	CoordStruct flh{};
	Check("delta3: standing, no stance offset", !Stance_FLH(&man, 0, &flh) && !Burst_FLH(&man, 0, &flh));
	man.Crawling = true;
	Check("delta3: PronePrimaryFireFLH", Stance_FLH(&man, 0, &flh) && Same(flh, CoordStruct{10, 20, 30}));
	Check("delta3: no ProneSecondaryFireFLH", !Stance_FLH(&man, 1, &flh));
	man.CurrentBurstIndex = 0;
	Check("delta3: the prone first shot", Burst_FLH(&man, 0, &flh) && Same(flh, CoordStruct{5, 5, 5}));
	man.Veterancy = VeterancyStruct(2.0f);
	Check("delta3: the elite prone first shot", Burst_FLH(&man, 0, &flh) && Same(flh, CoordStruct{6, 6, 6}));
	man.Veterancy = VeterancyStruct(0.0f);
	man.CurrentBurstIndex = 1;
	Check("delta3: no second prone shot", !Burst_FLH(&man, 0, &flh));
	man.CurrentBurstIndex = 0;
	man.Crawling = false;
	man.SequenceAnim = Sequence::Deployed;
	Check("delta3: DeployedSecondaryFireFLH", Stance_FLH(&man, 1, &flh) && Same(flh, CoordStruct{1, 2, 3}));
	Check("delta3: no DeployedPrimaryFireFLH", !Stance_FLH(&man, 0, &flh) && !Burst_FLH(&man, 0, &flh));
	man.SequenceAnim = Sequence::Ready;
	man.Crawling = true;
	Series(Library::Id::Delta2);
	Check("delta2: gamemd's", !Stance_FLH(&man, 0, &flh) && !Burst_FLH(&man, 0, &flh));
	man.Crawling = false;
}

void TestDisguise(HouseClass & house)
{
	InfantryTypeClass & spy = *new InfantryTypeClass("D3ISPY");     // kept
	InfantryTypeClass & dress = *new InfantryTypeClass("D3IDRESS"); // kept
	spy.PermaDisguise = true;
	CCINIClass ini;
	ini.WriteString("D3ISPY", "DefaultDisguise", "D3IDRESS");
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&spy, &ini);
	Library::Read_Techno_Type(&dress, &ini);
	CheckIs("delta3: DefaultDisguise", Library::Delta3::Default_Disguise(&spy) == &dress, true);
	Check("delta3: none without the key", Library::Delta3::Default_Disguise(&dress) == nullptr);
	FakeInfantry & agent = *new FakeInfantry; // kept
	agent.Type = &spy;
	agent.Owner = &house;
	house.SideIndex = 0;
	agent.InfantryClass::ClearDisguise();
	Check("delta3: ClearDisguise takes the type's", agent.Disguise == &dress && agent.Disguised);
	Series(Library::Id::Delta2);
	agent.Disguise = nullptr;
	agent.InfantryClass::ClearDisguise();
	Check("delta2: the side's", agent.Disguise == RulesClass::Instance->AlliedDisguise);
}

void TestDeath()
{
	InfantryTypeClass & dog = *new InfantryTypeClass("D3IDOG");   // kept
	InfantryTypeClass & cow = *new InfantryTypeClass("D3ICOW");   // kept
	WarheadTypeClass & blast = *new WarheadTypeClass("D3IBLAST"); // kept
	dog.NotHuman = true;
	cow.NotHuman = true;
	CCINIClass ini;
	ini.WriteString("D3IDOG", "NotHuman.RandomDeathSequence", "yes");
	ini.WriteString("D3IBLAST", "NotHuman.DeathSequence", "3");
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&dog, &ini);
	Library::Read_Techno_Type(&cow, &ini);
	Library::Read_Warhead_Type(&blast, &ini);
	int const die1 = static_cast<int>(Sequence::Die1);
	std::set<int> seen;
	bool within = true;
	for (int i = 0; i < 64; ++i) {
		int const sequence = Library::Delta3::Infantry_Death(&dog, nullptr, die1);
		within = within && sequence >= die1 && sequence <= die1 + 4;
		seen.insert(sequence);
	}
	Check("delta3: RandomDeathSequence, Die1 to Die5", within && seen.size() > 1);
	CheckIs("delta3: the warhead's sequence first", Library::Delta3::Infantry_Death(&dog, &blast, die1), die1 + 2);
	CheckIs("delta3: no key, Die1", Library::Delta3::Infantry_Death(&cow, nullptr, die1), die1);
	Series(Library::Id::Delta2);
	CheckIs("delta2: Die1", Library::Delta3::Infantry_Death(&dog, &blast, die1), die1);
}

void TestSlaves(HouseClass & house, HouseClass & enemy, HouseClass & civilian)
{
	InfantryTypeClass & loyal = *new InfantryTypeClass("D3ILOYAL"); // kept
	InfantryTypeClass & doomed = *new InfantryTypeClass("D3IDOOM"); // kept
	InfantryTypeClass & free = *new InfantryTypeClass("D3IFREE");   // kept
	InfantryTypeClass & plain = *new InfantryTypeClass("D3ISLAVE"); // kept
	CCINIClass ini;
	ini.WriteString("D3ILOYAL", "Slaved.OwnerWhenMasterKilled", "master");
	ini.WriteString("D3IDOOM", "Slaved.OwnerWhenMasterKilled", "suicide");
	ini.WriteString("D3IFREE", "Slaved.OwnerWhenMasterKilled", "neutral");
	ini.WriteString("D3ISLAVE", "Slaved.OwnerWhenMasterKilled", "killer");
	Series(Library::Id::Delta3);
	for (InfantryTypeClass * type : {&loyal, &doomed, &free, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	FakeInfantry & slave = *new FakeInfantry; // kept
	slave.Owner = &house;
	slave.Health = 125;
	using namespace Library::Delta3;
	slave.Type = &doomed;
	Check("delta3: suicide, killed", Slave_Dies(&slave) && slave.DamagesReceived == 1 && slave.LastDamage == 125
		&& slave.LastDamageWarhead == RulesClass::Instance->C4Warhead);
	slave.Type = &loyal;
	Check("delta3: master, its own house", !Slave_Dies(&slave) && Slave_House(&slave, &civilian, &enemy) == &house);
	slave.Type = &free;
	Check("delta3: neutral, the civilians'", Slave_House(&slave, &civilian, &enemy) == &civilian);
	Check("delta3: neutral with no civilians, the killer's", Slave_House(&slave, nullptr, &enemy) == &enemy);
	slave.Type = &plain;
	Check("delta3: killer, gamemd's", Slave_House(&slave, &civilian, &enemy) == &enemy);
	slave.Type = &doomed;
	Series(Library::Id::Delta2);
	Check("delta2: gamemd's", !Slave_Dies(&slave) && slave.DamagesReceived == 1
		&& Slave_House(&slave, &civilian, &enemy) == &enemy);
}

void TestAmmo()
{
	UnitTypeClass & bmp = *new UnitTypeClass("D3IBMP");          // kept
	InfantryTypeClass & rocket = *new InfantryTypeClass("D3IRKT"); // kept
	InfantryTypeClass & other = *new InfantryTypeClass("D3IOTH");  // kept
	InfantryTypeClass & plain = *new InfantryTypeClass("D3IPLN");  // kept
	bmp.OpenTopped = true;
	bmp.Ammo = 5;
	for (InfantryTypeClass * type : {&rocket, &other, &plain}) {
		type->Ammo = 2;
	}
	CCINIClass ini;
	ini.WriteString("D3IBMP", "Ammo.Shared", "yes");
	ini.WriteString("D3IBMP", "Ammo.Shared.Group", "2");
	ini.WriteString("D3IRKT", "Ammo.Shared", "yes");
	ini.WriteString("D3IRKT", "Ammo.Shared.Group", "2");
	ini.WriteString("D3IOTH", "Ammo.Shared", "yes");
	ini.WriteString("D3IOTH", "Ammo.Shared.Group", "5");
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&bmp, &ini);
	for (InfantryTypeClass * type : {&rocket, &other, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &bmp;
	carrier.Ammo = 3;
	FakeInfantry & a = *new FakeInfantry; // kept
	FakeInfantry & b = *new FakeInfantry; // kept
	FakeInfantry & c = *new FakeInfantry; // kept
	a.Type = &rocket;
	b.Type = &other;
	c.Type = &plain;
	for (FakeInfantry * man : {&a, &b, &c}) {
		man->Ammo = 0;
		carrier.Passengers.AddPassenger(man);
	}
	using Library::Delta3::Share_Ammo;
	Share_Ammo(&carrier);
	Check("delta3: a round to the group's passenger", a.Ammo == 1 && b.Ammo == 0 && c.Ammo == 0 && carrier.Ammo == 2);
	Share_Ammo(&carrier);
	Share_Ammo(&carrier);
	Check("delta3: up to its Ammo=", a.Ammo == 2 && carrier.Ammo == 1);
	CCINIClass any;
	any.WriteString("D3IBMP", "Ammo.Shared.Group", "-1");
	Library::Read_Techno_Type(&bmp, &any);
	Share_Ammo(&carrier);
	Check("delta3: group -1, any sharing passenger", b.Ammo == 1 && c.Ammo == 0 && carrier.Ammo == 0);
	Share_Ammo(&carrier);
	CheckIs("delta3: none left to give", b.Ammo, 1);
	carrier.Ammo = 3;
	Series(Library::Id::Delta2);
	Share_Ammo(&carrier);
	Check("delta2: gamemd's", b.Ammo == 1 && carrier.Ammo == 3);
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	HouseClass & house = *new HouseClass;    // kept
	HouseClass & enemy = *new HouseClass;    // kept
	HouseClass & civilian = *new HouseClass; // kept
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	civilian.ArrayIndex = 2;
	TestStances();
	TestDisguise(house);
	TestDeath();
	TestSlaves(house, enemy, civilian);
	TestAmmo();
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
