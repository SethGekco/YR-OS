// The exit routines (wave 25b, lower range): the destructor calls the CRT's
// atexit list runs for the statics of 0x401000..0x4FFFFF, each pinned by a
// test of the destructor the static's type has (the marker sits on the
// static's definition). Expected values by hand from the disassembly.
// VERIFIES 0x40AD80
// VERIFIES 0x420130
// VERIFIES 0x40AFC0
// VERIFIES 0x40B5C0
// VERIFIES 0x40BDA0
// VERIFIES 0x40BE10
// VERIFIES 0x40C1F0
// VERIFIES 0x40C7E0
// VERIFIES 0x40CBC0
// VERIFIES 0x40D1B0
// VERIFIES 0x40D220
// VERIFIES 0x40D330
// VERIFIES 0x40E050
// VERIFIES 0x40E100
// VERIFIES 0x40E1B0
// VERIFIES 0x40E260
// VERIFIES 0x40E310
// VERIFIES 0x40E7B0
// VERIFIES 0x40EE80
// VERIFIES 0x40F290
// VERIFIES 0x40F4D0
// VERIFIES 0x40FF30
// VERIFIES 0x41D2C0
// VERIFIES 0x4200C0
// VERIFIES 0x420920
// VERIFIES 0x466320
// VERIFIES 0x471790
// VERIFIES 0x48E6E0
// VERIFIES 0x4A6CB0
// VERIFIES 0x4A6CE0
// VERIFIES 0x4A8710
// VERIFIES 0x4C3C50
// VERIFIES 0x4C5250
// VERIFIES 0x4D0790
// VERIFIES 0x4D0820
// VERIFIES 0x4D31A0
// VERIFIES 0x4E6520
// VERIFIES 0x4E65A0
// VERIFIES 0x4E6620
// VERIFIES 0x4E6820
// VERIFIES 0x4E68A0
// VERIFIES 0x4E6A20
// VERIFIES 0x4E6D20
// VERIFIES 0x4E6E20
// VERIFIES 0x4E6F20
// VERIFIES 0x4E7020
// VERIFIES 0x4E70A0
// VERIFIES 0x4E7120
// VERIFIES 0x4E71A0
// VERIFIES 0x4E7220
// VERIFIES 0x4E72A0
// VERIFIES 0x4E73A0
// VERIFIES 0x4E7420
// VERIFIES 0x4E74A0
// VERIFIES 0x4E7520
// VERIFIES 0x4E75A0
// VERIFIES 0x4E76A0
// VERIFIES 0x4E7720
// VERIFIES 0x4E77A0
// VERIFIES 0x4E78A0
// VERIFIES 0x4E79A0
// VERIFIES 0x4E7B20
// VERIFIES 0x4E7BA0
// VERIFIES 0x4E7D30
// VERIFIES 0x4E7E10
// VERIFIES 0x4E7E50
// VERIFIES 0x4E8050
// VERIFIES 0x4E8090
// VERIFIES 0x4E80E0
// VERIFIES 0x4F5130
// VERIFIES 0x40EB80
// VERIFIES 0x40EBC0
// VERIFIES 0x40EC00
// VERIFIES 0x4301C0
// VERIFIES 0x4C6130
// VERIFIES 0x4A8680
// The exit routines of the vectors src/game/initialvalues.cpp defines (the
// generated statics: their markers go below the initializers' through
// tools/initializers.py, which this wave does not touch). Each is the inline
// DynamicVectorClass destructor, pinned by the same vector test.
// VERIFIES 0x40D380
// The central pass of wave 25b adds the generated statics of the middle and
// upper ranges whose exit routines no agent pinned:
// VERIFIES 0x5395C0
// VERIFIES 0x539660
// VERIFIES 0x539700
// VERIFIES 0x750340
// VERIFIES 0x40D400
// VERIFIES 0x40D480
// VERIFIES 0x40D500
// VERIFIES 0x40FB70
// VERIFIES 0x438590
// VERIFIES 0x4C1DD0
// VERIFIES 0x4E66A0
// VERIFIES 0x4E6720
// VERIFIES 0x4E67A0
// VERIFIES 0x4E6920
// VERIFIES 0x4E69A0
// VERIFIES 0x4E6AA0
// VERIFIES 0x4E6B20
// VERIFIES 0x4E6BA0
// VERIFIES 0x4E6C20
// VERIFIES 0x4E6CA0
// VERIFIES 0x4E6DA0
// VERIFIES 0x4E6EA0
// VERIFIES 0x4E6FA0
// VERIFIES 0x4E7320
// VERIFIES 0x4E7620
// VERIFIES 0x4E7820
// VERIFIES 0x4E7920
// VERIFIES 0x4E7A20
// VERIFIES 0x4E7AA0
// VERIFIES 0x4E7C20
// VERIFIES 0x4E7CA0
// VERIFIES 0x4E7D80
// VERIFIES 0x4E7F70
// VERIFIES 0x4E7FF0
#include "anim/animclass.h"
#include "astar/astarclass.h"
#include "audio/vocclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bomb/bomblistclass.h"
#include "display/displaytacticalclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "graphics/motlib.h"
#include "graphics/voxelcachepool.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "serial/winmodemclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "lighting/alphalightingremapclass.h"
#include "map/mouseclass.h"
#include "messagelist/messagelistclass.h"
#include "object/pointerexpirednotification.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "runtime/indexclass.h"
#include "runtime/millisecondtimerclass.h"
#include "runtime/randomstraw.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"
#include "theme/themeclass.h"
#include "evade/evadeclass.h"
#include "platform/osversion.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <type_traits>

