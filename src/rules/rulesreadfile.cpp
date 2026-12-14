// RulesClass::Read_File (wave 18b, upper range): the whole rules file.
#include "rules/rulesclass.h"

#include "ini/cciniclass.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"

// gamemd 0x668BF0 RulesClass::Read_File(CCINIClass*)
bool RulesClass::Read_File(CCINIClass * ini)
{
	Read_Colors(ini); // 0x66D3A0
	// Inlined in the original, each the body of the reader called here:
	// [ColorAdd] (0x66D480's, the section asked for with INIClass::Exists,
	// 0x679F40, instead of GetSection: the same answer) and [Countries]
	// (0x6722F0's).
	Read_ColorAdd(ini);
	Read_Countries(ini);
	Read_Sides(ini); // 0x672440
	// Inlined as well: [OverlayTypes] (0x672840's body), [SuperWeaponTypes]
	// (0x6725F0's), [Warheads] (0x672990's), [SmudgeTypes] (0x6727D0's)
	// and [TerrainTypes] (0x6726D0's).
	Read_OverlayTypes(ini);
	Read_SuperWeaponTypes(ini);
	Read_Warheads(ini);
	Read_SmudgeTypes(ini);
	Read_TerrainTypes(ini);
	Read_BuildingTypes(ini);             // 0x672660
	Read_VehicleTypes(ini);              // 0x672360
	Read_AircraftTypes(ini);             // 0x6723D0
	Read_InfantryTypes(ini);             // 0x672280
	Read_Animations(ini);                // 0x6728B0
	Read_VoxelAnims(ini);                // 0x672920
	Read_Particles(ini);                 // 0x672A00
	Read_ParticleSystems(ini);           // 0x672A70
	Read_JumpjetControls(ini);           // 0x6743D0
	Read_MultiplayerDialogSettings(ini); // 0x671EA0
	Read_AI(ini);                        // 0x672AE0
	Read_Powerups(ini);                  // 0x673E80
	Read_LandCharacteristics(ini);       // 0x674000
	Read_IQ(ini);                        // 0x674240
	Read_General(ini);                   // 0x66D530
	LoadTypesFromINI(ini);               // 0x679A10
	Read_Difficulty(ini, &Difficulties[0], "Easy");      // 0x66D270; +0x1538; 0x818134
	Read_Difficulty(ini, &Difficulties[1], "Normal");    // +0x1588; 0x81BB60
	Read_Difficulty(ini, &Difficulties[2], "Difficult"); // +0x15D8; 0x83A0C4
	Read_CrateRules(ini);                // 0x66B900
	Read_CombatDamage(ini);              // 0x66BBB0
	Read_Radiation(ini);                 // 0x66CF70
	Read_ElevationModel(ini);            // 0x66D150
	Read_WallModel(ini);                 // 0x66D1F0
	Read_AudioVisual(ini);               // 0x6691E0
	Read_SpecialWeapons(ini);            // 0x668FB0
	TiberiumClass::Read_All(ini);        // 0x721D10
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 (Ares 0.4): the globals rulesmd.ini leaves, the
		// defaults of six keys in Ares 0.1 to 0.3.
		Library::Gamma4::Rules_Read(this, ini);
		// LIBRARY Gamma5 (Ares 0.5): the same for nine more keys, the
		// defaults in Ares 0.1 to 0.4.
		Library::Gamma5::Rules_Read(this, ini);
		// LIBRARY Gamma6 (Ares 0.6): 25 more, the defaults in Ares 0.1 to
		// 0.5.
		Library::Gamma6::Rules_Read(this, ini);
	}
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	bool const multiplayer = mode != static_cast<int>(GameMode::Campaign) && mode != static_cast<int>(GameMode::Skirmish);
	return Read_AdvancedCommandBar(ini, multiplayer); // 0x674650
}
