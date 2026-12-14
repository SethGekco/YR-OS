#include "game/gameclear.h"
#include "graphics/shpstruct.h"
#include "library/gamma11.h"
#include "library/gamma2campaign.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/library.h"

#include "abstract/abstractclass.h"
#include "abstracttype/abstracttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "alphashape/alphashapeclass.h"
#include "anim/animclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bomb/bombclass.h"
#include "bullet/bulletclass.h"
#include "buildinglight/buildinglightclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "disklaser/disklaserclass.h"
#include "ebolt/ebolt.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "file/ccfileclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightsourceclass.h"
#include "linetrail/linetrail.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "overlay/overlayclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particlesystemclass.h"
#include "pending/seams_middle.h"
#include "platform/findfile.h"
#include "platform/stricmp.h"
#include "radsite/radsiteclass.h"
#include "runtime/fixes.h"
#include "side/sideclass.h"
#include "spawn/spawnmanagerclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetindex.h"
#include "team/scriptclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "tube/tubeclass.h"
#include "wave/waveclass.h"

#include <new>

namespace {

// One list emptied the way Clear_All_Objects does: its first object
// deleted (the deleting destructor, slot 8; the destructor takes the
// object out of the list) until the count is 0. A null first entry is
// skipped over without being taken out, so the loop never ends then, as
// in the executable.
template<class T>
void Delete_Front_Until_Empty(DynamicVectorClass<T *> & list)
{
	while (list.Count != 0) {
		if (list.Items[0] != nullptr) {
			delete list.Items[0];
		}
	}
}

} // namespace

// gamemd 0x534450 Game::Clear_All_Objects() (?)
void Game::Clear_All_Objects()
{
	++Unsorted::ScenarioInit; // 0xA8E7AC

	DestroyedObjects.Count = 0; // 0xB0F6A8
	DestroyedObjects.VectorClass<AbstractClass *>::Clear(); // 0x4E0410, called directly
	SHPReference::Clear_All(); // 0x69E210

	// TargetIndex (0xB0E840): sorted first (Search_For_Node's step, in
	// line), then the first pair's object deleted (slot 8); its destructor
	// takes it out of the index.
	while (TargetIndex.IndexCount != 0) {
		TargetIndex.Sort_Table(); // qsort with 0x41C610, the archive forgotten
		AbstractClass * const object = TargetIndex.IndexTable[0].Data;
		if (object != nullptr) {
			delete object;
		}
	}
	AbstractClass::RemoveAllInactive(); // 0x725C70

	// The bullets are released (slot 2), not deleted: the last reference
	// gone, Release deletes the bullet.
	while (BulletClass::Array.Count != 0) { // 0xA8ED50
		BulletClass::Array.Items[0]->Release();
	}
	AbstractClass::RemoveAllInactive();

	Delete_Front_Until_Empty(PointerExpiredNotification::NotifyInvalid_A8E360.Array); // 0xA8E360
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TagClass::Array); // 0xB0E720
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TriggerClass::Array); // 0xA8EAE8
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TubeClass::Array); // 0x8B4138
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(BuildingLightClass::Array); // 0x8B4190
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(OverlayClass::Array); // 0xA8EC50
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(ParticleSystemClass::Array); // 0xA80208
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(WaveClass::Array); // 0xA8EC38
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(FactoryClass::Array); // 0xA83E30
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(SideClass::Array); // 0x8B4120
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TeamClass::Array); // 0x8B40E8
	AbstractClass::RemoveAllInactive();
	// HouseClass::Array (0xA80228) through its two words (the references
	// ArrayCount and ArrayItems).
	while (HouseClass::ArrayCount != 0) { // 0xA80238
		if (HouseClass::ArrayItems[0] != nullptr) { // 0xA8022C
			delete HouseClass::ArrayItems[0];
		}
	}
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(AnimClass::Array); // 0xA8E9A8
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(ScriptClass::Array); // 0x8872B0
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(RadSiteClass::Array); // 0xB04BD0
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(LightSourceClass::Array); // 0xABCA10
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(EMPulseClass::Array); // 0x8A3870
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(CaptureManagerClass::Array); // 0x89E0F0
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(DiskLaserClass::Array); // 0x8A0208
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(ParasiteClass::Array); // 0xAC4910
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TemporalClass::Array); // 0xB0EC60
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(AirstrikeClass::Array); // 0x889FB8
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(SpawnManagerClass::Array); // 0xB0B880
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(BombClass::Array); // 0x89C668
	AbstractClass::RemoveAllInactive();
	// The spotlights have no vtable: the destructor (0x5FF2D0) is called
	// and the memory freed (0x7C8B3D).
	Delete_Front_Until_Empty(SpotlightClass::Array); // 0xAC1678
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(FoggedObjectClass::Array); // 0x8B3D10
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(AlphaShapeClass::Array); // 0x88A0F0
	AbstractClass::RemoveAllInactive();
	Delete_Front_Until_Empty(TerrainClass::Array); // 0xA8E988
	AbstractClass::RemoveAllInactive();

	EBolt::DeleteAll();          // 0x4C29E0
	LineTrail::DeleteAll();      // 0x556DF0
	LaserDrawClass::DeleteAll(); // 0x550000

	Delete_Front_Until_Empty(AbstractTypeClass::Array); // 0xA8E968
	AbstractClass::RemoveAllInactive();

	delete TacticalClass::Instance; // 0x887324, slot 8 when not null
	TacticalClass::Instance = nullptr;
	MapClass::Instance.DestructCells(); // 0x565B00
	AbstractClass::RemoveAllInactive();
	BeaconManagerClass::Instance.Reset(); // 0x430980 on 0x89C3B0
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 (Ares 0.4): the kept radars go with the scenario.
		Library::Gamma4::Scenario_Cleared();
		// LIBRARY Gamma5 (Ares 0.5): the sensor arrays' records and the heal
		// clocks.
		Library::Gamma5::Sensors_Cleared();
		Library::Gamma5::Tiberium_Cleared();
		// LIBRARY Gamma11 (Ares 2.0): the spied kinds.
		Library::Gamma11::Scenario_Cleared();
	}

	--Unsorted::ScenarioInit;
}