// The element types of the vectors the exit routines take down; only
// pointers to them are kept.
class AbstractTypeClass;
class AircraftClass;
class AnimClass;
class BombClass;
class BuildingClass;
class BuildingLightClass;
class BulletTypeClass;
class EBolt;
class FactoryClass;
class InfantryClass;
class MixFileClass;
class ObjectClass;
class OverlayClass;
class ParticleClass;
class ParticleSystemClass;
class ParticleSystemTypeClass;
class SideClass;
class SuperClass;
class TagClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class TerrainTypeClass;
class TubeClass;
class UnitClass;
class WeaponTypeClass;
class AircraftTypeClass;
class AirstrikeClass;
class AITriggerTypeClass;
class AlphaShapeClass;
class AnimTypeClass;
class BuildingTypeClass;
class BulletClass;
class CampaignClass;
class CaptureManagerClass;
class CommandClass;
class ConvertClass;
class DiskLaserClass;
class EgoClass;
class EMPulseClass;
class FoggedObjectClass;
class FootClass;
class HouseTypeClass;
class InfantryTypeClass;
class IsometricTileClass;
class IsometricTileTypeClass;
class LightConvertClass;
class OverlayTypeClass;
class ParticleTypeClass;
class ScriptClass;
class ScriptTypeClass;
class SmudgeClass;
class SmudgeTypeClass;
class SuperWeaponTypeClass;
class TaskForceClass;
class TeamClass;
class TeamTypeClass;
class TriggerClass;
class TriggerTypeClass;
class UnitTypeClass;
class VoxelAnimClass;
class VoxelAnimTypeClass;
class WarheadTypeClass;
class WaveClass;

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A vector of T made in storage, given storage by AddItem, then destroyed
// as the exit routine destroys the static: the storage freed (IsAllocated
// set), Items cleared, IsAllocated and Capacity 0.
template<class Vector>
void TestVector(char const * name)
{
	alignas(Vector) unsigned char storage[sizeof(Vector)];
	Vector * const vector = new (storage) Vector;
	vector->AddItem(nullptr);
	vector->AddItem(nullptr);
	void * const items = vector->Items;
	bool const filled = items != nullptr && vector->IsAllocated && vector->Count == 2;
	FreedCount = 0;
	Watching = true;
	vector->~Vector();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: filled, then its storage freed", name);
	Check(what, filled && WasFreed(items));
	std::snprintf(what, sizeof(what), "%s: Items, IsAllocated and Capacity cleared", name);
	Check(what, vector->Items == nullptr && !vector->IsAllocated && vector->Capacity == 0);
}

