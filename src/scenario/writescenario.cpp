#include "scenario/scenarioclass.h"

#include "aircraft/aircraftclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "mapseed/mapseedclass.h"
#include "overlay/overlayclass.h"
#include "pending/seams_upper.h"
#include "scenario/previewclass.h"
#include "smudge/smudgeclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"
#include "unit/unitclass.h"

// gamemd 0x687CE0 ScenarioClass::Write_Scenario_INI(char const *, bool) (?)
void ScenarioClass::Write_Scenario_INI(char const * name, bool multiplayer)
{
	// The INI on the stack (esp+0x14), its construction inlined: the
	// GenericList, the IndexClass, Digested false.
	CCINIClass ini;
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		// A CCFileClass asked whether the file exists (slot 5 with false),
		// destroyed, and a second one made to read it.
		bool exists = false;
		{
			CCFileClass probe(name); // 0x4739F0
			exists = probe.Exists(false);
		}
		if (exists) {
			CCFileClass file(name);
			ini.ReadCCFile(&file, true, false); // 0x4741F0
		}
	}
	// The whole flag register (EDX) is handed on; the tests below look at
	// its low byte.
	Instance->Write_Basic(ini, multiplayer); // 0xA8B230; 0x68AD70
	if (!multiplayer) {
		HouseClass::Write_INI_List(ini); // 0x501160
	} else {
		PreviewClass * const seeded = MapSeedClass::Instance.Preview; // 0xABE154 (+0x17C)
		if (seeded == nullptr || seeded->ImageSurface == nullptr) { // +0x00
			PreviewClass made;           // esp+0x10; 0x6406E0
			made.GeneratePreviewImage(); // 0x641140
			made.WritePreviewPack(ini);  // 0x6418B0
			// ~PreviewClass 0x6406F0.
		} else {
			seeded->WritePreviewPack(ini);
		}
	}
	DisplayClass::Instance.WriteToINI(ini); // 0x87F7E8; 0x4AD7E0
	TerrainClass::Write_INI(ini);           // 0x71CB90
	UnitClass::WriteINI(&ini);              // 0x7436E0
	InfantryClass::WriteINI(&ini);          // 0x51FEF0
	AircraftClass::WriteINI(&ini);          // 0x41AF80
	BuildingClass::WriteINI(&ini);          // 0x44FE60
	OverlayClass::Write_INI(ini);           // 0x5FD6A0
	SmudgeClass::Write_INI(ini);            // 0x6B4DD0
	Seam::TubeClass_Write_INI(ini);         // 0x728280
	if (!multiplayer || Unsorted::ArmageddonMode) {
		// The local (not global) lists: EDX 0.
		ScriptTypeClass::SaveToINIList(&ini, 0);       // 0x691B30
		TaskForceClass::SaveToINIList(&ini, 0);        // 0x6E8340
		TeamTypeClass::SaveToINIList(&ini, 0);         // 0x6F1AB0
		AITriggerTypeClass::SaveToINIList(&ini, false); // 0x41F490
	}
	TriggerTypeClass::SaveToINIList(&ini); // 0x727880
	TagTypeClass::SaveToINIList(&ini);     // 0x6E5FE0
	RawFileClass file(name);               // 0x65CA80
	ini.WriteCCFile(&file, true);          // 0x474430, the answer dropped
	// ~RawFileClass 0x65CA00, ~INIClass 0x5256F0.
}
