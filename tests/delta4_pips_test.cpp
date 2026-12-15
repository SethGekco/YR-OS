// Library Delta 4 (Phobos 0.4): PipScale pip customizations. The generic
// step (Pips.Generic.(Buildings.)Size=), ammo pips (AmmoPipFrame=,
// EmptyAmmoPipFrame=, AmmoPipSize=, AmmoPipOffset=, and with PipWrap=
// AmmoPipWrapStartFrame=), spawn pips (ShowSpawnsPips=, SpawnsPipFrame=,
// EmptySpawnsPipFrame=, SpawnsPipSize=, SpawnsPipOffset=) and storage pips
// (Pips.Tiberiums.Frames=, .EmptyFrame=, .DisplayOrder=, .WeedFrame=,
// .WeedEmptyFrame=; gamemd's row while none is given). The pips are
// recorded where they would be drawn. The hooks
// (TechnoClass::DrawPipScalePips) are checked by the code review.

#include "w10a_world.h"

#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace Library {
namespace Delta4 {
extern void (*Pip_Drawer)(SHPStruct *, int, Point2D const &, RectangleStruct const *);
} // namespace Delta4
} // namespace Library

namespace {

struct Pip
{
	SHPStruct * Shape;
	int Frame;
	Point2D Where;
};
std::vector<Pip> pips;

void Record(SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const *)
{
	pips.push_back(Pip{shape, frame, where});
}

bool Frames(std::vector<int> const & expected)
{
	if (pips.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (pips[i].Frame != expected[i]) {
			return false;
		}
	}
	return true;
}

bool Steps(Point2D const & first, int dx, int dy)
{
	for (std::size_t i = 0; i < pips.size(); ++i) {
		if (pips[i].Where.X != first.X + static_cast<int>(i) * dx || pips[i].Where.Y != first.Y + static_cast<int>(i) * dy) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	static World world;
	Library::Delta4::Pip_Drawer = Record;
	static SHPStruct small{};
	static SHPStruct large{};
	FileSystem::PIPS2_SHP = &small;
	FileSystem::PIPS_SHP = &large;

	UnitTypeClass & gunType = *new UnitTypeClass("D4PGUN"); // kept
	gunType.Ammo = 4;
	gunType.PipScale = 1;
	UnitTypeClass & wrapType = *new UnitTypeClass("D4PWRAP"); // kept
	wrapType.Ammo = 4;
	wrapType.PipScale = 1;
	wrapType.PipWrap = 2;
	UnitTypeClass & carrierType = *new UnitTypeClass("D4PCARRIER"); // kept
	carrierType.SpawnsNumber = 3;
	UnitTypeClass & quietType = *new UnitTypeClass("D4PQUIET"); // kept
	quietType.SpawnsNumber = 3;
	UnitTypeClass & harvesterType = *new UnitTypeClass("D4PHARV"); // kept
	harvesterType.Storage = 100;
	harvesterType.PipScale = 2;
	UnitTypeClass & weederType = *new UnitTypeClass("D4PWEED"); // kept
	weederType.Storage = 100;
	weederType.PipScale = 2;
	weederType.Weeder = true;

	FakeUnit gun;
	gun.Type = &gunType;
	gun.Ammo = 2;
	FakeUnit wrap;
	wrap.Type = &wrapType;
	wrap.Ammo = 3;
	FakeUnit carrier;
	carrier.Type = &carrierType;
	FakeUnit quiet;
	quiet.Type = &quietType;
	FakeUnit harvester;
	harvester.Type = &harvesterType;
	harvester.Tiberium.AddAmount(40.0f, 0);
	harvester.Tiberium.AddAmount(20.0f, 1);
	FakeUnit weeder;
	weeder.Type = &weederType;
	weeder.Tiberium.AddAmount(60.0f, 0);

	CCINIClass rules;
	rules.WriteString("AudioVisual", "Pips.Generic.Size", "6,1");
	rules.WriteString("D4PGUN", "AmmoPipFrame", "7");
	rules.WriteString("D4PGUN", "EmptyAmmoPipFrame", "12");
	rules.WriteString("D4PGUN", "AmmoPipSize", "3,0");
	rules.WriteString("D4PGUN", "AmmoPipOffset", "1,1");
	rules.WriteString("D4PWRAP", "AmmoPipWrapStartFrame", "20");
	rules.WriteString("D4PCARRIER", "EmptySpawnsPipFrame", "9");
	rules.WriteString("D4PCARRIER", "SpawnsPipOffset", "0,2");
	rules.WriteString("D4PQUIET", "ShowSpawnsPips", "no");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gunType, &wrapType, &carrierType,
				 &quietType, &harvesterType, &weederType}) {
			Library::Delta4::Read_Pip_Keys(type, &rules);
		}
	};
	Point2D const start{50, 60};
	RectangleStruct const bounds{0, 0, 640, 400};

	read(Library::Id::Delta3);
	int stepX = 4;
	int stepY = 0;
	Library::Delta4::Pip_Size(&gun, &stepX, &stepY);
	Check("delta3: gamemd's step and pips", stepX == 4 && stepY == 0
		&& !Library::Delta4::Draw_Ammo_Pips(&gun, start, 2, 4, &bounds));

	read(Library::Id::Delta4);
	Library::Delta4::Pip_Size(&gun, &stepX, &stepY);
	Check("generic size", stepX == 6 && stepY == 1);
	pips.clear();
	Check("ammo: drawn here", Library::Delta4::Draw_Ammo_Pips(&gun, start, 2, 4, &bounds));
	Check("ammo: rounds, then the empty frame", Frames({7, 7, 12, 12}) && pips[0].Shape == &small);
	Check("ammo: its size and offset, three higher", Steps(Point2D{51, 58}, 3, 0));
	pips.clear();
	Library::Delta4::Draw_Ammo_Pips(&wrap, start, 3, 4, &bounds);
	Check("ammo wrap: from the start frame, a row's reload each", Frames({22, 21}) && Steps(Point2D{50, 57}, 4, 0));
	pips.clear();
	Check("spawns: drawn here", Library::Delta4::Draw_Spawn_Pips(&carrier, start, &bounds));
	Check("spawns: none docked, the empty frame, the generic size, offset", Frames({9, 9, 9})
		&& Steps(Point2D{50, 62}, 6, 1) && pips[0].Shape == &small);
	pips.clear();
	Check("spawns: ShowSpawnsPips=no, none", Library::Delta4::Draw_Spawn_Pips(&quiet, start, &bounds) && pips.empty());
	Check("storage: gamemd's while no key is given",
		!Library::Delta4::Draw_Tiberium_Pips(&harvester, start, Point2D{4, 0}, 5, &bounds));

	rules.WriteString("AudioVisual", "Pips.Tiberiums.Frames", "7,8,9,10");
	rules.WriteString("AudioVisual", "Pips.Tiberiums.DisplayOrder", "1");
	rules.WriteString("AudioVisual", "Pips.Tiberiums.EmptyFrame", "3");
	rules.WriteString("AudioVisual", "Pips.Tiberiums.WeedFrame", "11");
	read(Library::Id::Delta4);
	pips.clear();
	// 20 of type 1 (1.5: 1 pip), then 40 of type 0 (2.5: 2), then empty.
	Check("storage: in the order given, then the rest",
		Library::Delta4::Draw_Tiberium_Pips(&harvester, start, Point2D{4, 0}, 5, &bounds) && Frames({8, 7, 7, 3, 3}));
	pips.clear();
	Library::Delta4::Draw_Tiberium_Pips(&weeder, start, Point2D{4, 0}, 5, &bounds);
	Check("storage: a weeder's load in WeedFrame=", Frames({11, 11, 11, 0, 0}));

	Library::Clear();
	pips.clear();
	Check("cleared", !Library::Delta4::Draw_Spawn_Pips(&carrier, start, &bounds) && pips.empty());
	FileSystem::PIPS2_SHP = nullptr;
	FileSystem::PIPS_SHP = nullptr;
	for (FakeUnit * unit : {&gun, &wrap, &carrier, &quiet, &harvester, &weeder}) {
		RetireVehicle(*unit);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