namespace {

// One campaign file read into a fresh CCINIClass and handed to
// CampaignClass::CreateFromINIList, as Init_Campaigns does twice in line.
// The executable allocates the 0x58-byte object with operator new and, in
// the loop over the matches, calls ReadCCFile on it unchecked (on the
// null answer of a failed allocation: a fault).
void Read_Campaign_File(char const * name)
{
	CCFileClass file(name); // 0x4739F0
	CCINIClass * ini = new (std::nothrow) CCINIClass;
	if constexpr (Fixes::Enabled) {
		// FIX CampaignFileNoMemory: the executable reads the campaign
		// file into the null answer of a failed CCINIClass allocation (a
		// fault); this skips the file.
		if (ini == nullptr) {
			return;
		}
	}
	ini->ReadCCFile(&file, false, false); // 0x4741F0, its answer dropped
	CampaignClass::CreateFromINIList(ini); // 0x46CE10
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (0.2): the battles' DebugOnly=, HoverSound= and
		// Summary= kept for the campaign menu.
		Library::Gamma2::Read_Campaign_Keys(ini);
	}
	delete ini; // slot 0
	// ~CCFileClass (0x431B80 with ~Buffer 0x43AE50 in line) on the way out.
}

} // namespace

// gamemd 0x52CB90 Game::Init_Campaigns() (?)
void Game::Init_Campaigns()
{
	bool found = false;
	Platform::FindData data;
	void * const handle = Platform::Find_First("BATTLEMD*.INI", &data); // 0x8261A8
	if (handle != Platform::Find_Invalid()) {
		do {
			if ((data.Attributes & 0x116) == 0) {
				// The short (8.3) name, cAlternateFileName (+0x130), is
				// used unless it is empty. The find shim does not carry it
				// (NEEDS Platform::FindData::AlternateFileName), so it
				// counts as empty here and the long name is used.
				char const * const name = data.FileName; // +0x2C
				Read_Campaign_File(name);
				if (Platform_Stricmp(name, "BATTLEMD.INI") == 0) { // _stricmp 0x7C8D20, 0x826198
					found = true;
				}
			}
		} while (Platform::Find_Next(handle, &data) != 0);
		Platform::Find_Close(handle);
		if (found) {
			return;
		}
	}
	Read_Campaign_File("BATTLEMD.INI"); // 0x826198
}