template<class T>
void TestPointerVector(char const * name)
{
	TestVector<DynamicVectorClass<T *>>(name);
}

void TestVectors()
{
	TestPointerVector<CommandClass>("CommandClass::Array (0x40BE10)");
	TestPointerVector<LightConvertClass>("LightConvertClass::Array (0x40C1F0)");
	TestPointerVector<IsometricTileClass>("IsometricTileClass::Array (0x40C7E0)");
	TestPointerVector<ScriptClass>("ScriptClass::Array (0x40E7B0)");
	TestPointerVector<VoxelAnimClass>("VoxelAnimClass::Array (0x40EE80)");
	TestPointerVector<WarheadTypeClass>("WarheadTypeClass::Array (0x40F4D0)");
	TestPointerVector<AirstrikeClass>("AirstrikeClass::Array (0x41D2C0)");
	TestPointerVector<AlphaLightingRemapClass>("AlphaLightingRemapClass::Array (0x4200C0)");
	TestPointerVector<AlphaShapeClass>("AlphaShapeClass::Array (0x420920)");
	TestPointerVector<BulletClass>("BulletClass::ScalableBullets (0x466320), BulletClass::Array (0x4E68A0)");
	TestPointerVector<CaptureManagerClass>("CaptureManagerClass::Array (0x471790)");
	TestPointerVector<ConvertClass>("ConvertClass::Array (0x48E6E0)");
	TestPointerVector<DiskLaserClass>("DiskLaserClass::Array (0x4A6CB0)");
	TestPointerVector<EgoClass>("EgoClass::Array (0x4C3C50)");
	TestPointerVector<EMPulseClass>("EMPulseClass::Array (0x4C5250)");
	TestPointerVector<FoggedObjectClass>("FoggedObjectClass::Array (0x4D0790)");
	TestPointerVector<FootClass>("FootClass::Array (0x4D31A0)");
	TestPointerVector<AITriggerTypeClass>("AITriggerTypeClass::Array (0x4E6520)");
	TestPointerVector<TriggerTypeClass>("TriggerTypeClass::Array (0x4E65A0)");
	TestPointerVector<TriggerClass>("TriggerClass::Array (0x4E6620)");
	TestPointerVector<WaveClass>("WaveClass::Array (0x4E6820)");
	TestPointerVector<SmudgeClass>("SmudgeClass::Array (0x4E6A20)");
	TestPointerVector<HouseClass>("HouseClass::Array (0x4E6D20)");
	TestPointerVector<TeamClass>("TeamClass::Array (0x4E6E20)");
	TestPointerVector<CampaignClass>("CampaignClass::Array (0x4E6F20)");
	TestPointerVector<HouseTypeClass>("HouseTypeClass::Array (0x4E7020)");
	TestPointerVector<TaskForceClass>("TaskForceClass::Array (0x4E70A0)");
	TestPointerVector<TeamTypeClass>("TeamTypeClass::Array (0x4E7120)");
	TestPointerVector<ScriptTypeClass>("ScriptTypeClass::Array (0x4E71A0)");
	TestPointerVector<OverlayTypeClass>("OverlayTypeClass::Array (0x4E7220)");
	TestPointerVector<SmudgeTypeClass>("SmudgeTypeClass::Array (0x4E72A0)");
	TestPointerVector<BuildingTypeClass>("BuildingTypeClass::Array (0x4E73A0)");
	TestPointerVector<AircraftTypeClass>("AircraftTypeClass::Array (0x4E7420)");
	TestPointerVector<UnitTypeClass>("UnitTypeClass::Array (0x4E74A0)");
	TestPointerVector<AnimTypeClass>("AnimTypeClass::Array (0x4E7520)");
	TestPointerVector<InfantryTypeClass>("InfantryTypeClass::Array (0x4E75A0)");
	TestPointerVector<VoxelAnimTypeClass>("VoxelAnimTypeClass::Array (0x4E76A0)");
	TestPointerVector<IsometricTileTypeClass>("IsometricTileTypeClass::Array (0x4E7720)");
	TestPointerVector<ParticleTypeClass>("ParticleTypeClass::Array (0x4E77A0)");
	TestPointerVector<SuperWeaponTypeClass>("SuperWeaponTypeClass::Array (0x4E78A0)");
	TestPointerVector<SuperClass>("SuperClass::ShowTimers (0x4E79A0)");
	TestPointerVector<AbstractTypeClass>("AbstractTypeClass::Array (0x4E7BA0)");
	TestPointerVector<HouseClass::BuildChoiceClass>("HouseClass::BuildChoices (0x4F5130)");
	TestPointerVector<MixFileClass>("MixFileClass::Array (0x40D380)");
	TestPointerVector<MixFileClass>("MixFileClass::Array_Alt (0x40D400)");
	TestPointerVector<MixFileClass>("MixFileClass::Maps (0x40D480)");
	TestPointerVector<MixFileClass>("MixFileClass::Movies (0x40D500)");
	TestPointerVector<WeaponTypeClass>("WeaponTypeClass::Array (0x40FB70)");
	TestPointerVector<BombClass>("0x89C668 (0x438590)");
	TestPointerVector<EBolt>("EBolt::Array (0x4C1DD0)");
	TestPointerVector<BuildingLightClass>("BuildingLightClass::Array (0x4E66A0)");
	TestVector<DynamicVectorClass<AnimClass const *>>("LightningStorm::CloudsManifesting, CloudsPresent and BoltsPresent (0x5395C0, 0x539660, 0x539700)");
	TestPointerVector<VocClass>("VocClass::Array (0x750340)");
	TestPointerVector<ParticleSystemClass>("ParticleSystemClass::Array (0x4E6720)");
	TestPointerVector<TubeClass>("TubeClass::Array (0x4E67A0)");
	TestPointerVector<OverlayClass>("OverlayClass::Array (0x4E6920)");
	TestPointerVector<ParticleClass>("0xA83DC8 (0x4E69A0)");
	TestPointerVector<TerrainClass>("TerrainClass::Array (0x4E6AA0)");
	TestPointerVector<InfantryClass>("InfantryClass::Array (0x4E6B20)");
	TestPointerVector<BuildingClass>("BuildingClass::Array (0x4E6BA0)");
	TestPointerVector<AircraftClass>("AircraftClass::Array (0x4E6C20)");
	TestPointerVector<UnitClass>("UnitClass::Array (0x4E6CA0)");
	TestPointerVector<AnimClass>("AnimClass::Array (0x4E6DA0)");
	TestPointerVector<FactoryClass>("FactoryClass::Array (0x4E6EA0)");
	TestPointerVector<SideClass>("0x8B4120 (0x4E6FA0)");
	TestPointerVector<TerrainTypeClass>("0xA8E318 (0x4E7320)");
	TestPointerVector<BulletTypeClass>("0xA83C80 (0x4E7620)");
	TestPointerVector<ParticleSystemTypeClass>("0xA83D68 (0x4E7820)");
	TestPointerVector<SuperClass>("SuperClass::Array (0x4E7920)");
	TestPointerVector<TechnoClass>("TechnoClass::Array (0x4E7A20)");
	TestPointerVector<TechnoTypeClass>("TechnoTypeClass::Array (0x4E7AA0)");
	TestPointerVector<BuildingClass>("0x8B41E0 (0x4E7C20)");
	TestPointerVector<AnimClass>("0xA83E00 (0x4E7CA0)");
	TestPointerVector<ObjectClass>("ObjectClass::CurrentObjects (0x4E7D80)");
	TestPointerVector<TagClass>("0x8B41A8 (0x4E7F70)");
	TestPointerVector<TagClass>("0x8B40C8 (0x4E7FF0)");
	TestVector<LogicClass>("LogicClass::Instance (0x40CBC0)");
	TestVector<LayerClass>("LayerArray (0x4A8680)");

	// The notification list: its vector is the whole object.
	alignas(PointerExpiredNotification) unsigned char storage[sizeof(PointerExpiredNotification)];
	PointerExpiredNotification * const list = new (storage) PointerExpiredNotification;
	list->Array.AddItem(nullptr);
	void * const items = list->Array.Items;
	FreedCount = 0;
	Watching = true;
	list->~PointerExpiredNotification();
	Watching = false;
	Check("NotifyInvalid_A8E360 (0x4E7B20): its storage freed and cleared", WasFreed(items)
		&& list->Array.Items == nullptr && list->Array.Capacity == 0 && !list->Array.IsAllocated);
}

