// The static initializers of the lower range's globals (wave 21b): each
// array is an empty DynamicVectorClass (no storage, Count 0, Capacity 0,
// IsInitialized, not allocated, a growth step of 10); the bomb list's two
// vectors and its UpdateDelay of 100; the path finder's constructor
// (0x42A6D0) and the CD drive list's (0x4E6070, the host's CD drives:
// none natively, w31_hostcd.h); the four palettes zeroed. Read first
// thing in main, before anything adds to them. Expected values by hand
// from the disassembly of each initializer.
// VERIFIES 0x40AFA0
// VERIFIES 0x40B540
// VERIFIES 0x40C1B0
// VERIFIES 0x41D280
// VERIFIES 0x420080
// VERIFIES 0x4208E0
// VERIFIES 0x471750
// VERIFIES 0x48E6A0
// VERIFIES 0x4A6C70
// VERIFIES 0x4C5210
// VERIFIES 0x4D0750
// VERIFIES 0x4D07F0
// VERIFIES 0x4D3160
// VERIFIES 0x4E64E0
// VERIFIES 0x4E6EE0
// VERIFIES 0x4E7360
// VERIFIES 0x4E73E0
// VERIFIES 0x4E74E0
// VERIFIES 0x4E7560
// VERIFIES 0x4E76E0
// VERIFIES 0x4E80F0
// VERIFIES 0x752210
// VERIFIES 0x40D8C0
// VERIFIES 0x40D8E0
// VERIFIES 0x40D940
// VERIFIES 0x40D9A0
#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "astar/astarclass.h"
#include "audio/voxclass.h"
#include "bomb/bomblistclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "cddrive/cddrivemanagerclass.h"
#include "w31_hostcd.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "disklaser/disklaserclass.h"
#include "empulse/empulseclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "foot/footclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/alphalightingremapclass.h"
#include "lighting/lightconvertclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<typename T>
bool Empty(DynamicVectorClass<T> const & vector)
{
	return vector.Items == nullptr && vector.Capacity == 0 && vector.IsInitialized && !vector.IsAllocated
		&& vector.Count == 0 && vector.CapacityIncrement == 10;
}

bool Black(BytePalette const & palette)
{
	for (ColorStruct const & entry : palette.Entries) {
		if (entry.R != 0 || entry.G != 0 || entry.B != 0) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	Check("LightConvertClass::Array", Empty(LightConvertClass::Array));
	Check("AirstrikeClass::Array", Empty(AirstrikeClass::Array));
	Check("AlphaLightingRemapClass::Array", Empty(AlphaLightingRemapClass::Array));
	Check("AlphaShapeClass::Array", Empty(AlphaShapeClass::Array));
	Check("CaptureManagerClass::Array", Empty(CaptureManagerClass::Array));
	Check("ConvertClass::Array", Empty(ConvertClass::Array));
	Check("DiskLaserClass::Array", Empty(DiskLaserClass::Array));
	Check("EMPulseClass::Array", Empty(EMPulseClass::Array));
	Check("FoggedObjectClass::Array", Empty(FoggedObjectClass::Array));
	Check("FootClass::Array", Empty(FootClass::Array));
	Check("AITriggerTypeClass::Array", Empty(AITriggerTypeClass::Array));
	Check("CampaignClass::Array", Empty(CampaignClass::Array));
	Check("BuildingTypeClass::Array", Empty(BuildingTypeClass::Array));
	Check("AircraftTypeClass::Array", Empty(AircraftTypeClass::Array));
	Check("AnimTypeClass::Array", Empty(AnimTypeClass::Array));
	Check("InfantryTypeClass::Array", Empty(InfantryTypeClass::Array));
	Check("IsometricTileTypeClass::Array", Empty(IsometricTileTypeClass::Array));
	Check("VoxClass::Array", Empty(VoxClass::Array));

	IndexClass<FoggedObjectClass *> const & index = FoggedObjectClass::Index;
	Check("FoggedObjectClass::Index: no table, no pairs, unsorted, no archive", index.IndexTable == nullptr
		&& index.IndexCount == 0 && index.IndexSize == 0 && !index.IsSorted && index.Archive == nullptr);

	BombListClass const & bombs = BombListClass::Instance;
	Check("BombListClass::Instance: both vectors empty, UpdateDelay 100", Empty(bombs.Bombs) && Empty(bombs.Detectors)
		&& bombs.UpdateDelay == 100);

	AStarClass const & finder = AStarClass::Instance;
	Check("AStarClass::Instance: constructed (CanFindPath, cost factor 1, no search)", finder.CanFindPath
		&& finder.PathCostFactor == 1.0f && finder.SearchID == -1 && finder.PathLength == -1
		&& finder.PathQueue != nullptr);

	CDDriveManagerClass const & drives = CDDriveManagerClass::Instance;
	Check("CDDriveManagerClass::Instance: constructed, the host's CD drives (none natively)",
		W31HoldsHostCDDrives(drives) && drives.unknown_6C == 0);

	Check("TEMPERAT_PAL black", Black(FileSystem::TEMPERAT_PAL));
	Check("UnitPalette black", Black(FileSystem::UnitPalette));
	Check("TEMPERAT_PAL_Copy black", Black(FileSystem::TEMPERAT_PAL_Copy));
	Check("WAYPOINT_PAL black", Black(FileSystem::WAYPOINT_PAL));

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
