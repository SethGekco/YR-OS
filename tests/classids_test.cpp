// VERIFIES 0x6915F0 (ScriptClass::GetClassID), VERIFIES 0x691ED0 (ScriptClass::Size)
// VERIFIES 0x6B7ED0 (SpawnManagerClass::GetClassID), VERIFIES 0x6B8120 (SpawnManagerClass::Size)
// VERIFIES 0x6CDEB0 (SuperClass::GetClassID), VERIFIES 0x6CE210 (SuperClass::Size)
// VERIFIES 0x6CE7C0 (SuperWeaponTypeClass::GetClassID), VERIFIES 0x6CE900 (SuperWeaponTypeClass::Size)
// VERIFIES 0x6E3D70 (TActionClass::GetClassID), VERIFIES 0x6E4630 (TActionClass::Size)
// VERIFIES 0x6E56A0 (TagClass::GetClassID), VERIFIES 0x6E5890 (TagClass::Size)
// VERIFIES 0x6EC560 (TeamClass::GetClassID), VERIFIES 0x6F0430 (TeamClass::Size)
// VERIFIES 0x71A720 (TemporalClass::GetClassID), VERIFIES 0x71B190 (TemporalClass::Size)
// VERIFIES 0x71D310 (TerrainClass::GetClassID), VERIFIES 0x71D2F0 (TerrainClass::Size)
// VERIFIES 0x71F880 (TEventClass::GetClassID), VERIFIES 0x71FA50 (TEventClass::Size)
// VERIFIES 0x721E40 (TiberiumClass::GetClassID), VERIFIES 0x7236E0 (TiberiumClass::Size)
// VERIFIES 0x726820 (TriggerClass::GetClassID), VERIFIES 0x726930 (TriggerClass::Size)
// VERIFIES 0x74F2D0 (VeinholeMonsterClass::GetClassID), VERIFIES 0x74F320 (VeinholeMonsterClass::Size)
// VERIFIES 0x75E080 (WarheadTypeClass::GetClassID), VERIFIES 0x75E4F0 (WarheadTypeClass::Size)
// VERIFIES 0x772C90 (WeaponTypeClass::GetClassID), VERIFIES 0x7730D0 (WeaponTypeClass::Size)
// VERIFIES 0x65B470 (RadSiteClass::GetClassID), VERIFIES 0x65B3A0 (RadSiteClass::Size)
// Expected values: the four dwords each GetClassID stores and the constant
// each Size returns, read off the pseudocode.
#include "fakes.h"
#include "w13a_lastingrules.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "radsite/radsiteclass.h"
#include "spawn/spawnmanagerclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scriptclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "terrain/veinholemonsterclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "types/technotypeclass.h"
#include "w15a_cellmap.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Whether the sixteen bytes of `id` are the four little-endian dwords.
bool Dwords(ClassID const & id, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned words[4];
	std::memcpy(words, &id, sizeof(words));
	return words[0] == a && words[1] == b && words[2] == c && words[3] == d;
}