// The index tables (0x40BDA0, 0x4D0820): the table freed, every word and
// the sorted flag cleared.
template<class T>
void TestIndex(char const * name)
{
	alignas(IndexClass<T>) unsigned char storage[sizeof(IndexClass<T>)];
	IndexClass<T> * const index = new (storage) IndexClass<T>;
	index->Add_Index(5, T{});
	void * const table = index->IndexTable;
	FreedCount = 0;
	Watching = true;
	index->~IndexClass<T>();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: the table freed, the words cleared", name);
	Check(what, table != nullptr && WasFreed(table) && index->IndexTable == nullptr && index->IndexCount == 0
		&& index->IndexSize == 0 && !index->IsSorted && index->Archive == nullptr);
}

void TestBombList()
{
	// 0x40B5C0: Clear (the lists made again at their old capacity, the
	// delay 45), then the detectors' storage freed, then the bombs'.
	alignas(BombListClass) unsigned char storage[sizeof(BombListClass)];
	BombListClass * const list = new (storage) BombListClass;
	list->Bombs.AddItem(nullptr);
	list->Detectors.AddItem(nullptr);
	void * const bombs = list->Bombs.Items;
	void * const detectors = list->Detectors.Items;
	FreedCount = 0;
	Watching = true;
	list->~BombListClass();
	Watching = false;
	Check("bomb list: the old storage freed by Clear", WasFreed(bombs) && WasFreed(detectors));
	Check("bomb list: then the storage Clear made, detectors first", FreedCount == 4 && Freed[0] == bombs
		&& Freed[1] == detectors && Freed[2] != bombs && Freed[3] != detectors);
	Check("bomb list: Clear's delay", list->UpdateDelay == 45);
	Check("bomb list: both vectors cleared", list->Bombs.Items == nullptr && list->Detectors.Items == nullptr
		&& list->Bombs.Capacity == 0 && list->Detectors.Capacity == 0);
}

