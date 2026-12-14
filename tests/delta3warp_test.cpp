// Library Delta 3 (Phobos 0.3), batch d-3c: WarpOutWeapon=,
// WarpInWeapon=, WarpInMinRangeWeapon=, WarpInWeapon.UseDistanceAsDamage=
// (each its warhead on the teleporter, it the firer: through Detonate_On's
// seam), EVA.Sold= and SellSound= as the library answers them, and
// EnemyUIName= for a vehicle and a building (with Gamma 12A on, a
// building's is Gamma 7's). The hooks
// (TeleportLocomotionClass::Process, BuildingClass::Mission_Selling,
// FootClass::Sell, HouseClass::SellWall, the tooltip) are checked by the
// code review.
// Expected values by hand.
#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "text/stringtable.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Detonation)(WarheadTypeClass *, int, TechnoClass *, TechnoClass *);
} // namespace Delta3
} // namespace Library

using namespace W10a;

namespace {

struct Blast
{
	WarheadTypeClass * Warhead;
	int Damage;
	TechnoClass * Target;
	TechnoClass * Firer;
};
std::vector<Blast> blasts;

void Record(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	blasts.push_back(Blast{warhead, damage, target, firer});
}

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

WeaponTypeClass & Weapon(char const * id, WarheadTypeClass & warhead, int damage)
{
	WeaponTypeClass & weapon = *WeaponTypeClass::FindOrAllocate(id);
	weapon.Warhead = &warhead;
	weapon.Damage = damage;
	return weapon;
}

bool Was(Blast const & blast, WarheadTypeClass const * warhead, int damage, TechnoClass const * techno)
{
	return blast.Warhead == warhead && blast.Damage == damage && blast.Target == techno && blast.Firer == techno;
}

void TestWarp()
{
	WarheadTypeClass & outHead = *new WarheadTypeClass("D3WOUTWH");  // kept
	WarheadTypeClass & inHead = *new WarheadTypeClass("D3WINWH");    // kept
	WarheadTypeClass & nearHead = *new WarheadTypeClass("D3WNEARWH"); // kept
	Weapon("D3WOUT", outHead, 40);
	Weapon("D3WIN", inHead, 70);
	Weapon("D3WNEAR", nearHead, 15);
	UnitTypeClass & ronco = *new UnitTypeClass("D3WRONCO");   // kept
	UnitTypeClass & scaled = *new UnitTypeClass("D3WSCALED"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3WPLAIN");   // kept
	CCINIClass ini;
	ini.WriteString("D3WRONCO", "WarpOutWeapon", "D3WOUT");
	ini.WriteString("D3WRONCO", "WarpInWeapon", "D3WIN");
	ini.WriteString("D3WRONCO", "WarpInMinRangeWeapon", "D3WNEAR");
	ini.WriteString("D3WSCALED", "WarpInWeapon", "D3WIN");
	ini.WriteString("D3WSCALED", "WarpInWeapon.UseDistanceAsDamage", "yes");
	Series(Library::Id::Delta3);
	for (UnitTypeClass * type : {&ronco, &scaled, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	auto const before = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &ronco;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	CoordStruct const far{5 * 256 + 128, 12 * 256 + 128, 0};   // 7 cells
	CoordStruct const near{6 * 256 + 128, 5 * 256 + 128, 0};   // 1 cell

	blasts.clear();
	Library::Delta3::Warp_Out(&unit, far);
	Check("delta3: WarpOutWeapon on the leaving techno", blasts.size() == 1 && Was(blasts[0], &outHead, 40, &unit));
	unit.Location = far;
	Library::Delta3::Warp_In(&unit, 512);
	Check("delta3: WarpInWeapon past ChronoRangeMinimum", blasts.size() == 2 && Was(blasts[1], &inHead, 70, &unit));
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Library::Delta3::Warp_Out(&unit, near);
	unit.Location = near;
	Library::Delta3::Warp_In(&unit, 512);
	Check("delta3: WarpInMinRangeWeapon under it", blasts.size() == 4 && Was(blasts[3], &nearHead, 15, &unit));

	unit.Type = &scaled;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Library::Delta3::Warp_Out(&unit, far);
	unit.Location = far;
	Library::Delta3::Warp_In(&unit, 0);
	Check("delta3: UseDistanceAsDamage, the cells crossed; no out weapon", blasts.size() == 5
		&& Was(blasts[4], &inHead, 7, &unit));
	Library::Delta3::Warp_In(&unit, 0);
	Check("delta3: a warp in with no jump known, 0 cells", blasts.size() == 6 && Was(blasts[5], &inHead, 0, &unit));
	unit.Type = &plain;
	Library::Delta3::Warp_Out(&unit, near);
	Library::Delta3::Warp_In(&unit, 0);
	CheckIs("delta3: no keys, nothing", static_cast<int>(blasts.size()), 6);
	unit.Type = &ronco;
	Series(Library::Id::Delta2);
	Library::Delta3::Warp_Out(&unit, far);
	Library::Delta3::Warp_In(&unit, 0);
	CheckIs("delta2: nothing", static_cast<int>(blasts.size()), 6);
	Library::Delta3::Detonation = before;
}

void TestSell()
{
	UnitTypeClass & cart = *new UnitTypeClass("D3WCART");   // kept
	UnitTypeClass & mute = *new UnitTypeClass("D3WMUTE");   // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3WPLN2");  // kept
	CCINIClass ini;
	ini.WriteString("D3WCART", "EVA.Sold", "EVA_CartSold");
	ini.WriteString("D3WCART", "SellSound", "D3WNoSuchSound");
	ini.WriteString("D3WMUTE", "SellSound", "none");
	Series(Library::Id::Delta3);
	for (UnitTypeClass * type : {&cart, &mute, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	using namespace Library::Delta3;
	Check("delta3: EVA.Sold", std::string(Sold_Eva(&cart, "EVA_UnitSold")) == "EVA_CartSold");
	Check("delta3: no EVA.Sold, the stock one", std::string(Sold_Eva(&plain, "EVA_UnitSold")) == "EVA_UnitSold");
	CheckIs("delta3: SellSound, an unknown name", Sell_Sound(&cart, 33), -1);
	CheckIs("delta3: SellSound=none", Sell_Sound(&mute, 33), -1);
	CheckIs("delta3: no SellSound, the stock one", Sell_Sound(&plain, 33), 33);
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &plain;
	Check("delta3: a unit's sale sound where it stands", Sell_Sound_At(&unit));
	Series(Library::Id::Delta2);
	Check("delta2: gamemd's", std::string(Sold_Eva(&cart, "EVA_UnitSold")) == "EVA_UnitSold"
		&& Sell_Sound(&cart, 33) == 33 && !Sell_Sound_At(&unit));
}

void TestEnemyName()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	static HouseTypeClass mineType;
	static HouseTypeClass theirType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &mineType;
	mine.ArrayIndex = 0;
	mine.Allies = 0;
	theirs.Type = &theirType;
	theirs.ArrayIndex = 1;
	theirs.Allies = 0;
	UnitTypeClass & spy = *new UnitTypeClass("D3WSPYTANK");         // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("D3WSPYLAB");  // kept
	CCINIClass rules;
	rules.WriteString("D3WSPYTANK", "EnemyUIName", "NAME:D3WHidden");
	rules.WriteString("D3WSPYLAB", "EnemyUIName", "NAME:D3WHiddenLab");
	FakeUnit & tank = *new FakeUnit; // kept
	tank.Type = &spy;
	tank.Owner = &theirs;
	FakeBuilding & hut = *new FakeBuilding; // kept
	hut.Type = &lab;
	hut.Owner = &theirs;
	WideChar const real[] = u"Real";
	HouseClass::CurrentPlayer = &mine;
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&spy, &rules);
	Library::Read_Techno_Type(&lab, &rules);
	using Library::Delta3::Enemy_Name;
	Check("delta3: a vehicle's EnemyUIName to an enemy", Enemy_Name(&tank, real) != real);
	Check("delta3: a building's too, Gamma 7 off", Enemy_Name(&hut, real) != real);
	HouseClass::CurrentPlayer = &theirs;
	Check("delta3: the owner sees the real name", Enemy_Name(&tank, real) == real);
	HouseClass::CurrentPlayer = nullptr;
	Check("delta3: no player, the real name", Enemy_Name(&tank, real) == real);
	HouseClass::CurrentPlayer = &mine;
	Library::Clear();
	Library::Select(Library::Id::Gamma12A);
	Library::Select(Library::Id::Delta3);
	Library::Read_Techno_Type(&spy, &rules);
	Library::Read_Techno_Type(&lab, &rules);
	Check("delta3 with gamma12A: a building is Gamma 7's", Enemy_Name(&hut, real) == real
		&& Library::Gamma7::Shown_Name(&hut, real) != real);
	Check("delta3 with gamma12A: a vehicle Delta 3's", Library::Gamma7::Shown_Name(&tank, real) == real
		&& Enemy_Name(&tank, real) != real);
	Series(Library::Id::Delta2);
	Library::Read_Techno_Type(&spy, &rules);
	Check("delta2: the real name", Enemy_Name(&tank, real) == real);
	HouseClass::CurrentPlayer = nullptr;
	hut.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestWarp();
	TestSell();
	TestEnemyName();
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
