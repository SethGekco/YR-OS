// RulesClass::Init (0x6686C0): the rules made afresh.

#include "rules/rulesclass.h"

#include "runtime/fixes.h"
#include "animtype/animtypeclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superweapontypeclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

namespace {

// Every object of a list deleted, the first one each time (slot 8, the
// deleting destructor, which takes it out of the list). A null first
// entry spins forever (see FIX DeleteEachNullEntry in Init).
template<class T>
void Delete_Each(DynamicVectorClass<T *> & array)
{
	while (array.Count != 0) {
		T * const first = array.Items[0];
		if constexpr (Fixes::Enabled) {
			if (first == nullptr) {
				break; // FIX DeleteEachNullEntry
			}
		}
		delete first; // nothing for null: the loop goes round again
	}
}

// The same, the count then set to 0.
template<class T>
void Delete_All(DynamicVectorClass<T *> & array)
{
	Delete_Each(array);
	array.Count = 0;
}

} // namespace

// gamemd 0x6686C0 RulesClass::Init(CCINIClass *)
void RulesClass::Init(CCINIClass * ini)
{
	// FIX DeleteEachNullEntry: the executable deletes each list's first
	// entry until the list is empty, spinning forever on a null first entry
	// (nothing takes it out); this ends the loop there.
	// The colour schemes: the destructor (0x68C8D0) and operator delete
	// called directly; then the vector's own Clear (0x627F00) and the
	// palette colours (0x6269A0).
	Delete_All(ColorScheme::Array); // 0xB054D0
	ColorScheme::Array.VectorClass<ColorScheme *>::Clear();
	ColorScheme::ClearPaletteColors();
	Delete_All(TeamTypeClass::Array);           // 0xA8ECA0
	Delete_All(TaskForceClass::Array);          // 0xA8E8D0
	Delete_All(ScriptTypeClass::Array);         // 0x8B41C8
	Delete_All(OverlayTypeClass::Array);        // 0xA83D80
	Delete_All(SmudgeTypeClass::Array);         // 0xA8EC18
	Delete_All(TerrainTypeClass::Array);        // 0xA8E318
	Delete_All(InfantryTypeClass::Array);       // 0xA8E348
	Delete_All(UnitTypeClass::Array);           // 0xA83CE0
	Delete_All(AircraftTypeClass::Array);       // 0xA8B218
	Delete_All(BulletTypeClass::Array);         // 0xA83C80
	Delete_All(BuildingTypeClass::Array);       // 0xA83C68
	Delete_All(SuperWeaponTypeClass::Array);    // 0xA8E330
	Delete_All(AnimTypeClass::Array);           // 0x8B4150
	Delete_All(WeaponTypeClass::Array);         // 0x887568
	Delete_All(WarheadTypeClass::Array);        // 0x8874C0
	Delete_All(VoxelAnimTypeClass::Array);      // 0xA8EB28
	Delete_All(ParticleTypeClass::Array);       // 0xA83D98
	Delete_All(ParticleSystemTypeClass::Array); // 0xA83D68
	// The houses' vector (0xA80228) is declared as its Items and Count.
	while (HouseClass::ArrayCount != 0) { // 0xA80238
		HouseClass * const first = HouseClass::ArrayItems[0]; // 0xA8022C
		if constexpr (Fixes::Enabled) {
			if (first == nullptr) {
				break; // FIX DeleteEachNullEntry, as in Delete_Each
			}
		}
		delete first;
	}
	HouseClass::ArrayCount = 0;
	// The countries' count is not set to 0 afterwards (they leave the
	// list themselves).
	Delete_Each(HouseTypeClass::Array); // 0xA83C98

	Read_Maximums(ini); // the work of Read_Maximums (0x672230), inline here: [Maximums] Players
	Read_File(ini); // 0x668BF0
	for (ColorStruct & color : ColorAdd) { // +0x1874, 16 x 3 bytes
		color = ColorStruct{};
	}
	{
		CCFileClass file("LANGRULE.INI"); // 0x826228; 0x4739F0
		if (file.Exists(false)) { // 0x473C50, compared with 1
			CCINIClass language; // the constructor inline (vtable 0x7E1AF4)
			if (language.ReadCCFile(&file, true, false) > 1) { // 0x4741F0
				// Quirk kept: a load answering more than 1 skips
				// [ColorAdd] and the game mode's INI.
				return; // the INI's destructor (0x5256F0), then the file's
			}
			Read_File(&language);
		}
		// Read_ColorAdd's body inlined (0x66D480; the entries past the
		// sixteen written behind the table, FIX ColorAddPastTable, see
		// Read_ColorAdd).
		Read_ColorAdd(ini);
		SessionClass const & session = SessionClass::Instance; // 0xA8B238
		if (session.GameMode != 0 && session.MPGameMode != nullptr) { // 0xA8B23C
			Read_File(session.MPGameMode->GetINI()); // 0x5D67B0
		}
	} // the file's destructor (0x43AE50, 0x431B80)
}