void TestAStar()
{
	// 0x40AFC0 runs ~AStarClass (0x42A900) on the instance.
	alignas(AStarClass) static unsigned char storage[sizeof(AStarClass)];
	AStarClass * const astar = new (storage) AStarClass;
	bool const made = astar->PathQueue != nullptr && astar->HierarchyQueue != nullptr;
	astar->~AStarClass();
	Check("A*: made, then its queues cleared", made && astar->PathQueue == nullptr && astar->HierarchyQueue == nullptr);
}

void TestINI()
{
	// 0x40E050, 0x40E100, 0x40E1B0, 0x40E260, 0x40E310 jump to
	// INIClass::~INIClass (0x5256F0) with the static in ECX.
	CCINIClass * const ini = new CCINIClass;
	ini->WriteString("Section", "Key", "Value");
	FreedCount = 0;
	Watching = true;
	delete ini;
	Watching = false;
	Check("INI: the section, its entry and the object freed", FreedCount >= 3 && WasFreed(ini));
}

void TestVoxelPool()
{
	// 0x40F290 jumps to ~VoxelCachePool (0x6C89D0).
	VoxelCachePool * const pool = new VoxelCachePool(64);
	void * const block = pool->Block;
	FreedCount = 0;
	Watching = true;
	delete pool;
	Watching = false;
	Check("voxel pool: its block freed", block != nullptr && WasFreed(block));
}