class FakeVeinhole : public Concrete<VeinholeMonsterClass>
{
public:
	ObjectTypeClass * GetType() const override { return nullptr; }
};

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	{
		static ScriptClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("ScriptClass id", result == 0 && Dwords(id, 0x42F3A646u, 0x11D20789u, 0x6000A5ACu, 0xB55B0508u));
		Check("ScriptClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("ScriptClass size", object.Size() == 0x30);
	}
	{
		static SpawnManagerClass object{};
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("SpawnManagerClass id", result == 0 && Dwords(id, 0x0679E981u, 0x11D3AD9Du, 0x100016BEu, 0x6CA1624Bu));
		Check("SpawnManagerClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("SpawnManagerClass size", object.Size() == 0x74);
	}
	{
		static SuperClass object{};
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("SuperClass id", result == 0 && Dwords(id, 0xD7F754C6u, 0x11D2391Cu, 0x1000649Bu, 0xE82F974Bu));
		Check("SuperClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("SuperClass size", object.Size() == 0x80);
	}
	{
		static SuperWeaponTypeClass object{};
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("SuperWeaponTypeClass id", result == 0 && Dwords(id, 0x0CF2BCE7u, 0x11D236E4u, 0x6000D8B8u, 0xED09C808u));
		Check("SuperWeaponTypeClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("SuperWeaponTypeClass size", object.Size() == 0x100);
	}
	{
		static TActionClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TActionClass id", result == 0 && Dwords(id, 0x4F0EC392u, 0x11D20A55u, 0x6000A7ACu, 0xB55B0508u));
		Check("TActionClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TActionClass size", object.Size() == 0x94);
	}
	{
		static TagClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TagClass id", result == 0 && Dwords(id, 0x54F6E432u, 0x11D209EDu, 0x6000A5ACu, 0xB55B0508u));
		Check("TagClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TagClass size", object.Size() == 0x38);
	}
	{
		static TeamClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TeamClass id", result == 0 && Dwords(id, 0x0E272DCFu, 0x11D19C0Fu, 0xA00009B7u, 0xD1AFDD24u));
		Check("TeamClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TeamClass size", object.Size() == 0xA0);
	}
	{
		static TemporalClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TemporalClass id", result == 0 && Dwords(id, 0x94112424u, 0x11D3E403u, 0x50006E8Eu, 0xFBB2AA04u));
		Check("TemporalClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TemporalClass size", object.Size() == 0x50);
	}
	{
		FakeTerrain object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TerrainClass id", result == 0 && Dwords(id, 0x0E272DCEu, 0x11D19C0Fu, 0xA00009B7u, 0xD1AFDD24u));
		Check("TerrainClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TerrainClass size", object.Size() == 0xE0);
	}
	{
		static TEventClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TEventClass id", result == 0 && Dwords(id, 0x4F0EC393u, 0x11D20A55u, 0x6000A7ACu, 0xB55B0508u));
		Check("TEventClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TEventClass size", object.Size() == 0x58);
	}
	{
		static TiberiumClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TiberiumClass id", result == 0 && Dwords(id, 0xC53DD373u, 0x11D2151Eu, 0x60007581u, 0xB55B0508u));
		Check("TiberiumClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TiberiumClass size", object.Size() == 0x128);
	}
	{
		static TriggerClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("TriggerClass id", result == 0 && Dwords(id, 0xC02D1590u, 0x11D20A2Au, 0x6000A7ACu, 0xB55B0508u));
		Check("TriggerClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TriggerClass size", object.Size() == 0x48);
	}
	{
		// The monster's destructor looks at the 5 x 5 cells around it: a map
		// of empty cells (each the map's InvalidCell).
		std::vector<CellClass *> noCells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = noCells.data();
		{
			FakeVeinhole object;
			ClassID id{};
			long const result = object.GetClassID(&id);
			Check("VeinholeMonsterClass id", result == 0 && Dwords(id, 0x5192D06Au, 0x11D2C632u, 0x60000BB9u, 0xED09C808u));
			Check("VeinholeMonsterClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
			Check("VeinholeMonsterClass size", object.Size() == 0x108);
		}
		MapClass::Instance.Cells.Items = nullptr;
	}
	{
		static WarheadTypeClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("WarheadTypeClass id", result == 0 && Dwords(id, 0xA8C54DA4u, 0x11D20F7Bu, 0x60007281u, 0xB55B0508u));
		Check("WarheadTypeClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("WarheadTypeClass size", object.Size() == 0x1D0);
	}
	{
		static WeaponTypeClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("WeaponTypeClass id", result == 0 && Dwords(id, 0x9FD219CAu, 0x11D20F7Bu, 0x60007281u, 0xB55B0508u));
		Check("WeaponTypeClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("WeaponTypeClass size", object.Size() == 0x160);
	}
	{
		// Its destructor clears its base cell's site: a map of empty cells.
		W15aMap::NoCells map;
		RadSiteClass object;
		ClassID id{};
		long const result = object.GetClassID(&id);
		Check("RadSiteClass id", result == 0 && Dwords(id, 0x4104D740u, 0x11D3D507u, 0xA000388Cu, 0x44BE33C9u));
		Check("RadSiteClass null", object.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("RadSiteClass size", object.Size() == 0x74);
	}

	// The overrides answer through the base class as well.
	{
		static TeamClass team;
		AbstractClass const & base = team;
		ClassID id{};
		Check("through AbstractClass", base.Size() == 0xA0 && base.GetClassID(&id) == 0 && id.Data1 == 0x0E272DCFu);
	}

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
