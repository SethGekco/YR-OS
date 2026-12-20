// Library Delta 6 (Phobos 0.5): delta6harvest.cpp.
// HarvesterScanAfterUnload= (the hooks in the harvest mission and the
// dock's leaving are checked by the code review).

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

// A harvester whose scan answers `Ore`.
struct Miner : FakeUnit
{
	CellStruct * ScanForTiberium(CellStruct * result, int, int) const override
	{
		++Scans;
		*result = Ore;
		return result;
	}
	CellStruct Ore = Jumpjet_NoCell;
	mutable int Scans = 0;
};

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestScan()
{
	UnitTypeClass & harvester = *new UnitTypeClass("D6HHARV"); // kept
	harvester.Harvester = true;
	UnitTypeClass & stubborn = *new UnitTypeClass("D6HSTUB"); // kept
	stubborn.Harvester = true;
	Miner miner;
	miner.Type = &harvester;
	miner.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Miner other;
	other.Type = &stubborn;
	other.Location = miner.Location;
	CellClass * const archive = MapClass::Instance.GetCellAt(CellStruct{10, 5}); // five rings away
	CCINIClass ini;
	ini.WriteString("General", "HarvesterScanAfterUnload", "yes");
	ini.WriteString("D6HSTUB", "HarvesterScanAfterUnload", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&harvester), static_cast<TechnoTypeClass *>(&stubborn)};

	Read(Library::Id::Delta5, ini, types);
	miner.Ore = CellStruct{6, 6};
	Library::Delta6::Note_Unloaded(&miner);
	Check("Delta5: the archive", Library::Delta6::Return_Target(&miner, archive) == archive && miner.Scans == 0);

	Read(Library::Id::Delta6, ini, types);
	Check("not unloaded: the archive, no scan", Library::Delta6::Return_Target(&miner, archive) == archive && miner.Scans == 0);
	Library::Delta6::Note_Unloaded(&miner);
	AbstractClass * const target = Library::Delta6::Return_Target(&miner, archive);
	Check("unloaded, ore one ring away: that cell", target == MapClass::Instance.GetCellAt(CellStruct{6, 6}) && miner.Scans == 1);
	Check("once per unload", Library::Delta6::Return_Target(&miner, archive) == archive && miner.Scans == 1);
	miner.Ore = CellStruct{12, 5};
	Library::Delta6::Note_Unloaded(&miner);
	Check("ore farther than the archive: the archive", Library::Delta6::Return_Target(&miner, archive) == archive);
	miner.Ore = CellStruct{9, 10};
	Library::Delta6::Note_Unloaded(&miner);
	Check("rings: 4 across but 5 down is as far as the archive's 5", Library::Delta6::Return_Target(&miner, archive) == archive);
	miner.Ore = CellStruct{9, 9};
	Library::Delta6::Note_Unloaded(&miner);
	Check("rings: 4 and 4 is nearer", Library::Delta6::Return_Target(&miner, archive) == MapClass::Instance.GetCellAt(CellStruct{9, 9}));
	miner.Ore = Jumpjet_NoCell;
	Library::Delta6::Note_Unloaded(&miner);
	Check("no ore: the archive", Library::Delta6::Return_Target(&miner, archive) == archive);
	other.Ore = CellStruct{6, 6};
	Library::Delta6::Note_Unloaded(&other);
	Check("the type's own no: the archive, no scan", Library::Delta6::Return_Target(&other, archive) == archive && other.Scans == 0);
	Check("no archive: none", Library::Delta6::Return_Target(&miner, nullptr) == nullptr);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestScan();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