void TestSession()
{
	// 0x4E8050 jumps to ~SessionClass (0x697840).
	SessionClass * const session = new SessionClass();
	char * const text = static_cast<char *>(::operator new(16));
	session->InitStrings.AddItem(text);
	FreedCount = 0;
	Watching = true;
	delete session;
	Watching = false;
	Check("session: its strings deleted first", FreedCount >= 1 && Freed[0] == text);
}

void TestNetManagers()
{
	// 0x4E8090 (~NullModemClass 0x5F1650) and 0x4E80E0 (~IPXManagerClass
	// 0x5409F0) on objects made with the statics' arguments; no modem.
	WinModemClass::Instance = nullptr;
	NullModemClass * const modem = new NullModemClass(0x10, 0x10, 0xEC, 0x1234);
	FreedCount = 0;
	Watching = true;
	delete modem;
	Watching = false;
	Check("null modem: destroyed and freed", WasFreed(modem) && WinModemClass::Instance == nullptr);
	IPXManagerClass * const ipx = new IPXManagerClass(0x1C7, 0x22E, 0xA0, 0x20, 0x8813, 0xAA04);
	FreedCount = 0;
	Watching = true;
	delete ipx;
	Watching = false;
	Check("IPX manager: destroyed and freed", WasFreed(ipx));
}

void TestRandomStraw()
{
	// 0x4E7D30 jumps to RandomStraw's destructor (0x661700).
	alignas(RandomStraw) unsigned char storage[sizeof(RandomStraw)];
	RandomStraw * const straw = new (storage) RandomStraw;
	straw->SeedBits = 5;
	straw->Current = 3;
	straw->~RandomStraw();
	Check("random straw: the counters cleared", straw->SeedBits == 0 && straw->Current == 0
		&& straw->Random[0].Seed == 0);
}

void TestMouse()
{
	// 0x40D1B0: MouseClass's destructor body on the map object (the
	// strips' cameos, the radar layer's destructor 0x652C00).
	INoticeSink * const sink = Planning::unknown_AC4B80;
	void * const storage = ::operator new(sizeof(MouseClass));
	MouseClass * const mouse = new (storage) MouseClass;
	void * const first = ::operator new(16);
	void * const second = ::operator new(16);
	mouse->unknown_123C = static_cast<decltype(mouse->unknown_123C)>(first);
	mouse->unknown_1274 = static_cast<decltype(mouse->unknown_1274)>(second);
	FreedCount = 0;
	Watching = true;
	mouse->~MouseClass(); // the static's destruction: no free of the object itself
	Watching = false;
	::operator delete(storage);
	Planning::unknown_AC4B80 = sink;
	Check("mouse: the radar layer's pictures freed", WasFreed(first) && WasFreed(second));
}

void TestTheme()
{
	// 0x4E7E50: the theme list's destructor in line.
	ThemeClass * const theme = new ThemeClass;
	theme->Themes.Items = static_cast<decltype(theme->Themes.Items)>(::operator new(16));
	theme->Themes.IsAllocated = true;
	theme->Themes.Capacity = 4;
	void * const items = theme->Themes.Items;
	FreedCount = 0;
	Watching = true;
	delete theme;
	Watching = false;
	Check("theme: the list's storage freed", WasFreed(items) && WasFreed(theme));
}

void TestTactical()
{
	// 0x4A8710: GadgetClass's destructor (0x4E1390) on the gadget, once.
	DisplayTacticalClass * const first = new DisplayTacticalClass;
	DisplayTacticalClass * const second = new DisplayTacticalClass;
	second->Add(*first);
	bool const linked = first->GetNext() == second;
	delete second;
	Check("tactical gadget: it leaves the chain", linked && first->GetNext() == nullptr);
	delete first;
}

void TestBeacons()
{
	// 0x4301C0: the beacons freed when any was made, the count cleared.
	alignas(BeaconManagerClass) unsigned char storage[sizeof(BeaconManagerClass)];
	BeaconManagerClass * const manager = new (storage) BeaconManagerClass;
	void * const beacon = ::operator new(32);
	manager->Beacons[2][1] = static_cast<BeaconClass *>(beacon);
	manager->AllocatedCount = 1;
	FreedCount = 0;
	Watching = true;
	manager->~BeaconManagerClass();
	Watching = false;
	Check("beacons: freed and forgotten", WasFreed(beacon) && manager->Beacons[2][1] == nullptr
		&& manager->AllocatedCount == 0);
}

// An interface that counts its releases.
struct CountedInterface : Unsorted::Unknown87F7B8Interface
{
	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return static_cast<unsigned long>(++Releases); }
	int Releases = 0;
};

void TestReleases()
{
	// 0x40D220: slot 2 of the held interface, the word left as it is.
	Unsorted::Unknown_87F7B8 = nullptr;
	Unsorted::Release_Unknown_87F7B8();
	CountedInterface held;
	Unsorted::Unknown_87F7B8 = static_cast<Unsorted::Unknown87F7B8Interface *>(&held);
	Unsorted::Release_Unknown_87F7B8();
	Check("0x87F7B8: released once, the word kept", held.Releases == 1
		&& Unsorted::Unknown_87F7B8 == static_cast<Unsorted::Unknown87F7B8Interface *>(&held));
	Unsorted::Unknown_87F7B8 = nullptr; // nothing for the exit routine at exit

	// 0x4E7E10: VoxelStruct::Release on the drop pod's pair.
	Game::DropPodVoxels = new VoxLib;
	Game::DropPodMotion = new MotLib;
	void * const voxels = Game::DropPodVoxels;
	void * const motion = Game::DropPodMotion;
	FreedCount = 0;
	Watching = true;
	Game::Release_DropPodVoxels();
	Watching = false;
	Check("drop pod: both deleted and cleared", WasFreed(voxels) && WasFreed(motion)
		&& Game::DropPodVoxels == nullptr && Game::DropPodMotion == nullptr);
}

void TestTrivial()
{
	// The lone `ret`s: 0x40FF30 (OSVersionClass), 0x40EB80 (FrameTimer),
	// 0x40EC00 (TickStopwatch), 0x4C6130 (EvadeClass); 0x40EBC0 runs the
	// clock word's destructor (MillisecondClock, nothing on the host) and
	// 0x40D330 MillisecondTimerClass's (timeEndPeriod, nothing on the
	// host); 0x40AD80 the empty ~Allocator (0x420130).
	Check("OS version: nothing to destroy", std::is_trivially_destructible_v<OSVersionClass>);
	Check("timers: nothing to destroy", std::is_trivially_destructible_v<CDTimerClass>
		&& std::is_trivially_destructible_v<TickStopwatch>);
	Check("evade: nothing to destroy", std::is_trivially_destructible_v<EvadeClass>);
	MillisecondTimerClass * const timer = new MillisecondTimerClass;
	delete timer;
	AlphaLightingRemapClass::Allocator * const allocator = new AlphaLightingRemapClass::Allocator;
	FreedCount = 0;
	Watching = true;
	delete allocator;
	Watching = false;
	Check("allocator: destroyed (nothing else) and freed", FreedCount == 1 && WasFreed(allocator));
}

} // namespace

int main()
{
	TestVectors();
	TestIndex<CommandClass *>("CommandClass::Hotkeys (0x40BDA0)");
	TestIndex<FoggedObjectClass *>("FoggedObjectClass::Index (0x4D0820)");
	TestBombList();
	TestAStar();
	TestINI();
	TestVoxelPool();
	TestSession();
	TestNetManagers();
	TestRandomStraw();
	TestMouse();
	TestTheme();
	TestTactical();
	TestBeacons();
	TestReleases();
	TestTrivial();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all exit routine checks passed\n");
	return 0;
}
