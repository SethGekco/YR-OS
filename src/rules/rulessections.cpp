// RulesClass: the [CrateRules], [Sides], [Movies], [CombatDamage], [AI] and [General] readers (wave 15a).

#include "rules/rulesclass.h"

#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "audio/vocclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "movie/movie.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/movies.h"
#include "side/sideclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <cstring>

// gamemd 0x66B900 RulesClass::Read_CrateRules(CCINIClass*)
bool RulesClass::Read_CrateRules(CCINIClass * ini)
{
	// The section name through the pointer at 0x7F0C80, read anew for each
	// call.
	static char const Section[] = "CrateRules";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	FreeMCV = ini->ReadBool(Section, "FreeMCV", FreeMCV); // +0x40
	char name[0x80];
	// An overlay is the type named so (made when there is none,
	// OverlayTypeClass::FindOrAllocate 0x5FEC70); an empty value leaves it.
	auto const overlay = [&](char const * key, OverlayTypeClass *& field) {
		if (ini->ReadString(Section, key, "", name, sizeof(name)) != 0) { // 0x889F64
			field = OverlayTypeClass::FindOrAllocate(name);
		}
	};
	overlay("WoodCrateImg", WoodCrateImg);   // +0xF8
	overlay("CrateImg", CrateImg);           // +0xFC
	overlay("WaterCrateImg", WaterCrateImg); // +0x100
	// A sound by name (VocClass::FindIndex, 0x7514D0); an empty value or
	// an unknown sound leaves it.
	if (ini->ReadString(Section, "HealCrateSound", "", name, sizeof(name)) != 0) {
		int const sound = VocClass::FindIndex(name);
		if (sound != -1) {
			HealCrateSound = sound; // +0x718
		}
	}
	CrateMinimum = ini->ReadInteger(Section, "CrateMinimum", CrateMinimum); // +0x1470
	CrateMaximum = ini->ReadInteger(Section, "CrateMaximum", CrateMaximum); // +0x1474
	CrateRadius = ini->ReadLeptons(Section, "CrateRadius", CrateRadius);    // +0x172C; 0x474620
	CrateRegen = ini->ReadDouble(Section, "CrateRegen", CrateRegen);        // +0x1678
	if (ini->ReadString(Section, "UnitCrateType", "", name, sizeof(name)) != 0) {
		UnitCrateType = UnitTypeClass::FindOrAllocate(name); // +0x1148; 0x7480D0
	}
	SoloCrateMoney = ini->ReadInteger(Section, "SoloCrateMoney", SoloCrateMoney); // +0x1140
	SilverCrate = ini->ReadPowerup(Section, "SilverCrate", SilverCrate); // +0x1464; 0x4759F0
	WoodCrate = ini->ReadPowerup(Section, "WoodCrate", WoodCrate);       // +0x1468
	WaterCrate = ini->ReadPowerup(Section, "WaterCrate", WaterCrate);    // +0x146C
	return true;
}

#include "runtime/gamenew.h"

// gamemd 0x672440 RulesClass::Read_Sides(CCINIClass*)
bool RulesClass::Read_Sides(CCINIClass * ini)
{
	static char const Section[] = "Sides";
	int const count = ini->GetKeyCount(Section); // 0x526960
	// The debug prints ("Processing sides", "Side %d: %s", "%s") go to the
	// empty function 0x4068E0 (ledger/library.tsv).
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(Section, i); // 0x526CC0
		int const index = SideClass::FindIndex(key);          // 0x6A46D0
		SideClass * side;
		if (index == -1) {
			side = GameNew<SideClass>(key); // 0xB4 bytes; 0x6A4550
		} else {
			side = SideClass::Array.Items[index]; // 0x8B4124
		}
		// A side that could not be made (no memory) is written through.
		if constexpr (Fixes::Enabled) {
			// FIX ReadSidesNoSide: the executable reads the new side's
			// house types through it unchecked (through null when the
			// allocation fails); this passes such a side over.
			if (side == nullptr) {
				continue;
			}
		}
		// The house types: the reader (0x4767C0) with a copy of the side's
		// list as its default (0x477B60), assigned back (0x478720, Count,
		// CapacityIncrement and the TypeList's word +0xB0 from the answer,
		// which the reader leaves unset: zero here).
		TypeList<int> const defaults(side->HouseTypes); // +0x98
		TypeList<int> list;
		side->HouseTypes = *ini->ReadHouseTypeList(&list, Section, key, defaults);
		for (int n = 0; n < side->HouseTypes.Count; ++n) { // +0xA8
			// The side's place in SideClass::Array, searched for each house
			// type (0x8B4130 the count); -1 when it is not there.
			int place = -1;
			for (int s = 0; s < SideClass::Array.Count; ++s) {
				if (SideClass::Array.Items[s] == side) {
					place = s;
					break;
				}
			}
			// HouseTypeClass::Array's items (0xA83C9C) read unchecked.
			HouseTypeClass::Array.Items[side->HouseTypes.Items[n]]->SideIndex = place; // +0xBC
		}
	}
	return count > 0;
}

// gamemd 0x674650 RulesClass::Read_AdvancedCommandBar(CCINIClass *, bool)
bool RulesClass::Read_AdvancedCommandBar(CCINIClass * ini, bool multiplayer)
{
	char const * const section = multiplayer ? "MultiplayerAdvancedCommandBar" : "AdvancedCommandBar"; // 0x7F0CEC, 0x7F0CE8
	if (ini->GetSection(section) == nullptr) { // 0x526810
		return false;
	}
	for (int index = 0; index < ShapeButtonClass::SlotCount; ++index) {
		ShapeButtonClass::SetSlot(index, -1); // 0x6CFD20; the word at 0x8427CC
	}
	char list[0x200];
	if (ini->ReadString(section, "ButtonList", "", list, sizeof(list)) != 0) { // 0x7F0CF0, 0x7F0CF4 (0x889F64); 0x528A10
		int slot = 0;
		for (char const * name = std::strtok(list, ","); name != nullptr; name = std::strtok(nullptr, ",")) { // 0x7C9CC2; 0x817F70
			int const index = ShapeButtonClass::FindIndex(name); // 0x6CFCC0
			if (index != -1) { // 0x8427CC
				ShapeButtonClass::SetSlot(index, slot);
			}
			++slot;
		}
		TabClass::SetCommandBarSlotCount(slot); // 0x6CFDB0
	}
	return true;
}

// gamemd 0x674550 RulesClass::Read_Movies(CCINIClass*)
bool RulesClass::Read_Movies(CCINIClass * ini)
{
	static char const Section[] = "Movies";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is "<none>" (0x817474); Movies::FindIndex answers -1
		// for it, so a key without a value adds a movie named "<none>"
		// (quirk kept).
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "<none>", name, sizeof(name)) == 0) { // 0x528A10
			continue;
		}
		if (Movies::FindIndex(name) != -1) { // 0x48DF30
			continue;
		}
		// _strdup (0x7D5408), then AddItem inline (0xABF390).
		std::size_t const size = std::strlen(name) + 1;
		char * const copy = static_cast<char *>(std::malloc(size));
		if (copy != nullptr) {
			std::memcpy(copy, name, size);
		}
		// The copy is kept when the list cannot grow (a leak), as in the
		// original.
		if (!MovieInfo::Array.AddItem(copy)) {
			if constexpr (Fixes::Enabled) {
				// FIX MovieNameLeak: the executable keeps the copy when the
				// list cannot grow (a leak); this frees it.
				std::free(copy);
			}
		}
	}
	return true;
}

#include "animtype/animtypeclass.h"
#include "mix/mixfileclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fpu.h"
#include "smudge/smudgetypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// A list of the types named in `value` (strtok 0x7C9CC2 over "," 0x817F70;
// an empty piece ends it, an unknown name, FindOrAllocate's null, is
// passed over), or the field itself when `found` is false; either way the
// copy is assigned back (VectorClass's assignment, then Count,
// CapacityIncrement and the TypeList's word +0x18, never set, zero
// here). The shape of each Scorches and SplashList read below.
template <typename T>
void ReadTypeList(bool found, char * value, DynamicVectorClass<T *> & field, T * (*find)(char const *))
{
	if (found) {
		DynamicVectorClass<T *> list(0, nullptr);
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			T * const type = find(token);
			if (type != nullptr) {
				list.AddItem(type);
			}
		}
		field = DynamicVectorClass<T *>(list);
	} else {
		field = DynamicVectorClass<T *>(field);
	}
}

} // namespace

// gamemd 0x66BBB0 RulesClass::Read_CombatDamage(CCINIClass*)
bool RulesClass::Read_CombatDamage(CCINIClass * ini)
{
	// The section name through the pointer at 0x7F0C84.
	static char const Section[] = "CombatDamage";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	auto const readInt = [&](char const * key, int & field) {
		field = ini->ReadInteger(Section, key, field); // 0x5276D0
	};
	auto const readBool = [&](char const * key, bool & field) {
		field = ini->ReadBool(Section, key, field); // 0x5295F0
	};
	// A float field: read as a double (0x5283D0) and stored with fstp
	// DWORD under the game's chopping.
	auto const readFloat = [&](char const * key, float & field) {
		field = FPU::Chop_To_Float(ini->ReadDouble(Section, key, field));
	};
	char name[0x80];
	// The value into the buffer (the empty string 0x889F64 by default);
	// whether there is one.
	auto const value = [&](char const * key) {
		return ini->ReadString(Section, key, "", name, sizeof(name)) != 0; // 0x528A10
	};
	auto const warhead = [&](char const * key, WarheadTypeClass *& field) {
		if (value(key)) {
			field = WarheadTypeClass::FindOrAllocate(name); // 0x75E3B0
		}
	};
	auto const anim = [&](char const * key, AnimTypeClass *& field) {
		if (value(key)) {
			field = AnimTypeClass::FindOrAllocate(name); // 0x428B80
		}
	};
	auto const particles = [&](char const * key, ParticleSystemTypeClass *& field) {
		if (value(key)) {
			field = ParticleSystemTypeClass::FindOrAllocate(name); // 0x644890
		}
	};
	// The integer lists: the reader (0x475D70) with a copy of the field
	// as its default (0x4779E0), assigned back (0x478720 and the counts).
	auto const intList = [&](char const * key, TypeList<int> & field) {
		TypeList<int> const defaults(field);
		TypeList<int> list;
		field = *ini->ReadIntegerList(&list, Section, key, defaults);
	};

	readInt("AmmoCrateDamage", AmmoCrateDamage);                 // +0xC
	readInt("IonCannonDamage", IonCannonDamage);                 // +0x490
	readInt("RailgunDamageRadius", RailgunDamageRadius);         // +0x494
	readInt("TiberiumExplosionDamage", TiberiumExplosionDamage); // +0x568
	readInt("TiberiumStrength", TiberiumStrength);               // +0x56C

	// The smudge lists: SmudgeTypeClass::FindOrAllocate (0x6B5910) and
	// the vector functions of the SmudgeTypeClass const * instantiation
	// (0x67AFF0, 0x67B100, 0x67C280, 0x67AF60, 0x67AE00).
	ReadTypeList(value("Scorches"), name, Scorches, &SmudgeTypeClass::FindOrAllocate);   // +0x7C4
	ReadTypeList(value("Scorches1"), name, Scorches1, &SmudgeTypeClass::FindOrAllocate); // +0x7E0
	ReadTypeList(value("Scorches2"), name, Scorches2, &SmudgeTypeClass::FindOrAllocate); // +0x7FC
	ReadTypeList(value("Scorches3"), name, Scorches3, &SmudgeTypeClass::FindOrAllocate); // +0x818
	ReadTypeList(value("Scorches4"), name, Scorches4, &SmudgeTypeClass::FindOrAllocate); // +0x834
	// The animations: AnimTypeClass::FindOrAllocate and the vector
	// functions of the AnimTypeClass const * instantiation (0x525250,
	// 0x5253B0, 0x5255F0, 0x5251C0, 0x525060).
	ReadTypeList(value("SplashList"), name, SplashList, &AnimTypeClass::FindOrAllocate); // +0xBC0

	warhead("FlameDamage", FlameDamage);             // +0xF84
	warhead("FlameDamage2", FlameDamage2);           // +0xF88
	warhead("C4Warhead", C4Warhead);                 // +0xFA8
	warhead("CrushWarhead", CrushWarhead);           // +0xFAC
	warhead("V3Warhead", V3Warhead);                 // +0xFB0
	warhead("DMislWarhead", DMislWarhead);           // +0xFB4
	warhead("V3EliteWarhead", V3EliteWarhead);       // +0xFB8
	warhead("DMislEliteWarhead", DMislEliteWarhead); // +0xFBC
	warhead("CMislWarhead", CMislWarhead);           // +0xFC0
	warhead("CMislEliteWarhead", CMislEliteWarhead); // +0xFC4
	warhead("IvanWarhead", IvanWarhead);             // +0xFC8
	readBool("CanDetonateTimeBomb", CanDetonateTimeBomb);   // +0xFD4
	readBool("CanDetonateDeathBomb", CanDetonateDeathBomb); // +0xFD5
	if (value("DeathWeapon")) {
		DeathWeapon = WeaponTypeClass::FindOrAllocate(name); // +0xFDC; 0x772FA0
	}
	readInt("IvanDamage", IvanDamage);         // +0xFCC
	readInt("IvanTimedDelay", IvanTimedDelay); // +0xFD0
	// The Ivan bomb's cursor and the chrono marker, loaded here
	// (MixFileClass::Retrieve, not as shapes; the names at 0x83B0F0 and
	// 0x83B0E0).
	BOMBCURS_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("BOMBCURS.SHP", false)); // +0xFE0; 0x5B40B0
	CHRONOSK_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("CHRONOSK.SHP", false)); // +0xFE4
	readInt("IvanIconFlickerRate", IvanIconFlickerRate); // +0xFD8
	readInt("IronCurtainDuration", IronCurtainDuration); // +0xFE8
	readInt("PsychicRevealRadius", PsychicRevealRadius); // +0xFEC
	readFloat("OccupyDamageMultiplier", OccupyDamageMultiplier);         // +0xF40
	readFloat("OccupyROFMultiplier", OccupyROFMultiplier);               // +0xF44
	readInt("OccupyWeaponRange", OccupyWeaponRange);                     // +0xF48
	readFloat("BunkerDamageMultiplier", BunkerDamageMultiplier);         // +0xF4C
	readFloat("BunkerROFMultiplier", BunkerROFMultiplier);               // +0xF50
	readInt("BunkerWeaponRangeBonus", BunkerWeaponRangeBonus);           // +0xF54
	readFloat("OpenToppedDamageMultiplier", OpenToppedDamageMultiplier); // +0xF58
	readInt("OpenToppedRangeBonus", OpenToppedRangeBonus);               // +0xF5C
	readInt("OpenToppedWarpDistance", OpenToppedWarpDistance);           // +0xF60
	intList("OverloadCount", OverloadCount);   // +0xEE8
	intList("OverloadDamage", OverloadDamage); // +0xF04
	intList("OverloadFrames", OverloadFrames); // +0xF20
	readInt("MindControlAttackLineFrames", MindControlAttackLineFrames); // +0x310
	anim("DrainAnimationType", DrainAnimationType);                      // +0x31C
	readInt("DrainMoneyFrameDelay", DrainMoneyFrameDelay);               // +0x314
	readInt("DrainMoneyAmount", DrainMoneyAmount);                       // +0x318
	readFloat("FallingDamageMultiplier", FallingDamageMultiplier);       // +0xF64
	readBool("CurrentStrengthDamage", CurrentStrengthDamage);            // +0xF68
	anim("ControlledAnimationType", ControlledAnimationType);            // +0x320
	anim("PermaControlledAnimationType", PermaControlledAnimationType);  // +0x324
	warhead("IonCannonWarhead", IonCannonWarhead);                       // +0xFF0
	particles("DefaultLargeGreySmokeSystem", DefaultLargeGreySmokeSystem);  // +0x1018
	particles("DefaultSmallGreySmokeSystem", DefaultSmallGreySmokeSystem);  // +0x101C
	particles("DefaultSparkSystem", DefaultSparkSystem);                    // +0x1020
	particles("DefaultLargeRedSmokeSystem", DefaultLargeRedSmokeSystem);    // +0x1024
	particles("DefaultSmallRedSmokeSystem", DefaultSmallRedSmokeSystem);    // +0x1028
	particles("DefaultDebrisSmokeSystem", DefaultDebrisSmokeSystem);        // +0x102C
	particles("DefaultFireStreamSystem", DefaultFireStreamSystem);          // +0x1030
	particles("DefaultTestParticleSystem", DefaultTestParticleSystem);      // +0x1034
	particles("DefaultRepairParticleSystem", DefaultRepairParticleSystem);  // +0x1038
	readBool("BerzerkAllowed", BerzerkAllowed);                          // +0x41
	TurboBoost = ini->ReadDouble(Section, "TurboBoost", TurboBoost);     // +0x1098, a double
	readInt("AtomDamage", AtomDamage);                                   // +0x1530
	BallisticScatter = ini->ReadLeptons(Section, "BallisticScatter", BallisticScatter); // +0x1734; 0x474620
	readInt("BridgeStrength", BridgeStrength);                           // +0x1740
	C4Delay = ini->ReadDouble(Section, "C4Delay", C4Delay);              // +0x1750
	Crush = ini->ReadLeptons(Section, "Crush", Crush);                   // +0x1728
	ExpSpread = ini->ReadDouble(Section, "ExpSpread", ExpSpread);        // +0x1428
	FireSupress = ini->ReadLeptons(Section, "FireSupress", FireSupress); // +0x1430
	HomingScatter = ini->ReadLeptons(Section, "HomingScatter", HomingScatter); // +0x1730
	readInt("MaxDamage", MaxDamage);                                     // +0x16C8
	readInt("MinDamage", MinDamage);                                     // +0x16C4
	readBool("TiberiumExplosive", TiberiumExplosive);                    // +0x17E5
	readBool("PlayerAutoCrush", PlayerAutoCrush);                        // +0x17EB
	readBool("PlayerReturnFire", PlayerReturnFire);                      // +0x17EC
	readBool("PlayerScatter", PlayerScatter);                            // +0x17ED
	readBool("TreeTargeting", TreeTargeting);                            // +0x17E9
	Incoming = ini->ReadPercent256(Section, "Incoming", Incoming);       // +0x16C0; 0x474810
	readInt("CollapseChance", CollapseChance);                           // +0x17CC
	return true;
}

// The members outside the vtable the executable holds for SmudgeTypeClass
// const * that the Scorches lists use: each body equals the reference
// instantiation's named in its line (objdump compared by hand, wave 15a:
// only the vtable addresses and jump targets differ).
// gamemd 0x67AE00 VectorClass<SmudgeTypeClass const *>::operator=(VectorClass<SmudgeTypeClass const *> const &) (as 0x478720)
template VectorClass<SmudgeTypeClass const *> & VectorClass<SmudgeTypeClass const *>::operator=(VectorClass<SmudgeTypeClass const *> const &);
// gamemd 0x67AFF0 DynamicVectorClass<SmudgeTypeClass const *>::DynamicVectorClass(int, SmudgeTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<SmudgeTypeClass const *>::DynamicVectorClass(int, SmudgeTypeClass const * *);
// gamemd 0x67C280 TypeList<SmudgeTypeClass const *>::TypeList(TypeList<SmudgeTypeClass const *> const &) (as 0x4779E0, under the TypeList vtable)
template DynamicVectorClass<SmudgeTypeClass const *>::DynamicVectorClass(DynamicVectorClass<SmudgeTypeClass const *> const &);
// gamemd 0x67B100 DynamicVectorClass<SmudgeTypeClass const *>::AddItem(SmudgeTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<SmudgeTypeClass const *>::AddItem(SmudgeTypeClass const * const &);
// The int ones [AI] and [General] use (wave 15a; bodies compared by hand
// with the references named). 0x67A570's class is not told by its body
// (no vtable store), only by its one caller's int list. The TypeList's
// word at +0x18 is not modelled: its copy leaves it unset, its assignment
// copies it.
// gamemd 0x67A570 DynamicVectorClass<int>::operator=(DynamicVectorClass<int> const &) (as 0x524F20) (?)
// gamemd 0x67A090 TypeList<int>::operator=(TypeList<int> const &) (as 0x67A110)
template DynamicVectorClass<int> & DynamicVectorClass<int>::operator=(DynamicVectorClass<int> const &);
// gamemd 0x4777B0 TypeList<int>::TypeList(TypeList<int> const &) (as 0x4779E0)
template DynamicVectorClass<int>::DynamicVectorClass(DynamicVectorClass<int> const &);
// gamemd 0x679F70 VectorClass<int>::~VectorClass() (complete object)
template VectorClass<int>::~VectorClass();

#include "buildingtype/buildingtypeclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "terraintype/terraintypeclass.h"

namespace {

// gamemd 0x67B550 ReadTypeList<BuildingTypeClass>(INIClass &, char const *, char const *, TypeList<BuildingTypeClass const *> const &) (?)
// gamemd 0x67B720 ReadTypeList<UnitTypeClass>(INIClass &, char const *, char const *, TypeList<UnitTypeClass const *> const &) (?)
// gamemd 0x67B8F0 ReadTypeList<AircraftTypeClass>(INIClass &, char const *, char const *, TypeList<AircraftTypeClass const *> const &) (?)
// gamemd 0x67BB10 ReadTypeList<InfantryTypeClass>(INIClass &, char const *, char const *, TypeList<InfantryTypeClass const *> const &) (?)
// gamemd 0x67BDD0 ReadTypeList<TerrainTypeClass>(INIClass &, char const *, char const *, TypeList<TerrainTypeClass const *> const &) (?)
//
// The types `key` names (one template, five instantiations; a __fastcall
// with the answer's storage in ECX and the INI in EDX): with a value (127
// characters at most), a list of the types named (strtok over ","; an
// empty piece ends it; a name that makes no type, T::FindOrAllocate's
// null, is passed over; growth 10, AddItem in line) copied into the
// answer (VectorClass's assignment, then Count and CapacityIncrement);
// without one, a copy of `defaults` the same way. Named by behavior. The
// answer's TypeList word at +0x18, which the executable leaves unset, is
// zero here.
template<class T>
TypeList<T *> ReadTypeListFrom(INIClass & ini, char const * section, char const * key,
	TypeList<T *> const & defaults)
{
	char value[0x80];
	TypeList<T *> result;
	if (ini.ReadString(section, key, "", value, sizeof(value)) == 0) { // 0x889F64; 0x528A10
		result = defaults;
		return result;
	}
	DynamicVectorClass<T *> list(0, nullptr); // VectorClass(0, null), growth 10
	for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
		T * const type = T::FindOrAllocate(token);
		if (type != nullptr) {
			list.AddItem(type);
		}
	}
	result = list;
	return result;
}

// gamemd 0x67B500 ReadType<WarheadTypeClass>(INIClass &, char const *, char const *, WarheadTypeClass *) (?)
// gamemd 0x67BAC0 ReadType<InfantryTypeClass>(INIClass &, char const *, char const *, InfantryTypeClass *) (?)
// gamemd 0x67BCE0 ReadType<BuildingTypeClass>(INIClass &, char const *, char const *, BuildingTypeClass *) (?)
// gamemd 0x67BD30 ReadType<AircraftTypeClass>(INIClass &, char const *, char const *, AircraftTypeClass *) (?)
// gamemd 0x67BD80 ReadType<TerrainTypeClass>(INIClass &, char const *, char const *, TerrainTypeClass *) (?)
//
// The type `key` names (one template, five instantiations; a __fastcall
// with the INI in ECX and the section in EDX): with a value (127
// characters at most), T::FindOrAllocate's answer (null for "<none>");
// `defaultValue` without one. Named by behavior.
template<class T>
T * ReadType(INIClass & ini, char const * section, char const * key, T * defaultValue)
{
	char value[0x80];
	if (ini.ReadString(section, key, "", value, sizeof(value)) != 0) { // 0x889F64; 0x528A10
		return T::FindOrAllocate(value);
	}
	return defaultValue;
}

} // namespace

// gamemd 0x672AE0 RulesClass::Read_AI(CCINIClass*)
bool RulesClass::Read_AI(CCINIClass * ini)
{
	// The section name "AI" (0x839DA4; the gates read it through the
	// pointer at 0x7F0CD4).
	static char const Section[] = "AI";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	char name[0x80];
	// A building list: rebuilt from a value or copied from itself
	// (BuildingTypeClass::FindOrAllocate, 0x4653C0, and the vector
	// functions of the BuildingTypeClass const * instantiation: the
	// constructors 0x5AC900 (the first four lists) or 0x5AC400, AddItem
	// 0x5AD7D0, the copy 0x5AD660, the assignment 0x67B180 (BuildConst)
	// or 0x5AC430, the temporaries emptied by 0x50EA00).
	auto const buildings = [&](char const * key, DynamicVectorClass<BuildingTypeClass *> & field) {
		bool const found = ini->ReadString(Section, key, "", name, sizeof(name)) != 0; // 0x528A10
		ReadTypeList(found, name, field, &BuildingTypeClass::FindOrAllocate);
	};
	auto const readInt = [&](char const * key, int & field) {
		field = ini->ReadInteger(Section, key, field); // 0x5276D0
	};
	auto const readDouble = [&](char const * key, double & field) {
		field = ini->ReadDouble(Section, key, field); // 0x5283D0, kept as a double
	};

	buildings("BuildConst", BuildConst);                 // +0x8AC
	buildings("BuildPower", BuildPower);                 // +0x8C8
	buildings("BuildRefinery", BuildRefinery);           // +0x8E4
	buildings("BuildBarracks", BuildBarracks);           // +0x900
	buildings("BuildTech", BuildTech);                   // +0x91C
	buildings("BuildWeapons", BuildWeapons);             // +0x938
	buildings("AlliedBaseDefenses", AlliedBaseDefenses); // +0x954
	buildings("SovietBaseDefenses", SovietBaseDefenses); // +0x970
	buildings("ThirdBaseDefenses", ThirdBaseDefenses);   // +0x98C
	{
		// The integer-list reader (0x475D70) with a copy of the list as
		// its default (0x4779E0), assigned back (0x67A570).
		TypeList<int> const defaults(AIForcePredictionFudge); // +0x9A8
		TypeList<int> list;
		AIForcePredictionFudge = *ini->ReadIntegerList(&list, Section, "AIForcePredictionFudge", defaults);
	}
	buildings("BuildDefense", BuildDefense);   // +0x9C4
	buildings("BuildPDefense", BuildPDefense); // +0x9E0
	buildings("BuildAA", BuildAA);             // +0x9FC
	buildings("BuildHelipad", BuildHelipad);   // +0xA18
	buildings("BuildRadar", BuildRadar);       // +0xA34
	buildings("ConcreteWalls", ConcreteWalls); // +0xA50
	// The rest through the list reader 0x67B550, assigned with 0x5AC430
	// (NSGates) or the TypeList's assignment 0x67A110.
	NSGates = ReadTypeListFrom(*ini, Section, "NSGates", NSGates);                                // +0xA6C
	EWGates = ReadTypeListFrom(*ini, Section, "EWGates", EWGates);                                // +0xA88
	BuildNavalYard = ReadTypeListFrom(*ini, Section, "BuildNavalYard", BuildNavalYard);           // +0xAA4
	BuildDummy = ReadTypeListFrom(*ini, Section, "BuildDummy", BuildDummy);                       // +0xAC0
	NeutralTechBuildings = ReadTypeListFrom(*ini, Section, "NeutralTechBuildings", NeutralTechBuildings); // +0xADC

	readDouble("AttackInterval", AttackInterval);       // +0x10A0
	readDouble("AttackDelay", AttackDelay);             // +0x10A8
	readDouble("PatrolScan", PatrolScan);               // +0x1150
	readInt("CreditReserve", CreditReserve);            // +0x1758
	readDouble("PathDelay", PathDelay);                 // +0x1760
	readInt("BlockagePathDelay", BlockagePathDelay);    // +0x1768
	readDouble("AutocreateTime", AutocreateTime);       // +0x1510
	readInt("InfantryReserve", InfantryReserve);        // +0x1138
	readInt("InfantryBaseMult", InfantryBaseMult);      // +0x113C
	readInt("PowerSurplus", PowerSurplus);              // +0x1134
	readInt("BaseSizeAdd", BaseSizeAdd);                // +0x1130
	readDouble("RefineryRatio", RefineryRatio);         // +0x1128
	readInt("RefineryLimit", RefineryLimit);            // +0x1124
	readDouble("BarracksRatio", BarracksRatio);         // +0x1118
	readInt("BarracksLimit", BarracksLimit);            // +0x1120
	readDouble("WarRatio", WarRatio);                   // +0x1108
	readInt("WarLimit", WarLimit);                      // +0x1110
	readDouble("DefenseRatio", DefenseRatio);           // +0x10F8
	readInt("DefenseLimit", DefenseLimit);              // +0x1100
	readDouble("AARatio", AARatio);                     // +0x10E8
	readInt("AALimit", AALimit);                        // +0x10F0
	readDouble("TeslaRatio", TeslaRatio);               // +0x10D8
	readInt("TeslaLimit", TeslaLimit);                  // +0x10E0
	readDouble("HelipadRatio", HelipadRatio);           // +0x10C8
	readInt("HelipadLimit", HelipadLimit);              // +0x10D0
	readDouble("AirstripRatio", AirstripRatio);         // +0x10B8
	readInt("AirstripLimit", AirstripLimit);            // +0x10C0
	CompEasyBonus = ini->ReadBool(Section, "CompEasyBonus", CompEasyBonus); // +0x17E3; 0x5295F0
	Paranoid = ini->ReadBool(Section, "Paranoid", Paranoid);                // +0x17E0
	readDouble("PowerEmergency", PowerEmergency);       // +0x10B0
	readInt("AIBaseSpacing", AIBaseSpacing);            // +0x1460
	readDouble("GDIWallDefense", GDIWallDefense);                       // +0xAF8
	readDouble("GDIWallDefenseCoefficient", GDIWallDefenseCoefficient); // +0xB00
	readDouble("NodBaseDefenseCoefficient", NodBaseDefenseCoefficient); // +0xB08
	readDouble("GDIBaseDefenseCoefficient", GDIBaseDefenseCoefficient); // +0xB10
	readInt("MaximumBaseDefenseValue", MaximumBaseDefenseValue);         // +0xB1C
	readInt("ComputerBaseDefenseResponse", ComputerBaseDefenseResponse); // +0xB18
	return true;
}

// gamemd 0x6726D0 RulesClass::Read_TerrainTypes(CCINIClass*)
bool RulesClass::Read_TerrainTypes(CCINIClass * ini)
{
	static char const Section[] = "TerrainTypes"; // 0x839DCC
	int const count = ini->GetKeyCount(Section);  // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[32];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			TerrainTypeClass::FindOrAllocate(name); // 0x71E2A0
		}
	}
	return count > 0;
}

#include "voxelanim/voxelanimtypeclass.h"

namespace {

// gamemd 0x67A8A0 TypeList<InfantryTypeClass const *>::Count() const (?)
// gamemd 0x67A7C0 TypeList<UnitTypeClass const *>::Count() const (?)
// gamemd 0x67A730 TypeList<BuildingTypeClass const *>::Count() const (?)
//
// A list's Count (one template, three instantiations, each `mov eax,
// [ecx+10h]; ret`). Named by behavior.
template<class T>
int CountOf(DynamicVectorClass<T> const & list)
{
	return list.Count; // +0x10
}

} // namespace

// gamemd 0x66D530 RulesClass::Read_General(CCINIClass*)
bool RulesClass::Read_General(CCINIClass * ini)
{
	// The section name through the pointer at 0x7F0C9C.
	static char const Section[] = "General";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	auto const readInt = [&](char const * key, int & field) {
		field = ini->ReadInteger(Section, key, field); // 0x5276D0
	};
	auto const readBool = [&](char const * key, bool & field) {
		field = ini->ReadBool(Section, key, field); // 0x5295F0
	};
	auto const readDouble = [&](char const * key, double & field) {
		field = ini->ReadDouble(Section, key, field); // 0x5283D0, kept as a double
	};
	// A float field: read as a double and stored with fstp DWORD under the
	// game's chopping.
	auto const readFloat = [&](char const * key, float & field) {
		field = FPU::Chop_To_Float(ini->ReadDouble(Section, key, field));
	};
	char name[0x80];
	// The value into the buffer (the empty string 0x889F64 by default);
	// whether there is one.
	auto const value = [&](char const * key) {
		return ini->ReadString(Section, key, "", name, sizeof(name)) != 0; // 0x528A10
	};
	// A list of types: rebuilt from a value or copied from itself (the
	// vector functions of the type's const * instantiation: for animations
	// 0x525250, 0x5253B0, 0x5255F0, 0x525060; for voxel animations 0x67AC70,
	// 0x67AD80, 0x67C1F0, 0x67AA80; for units 0x513190, 0x5132F0, 0x513740,
	// 0x512FA0; for buildings 0x5AC900, 0x5AD7D0, 0x5AD660, 0x67B180).
	auto const typeList = [&](char const * key, auto & field, auto find) {
		ReadTypeList(value(key), name, field, find);
	};
	// One type: the one a value names (null for "<none>"), the field kept
	// without one.
	auto const anim = [&](char const * key, AnimTypeClass *& field) {
		if (value(key)) {
			field = AnimTypeClass::FindOrAllocate(name); // 0x428B80
		}
	};
	auto const warhead = [&](char const * key, WarheadTypeClass *& field) {
		if (value(key)) {
			field = WarheadTypeClass::FindOrAllocate(name); // 0x75E3B0
		}
	};
	auto const particles = [&](char const * key, ParticleSystemTypeClass *& field) {
		if (value(key)) {
			field = ParticleSystemTypeClass::FindOrAllocate(name); // 0x644890
		}
	};
	auto const unit = [&](char const * key, UnitTypeClass *& field) {
		if (value(key)) {
			field = UnitTypeClass::FindOrAllocate(name); // 0x7480D0
		}
	};
	auto const building = [&](char const * key, BuildingTypeClass *& field) {
		if (value(key)) {
			field = BuildingTypeClass::FindOrAllocate(name); // 0x4653C0
		}
	};
	auto const voxel = [&](char const * key, VoxelAnimTypeClass *& field) {
		if (value(key)) {
			field = VoxelAnimTypeClass::FindOrAllocate(name); // 0x74B960
		}
	};
	auto const weapon = [&](char const * key, WeaponTypeClass *& field) {
		if (value(key)) {
			field = WeaponTypeClass::FindOrAllocate(name); // 0x772FA0
		}
	};
	// A prerequisite list: the reader (0x4770E0) with a copy of the field
	// (0x477B60) as its default, assigned back (0x478720 and the counts).
	auto const prerequisites = [&](char const * key, TypeList<int> & field) {
		TypeList<int> list;
		field = *INIClass::GetPrerequisites(&list, ini, Section, key, TypeList<int>(field));
	};
	// The integer lists: the reader (0x475D70) with a copy of the field as
	// its default (0x4777B0), assigned back (0x67A090), the copy freed
	// (0x679F70).
	auto const intList = [&](char const * key, TypeList<int> & field) {
		TypeList<int> const defaults(field);
		TypeList<int> list;
		field = *ini->ReadIntegerList(&list, Section, key, defaults);
	};

	typeList("DamageFireTypes", DamageFireTypes, &AnimTypeClass::FindOrAllocate); // +0x2A0
	anim("OreTwinkle", OreTwinkle); // +0x1870
	anim("BarrelExplode", BarrelExplode); // +0x54
	typeList("BarrelDebris", BarrelDebris, &VoxelAnimTypeClass::FindOrAllocate); // +0x58
	particles("BarrelParticle", BarrelParticle); // +0x74
	anim("NukeTakeOff", NukeTakeOff); // +0x98
	anim("Wake", Wake); // +0x94
	typeList("DropPod", DropPod, &AnimTypeClass::FindOrAllocate); // +0x104
	typeList("DeadBodies", DeadBodies, &AnimTypeClass::FindOrAllocate); // +0x120
	typeList("MetallicDebris", MetallicDebris, &AnimTypeClass::FindOrAllocate); // +0x13C
	typeList("BridgeExplosions", BridgeExplosions, &AnimTypeClass::FindOrAllocate); // +0x158
	anim("IonBlast", IonBlast); // +0x298
	anim("IonBeam", IonBeam); // +0x29C
	typeList("WeatherConClouds", WeatherConClouds, &AnimTypeClass::FindOrAllocate); // +0x2BC
	typeList("WeatherConBolts", WeatherConBolts, &AnimTypeClass::FindOrAllocate); // +0x2D8
	anim("WeatherConBoltExplosion", WeatherConBoltExplosion); // +0x2F4
	warhead("DominatorWarhead", DominatorWarhead); // +0x2F8
	anim("DominatorFirstAnim", DominatorFirstAnim); // +0x2FC
	anim("DominatorSecondAnim", DominatorSecondAnim); // +0x300
	readInt("DominatorFireAtPercentage", DominatorFireAtPercentage); // +0x304
	readInt("DominatorCaptureRange", DominatorCaptureRange); // +0x308
	readInt("DominatorDamage", DominatorDamage); // +0x30C
	anim("ChronoPlacement", ChronoPlacement); // +0x330
	anim("ChronoBeam", ChronoBeam); // +0x334
	anim("ChronoBlast", ChronoBlast); // +0x328
	anim("ChronoBlastDest", ChronoBlastDest); // +0x32C
	anim("WarpIn", WarpIn); // +0x338
	anim("WarpOut", WarpOut); // +0x33C
	anim("WarpAway", WarpAway); // +0x340
	anim("IronCurtainInvokeAnim", IronCurtainInvokeAnim); // +0x348
	anim("ForceShieldInvokeAnim", ForceShieldInvokeAnim); // +0x34C
	anim("WeaponNullifyAnim", WeaponNullifyAnim); // +0x350
	anim("ChronoSparkle1", ChronoSparkle1); // +0x344
	anim("InfantryExplode", InfantryExplode); // +0x9C
	anim("FlamingInfantry", FlamingInfantry); // +0xA0
	anim("InfantryHeadPop", InfantryHeadPop); // +0xA4
	anim("InfantryNuked", InfantryNuked); // +0xA8
	anim("InfantryVirus", InfantryVirus); // +0xAC
	anim("InfantryBrute", InfantryBrute); // +0xB0
	anim("InfantryMutate", InfantryMutate); // +0xB4
	anim("Behind", Behind); // +0xB8
	anim("MoveFlash", MoveFlash); // +0xBB4
	anim("Parachute", Parachute); // +0xBBC
	anim("BombParachute", BombParachute); // +0xBB8
	anim("DropZoneAnim", DropZoneAnim); // +0x147C
	anim("EMPulseSparkles", EMPulseSparkles); // +0x17F4
	unit("LargeVisceroid", LargeVisceroid); // +0x10
	unit("SmallVisceroid", SmallVisceroid); // +0x14
	readDouble("TiberiumHeal", TiberiumHeal); // +0x28
	readInt("SelfHealInfantryFrames", SelfHealInfantryFrames); // +0x30
	readInt("SelfHealInfantryAmount", SelfHealInfantryAmount); // +0x34
	readInt("SelfHealUnitFrames", SelfHealUnitFrames); // +0x38
	readInt("SelfHealUnitAmount", SelfHealUnitAmount); // +0x3C
	prerequisites("PrerequisitePower", PrerequisitePower); // +0x358
	prerequisites("PrerequisiteFactory", PrerequisiteFactory); // +0x374
	prerequisites("PrerequisiteBarracks", PrerequisiteBarracks); // +0x390
	prerequisites("PrerequisiteRadar", PrerequisiteRadar); // +0x3AC
	prerequisites("PrerequisiteTech", PrerequisiteTech); // +0x3C8
	prerequisites("PrerequisiteProc", PrerequisiteProc); // +0x3E4
	readDouble("ZoomInFactor", ZoomInFactor); // +0x550
	readBool("RevealByHeight", RevealByHeight); // +0x17EE
	readBool("AllowShroudedSubteranneanMoves", AllowShroudedSubteranneanMoves); // +0x17EF
	readInt("AircraftFogReveal", AircraftFogReveal); // +0xF4
	readFloat("MinLowPowerProductionSpeed", MinLowPowerProductionSpeed); // +0x570
	readFloat("MaxLowPowerProductionSpeed", MaxLowPowerProductionSpeed); // +0x574
	readFloat("LowPowerPenaltyModifier", LowPowerPenaltyModifier); // +0x578
	readFloat("MultipleFactory", MultipleFactory); // +0x57C
	readInt("MaximumCheerRate", MaximumCheerRate); // +0x580
	readDouble("TreeFlammability", TreeFlammability); // +0x588
	readDouble("MissileROTVar", MissileROTVar); // +0x598
	readInt("MissileSafetyAltitude", MissileSafetyAltitude); // +0x5A0
	readDouble("MissileSpeedVar", MissileSpeedVar); // +0x590
	weapon("DropPodWeapon", DropPodWeapon); // +0x5A4
	readInt("DropPodHeight", DropPodHeight); // +0x5A8
	readInt("DropPodSpeed", DropPodSpeed); // +0x5AC
	readDouble("DropPodAngle", DropPodAngle); // +0x5B0
	// Kept within pi/8 .. 3 pi/8 (the doubles 0x7ED8A0 and 0x7F0DC0): from
	// 3 pi/8 up it is 3 pi/8; then up to pi/8, or NaN, it is pi/8.
	if (DropPodAngle >= 1.1780972450961724) {
		DropPodAngle = 1.1780972450961724;
	}
	if (!(DropPodAngle > 0.39269908169872414)) {
		DropPodAngle = 0.39269908169872414;
	}
	readDouble("CrewEscape", CrewEscape); // +0x5C0
	readDouble("TunnelSpeed", TunnelSpeed); // +0x20
	readDouble("HoverDampen", HoverDampen); // +0x5F0
	readDouble("HoverBob", HoverBob); // +0x5D0
	readInt("HoverHeight", HoverHeight); // +0x5CC
	readDouble("HoverBoost", HoverBoost); // +0x5D8
	readDouble("HoverAcceleration", HoverAcceleration); // +0x5E0
	readDouble("HoverBrake", HoverBrake); // +0x5E8
	readDouble("VeteranRatio", VeteranRatio); // +0x668
	readDouble("VeteranCombat", VeteranCombat); // +0x670
	readDouble("VeteranSpeed", VeteranSpeed); // +0x678
	readDouble("VeteranSight", VeteranSight); // +0x680
	readDouble("VeteranArmor", VeteranArmor); // +0x688
	readDouble("VeteranROF", VeteranROF); // +0x690
	readDouble("VeteranCap", VeteranCap); // +0x698
	typeList("ExplosiveVoxelDebris", ExplosiveVoxelDebris, &VoxelAnimTypeClass::FindOrAllocate); // +0x600
	readInt("BridgeVoxelMax", BridgeVoxelMax); // +0x624
	voxel("TireVoxelDebris", TireVoxelDebris); // +0x61C
	voxel("ScrapVoxelDebris", ScrapVoxelDebris); // +0x620
	readInt("CloakingStages", CloakingStages); // +0x628
	readDouble("ShipSinkingWeight", ShipSinkingWeight); // +0x630
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		readDouble("IceCrackingWeight", IceCrackingWeight); // +0x638
		readDouble("IceBreakingWeight", IceBreakingWeight); // +0x640
	}
	// A signed char read as an integer (its default sign-extended), the
	// low byte kept.
	CliffBackImpassability = static_cast<signed char>(ini->ReadInteger(Section, "CliffBackImpassability", CliffBackImpassability)); // +0x664
	readDouble("PlacementDelay", PlacementDelay); // +0x5F8
	readDouble("TrackedUphill", TrackedUphill); // +0x768
	readDouble("TrackedDownhill", TrackedDownhill); // +0x770
	readDouble("WheeledUphill", WheeledUphill); // +0x778
	readDouble("WheeledDownhill", WheeledDownhill); // +0x780
	readInt("WindDirection", WindDirection); // +0x7AC
	CameraRange = ini->ReadLeptons(Section, "CameraRange", CameraRange); // +0x7B0
	readInt("FlightLevel", FlightLevel); // +0x7B4
	readInt("ParachuteMaxFallRate", ParachuteMaxFallRate); // +0x7B8
	readInt("NoParachuteMaxFallRate", NoParachuteMaxFallRate); // +0x7BC
	typeList("RepairBay", RepairBay, &BuildingTypeClass::FindOrAllocate); // +0x850
	building("GDIGateOne", GDIGateOne); // +0x86C
	building("GDIGateTwo", GDIGateTwo); // +0x870
	building("NodGateOne", NodGateOne); // +0x874
	building("NodGateTwo", NodGateTwo); // +0x878
	building("WallTower", WallTower); // +0x87C
	typeList("Shipyard", Shipyard, &BuildingTypeClass::FindOrAllocate); // +0x880
	building("GDIPowerPlant", GDIPowerPlant); // +0x89C
	building("NodRegularPower", NodRegularPower); // +0x8A0
	building("NodAdvancedPower", NodAdvancedPower); // +0x8A4
	building("ThirdPowerPlant", ThirdPowerPlant); // +0x8A8
	unit("PrerequisiteProcAlternate", PrerequisiteProcAlternate); // +0x400
	typeList("BaseUnit", BaseUnit, &UnitTypeClass::FindOrAllocate); // +0xB20
	typeList("HarvesterUnit", HarvesterUnit, &UnitTypeClass::FindOrAllocate); // +0xB3C
	PadAircraft = ReadTypeListFrom(*ini, Section, "PadAircraft", PadAircraft); // +0xB58
	Paratrooper = ReadType(*ini, Section, "Paratrooper", Paratrooper); // +0xBE4
	SecretInfantry = ReadTypeListFrom(*ini, Section, "SecretInfantry", SecretInfantry); // +0xD00
	SecretUnits = ReadTypeListFrom(*ini, Section, "SecretUnits", SecretUnits); // +0xD1C
	SecretBuildings = ReadTypeListFrom(*ini, Section, "SecretBuildings", SecretBuildings); // +0xD38
	// The number of secret types: the three lists' counts (0x67A8A0,
	// 0x67A7C0, 0x67A730).
	SecretSum = CountOf(SecretInfantry) + CountOf(SecretUnits) + CountOf(SecretBuildings); // +0xD54
	readInt("ChronoDelay", ChronoDelay); // +0xBEC
	readInt("ChronoReinfDelay", ChronoReinfDelay); // +0xBF0
	readInt("ChronoDistanceFactor", ChronoDistanceFactor); // +0xBF4
	readBool("ChronoTrigger", ChronoTrigger); // +0xBF8
	readInt("ChronoMinimumDelay", ChronoMinimumDelay); // +0xBFC
	readInt("ChronoRangeMinimum", ChronoRangeMinimum); // +0xC00
	AlliedDisguise = ReadType(*ini, Section, "AlliedDisguise", AlliedDisguise); // +0xD58
	SovietDisguise = ReadType(*ini, Section, "SovietDisguise", SovietDisguise); // +0xD5C
	ThirdDisguise = ReadType(*ini, Section, "ThirdDisguise", ThirdDisguise); // +0xD60
	readInt("SpyPowerBlackout", SpyPowerBlackout); // +0xD64
	readFloat("SpyMoneyStealPercent", SpyMoneyStealPercent); // +0xD68
	readBool("AttackCursorOnDisguise", AttackCursorOnDisguise); // +0xD6C
	readFloat("PurifierBonus", PurifierBonus); // +0xF3C
	Engineer = ReadType(*ini, Section, "Engineer", Engineer); // +0xF70
	Technician = ReadType(*ini, Section, "Technician", Technician); // +0xF6C
	Pilot = ReadType(*ini, Section, "Pilot", Pilot); // +0xF74
	AlliedCrew = ReadType(*ini, Section, "AlliedCrew", AlliedCrew); // +0xF78
	SovietCrew = ReadType(*ini, Section, "SovietCrew", SovietCrew); // +0xF7C
	ThirdCrew = ReadType(*ini, Section, "ThirdCrew", ThirdCrew); // +0xF80
	readBool("CurleyShuffle", CurleyShuffle); // +0x17E1
	readBool("FineDiffControl", FineDiffControl); // +0x17E4
	intList("TeamDelays", TeamDelays); // +0x1158
	intList("AIHateDelays", AIHateDelays); // +0x1174
	readInt("AIAlternateProductionCreditCutoff", AIAlternateProductionCreditCutoff); // +0x1300
	readDouble("AIUseTurbineUpgradeProbability", AIUseTurbineUpgradeProbability); // +0x13E8
	readBool("NodAIBuildsWalls", NodAIBuildsWalls); // +0x17F1
	readBool("AIBuildsWalls", AIBuildsWalls); // +0x17F2
	intList("FillEarliestTeamProbability", FillEarliestTeamProbability); // +0x13F0
	intList("MinimumAIDefensiveTeams", MinimumAIDefensiveTeams); // +0x1390
	intList("MaximumAIDefensiveTeams", MaximumAIDefensiveTeams); // +0x13AC
	intList("TotalAITeamCap", TotalAITeamCap); // +0x13C8
	readBool("UseMinDefenseRule", UseMinDefenseRule); // +0x17F3
	readInt("DissolveUnfilledTeamDelay", DissolveUnfilledTeamDelay); // +0x1190
	readInt("AISafeDistance", AISafeDistance); // +0xD74
	readFloat("AIMinorSuperReadyPercent", AIMinorSuperReadyPercent); // +0xD70
	readInt("HarvesterTooFarDistance", HarvesterTooFarDistance); // +0xD78
	readInt("ChronoHarvTooFarDistance", ChronoHarvTooFarDistance); // +0xD7C
	intList("AlliedBaseDefenseCounts", AlliedBaseDefenseCounts); // +0xD80
	intList("SovietBaseDefenseCounts", SovietBaseDefenseCounts); // +0xD9C
	intList("ThirdBaseDefenseCounts", ThirdBaseDefenseCounts); // +0xDB8
	intList("AIPickWallDefensePercent", AIPickWallDefensePercent); // +0xDD4
	readInt("AIRestrictReplaceTime", AIRestrictReplaceTime); // +0xDF0
	readInt("ThreatPerOccupant", ThreatPerOccupant); // +0xDF4
	readInt("ApproachTargetResetMultiplier", ApproachTargetResetMultiplier); // +0xDF8
	readInt("CampaignMoneyDeltaEasy", CampaignMoneyDeltaEasy); // +0xDFC
	readInt("CampaignMoneyDeltaHard", CampaignMoneyDeltaHard); // +0xE00
	readInt("GuardAreaTargetingDelay", GuardAreaTargetingDelay); // +0xE04
	readInt("NormalTargetingDelay", NormalTargetingDelay); // +0xE08
	readInt("AINavalYardAdjacency", AINavalYardAdjacency); // +0xE0C
	intList("DisabledDisguiseDetectionPercent", DisabledDisguiseDetectionPercent); // +0xE10
	intList("AIAutoDeployFrameDelay", AIAutoDeployFrameDelay); // +0xE2C
	readInt("MaximumBuildingPlacementFailures", MaximumBuildingPlacementFailures); // +0xE48
	TiberiumShortScan = ini->ReadLeptons(Section, "TiberiumShortScan", TiberiumShortScan); // +0x1778
	TiberiumLongScan = ini->ReadLeptons(Section, "TiberiumLongScan", TiberiumLongScan); // +0x177C
	SlaveMinerShortScan = ini->ReadLeptons(Section, "SlaveMinerShortScan", SlaveMinerShortScan); // +0x1780
	SlaveMinerSlaveScan = ini->ReadLeptons(Section, "SlaveMinerSlaveScan", SlaveMinerSlaveScan); // +0x1784
	SlaveMinerLongScan = ini->ReadLeptons(Section, "SlaveMinerLongScan", SlaveMinerLongScan); // +0x1788
	SlaveMinerScanCorrection = ini->ReadLeptons(Section, "SlaveMinerScanCorrection", SlaveMinerScanCorrection); // +0x178C
	readInt("SlaveMinerKickFrameDelay", SlaveMinerKickFrameDelay); // +0x1790
	intList("AISuperDefenseProbability", AISuperDefenseProbability); // +0xEC4
	readInt("AISuperDefenseFrames", AISuperDefenseFrames); // +0xEE0
	AISuperDefenseDistance = ini->ReadLeptons(Section, "AISuperDefenseDistance", AISuperDefenseDistance); // +0xEE4
	intList("AICaptureNormal", AICaptureNormal); // +0xE4C
	intList("AICaptureWounded", AICaptureWounded); // +0xE68
	intList("AICaptureLowPower", AICaptureLowPower); // +0xE84
	intList("AICaptureLowMoney", AICaptureLowMoney); // +0xEA0
	readInt("AICaptureLowMoneyMark", AICaptureLowMoneyMark); // +0xEBC
	readFloat("AICaptureWoundedMark", AICaptureWoundedMark); // +0xEC0
	intList("MultiplayerAICM", MultiplayerAICM); // +0x1304
	intList("AIVirtualPurifiers", AIVirtualPurifiers); // +0x1320
	intList("AISlaveMinerNumber", AISlaveMinerNumber); // +0x133C
	intList("HarvestersPerRefinery", HarvestersPerRefinery); // +0x1358
	intList("AIExtraRefineries", AIExtraRefineries); // +0x1374
	AmerParaDropInf = ReadTypeListFrom(*ini, Section, "AmerParaDropInf", AmerParaDropInf); // +0xC04
	intList("AmerParaDropNum", AmerParaDropNum); // +0xC20
	AllyParaDropInf = ReadTypeListFrom(*ini, Section, "AllyParaDropInf", AllyParaDropInf); // +0xC3C
	intList("AllyParaDropNum", AllyParaDropNum); // +0xC58
	SovParaDropInf = ReadTypeListFrom(*ini, Section, "SovParaDropInf", SovParaDropInf); // +0xC74
	intList("SovParaDropNum", SovParaDropNum); // +0xC90
	YuriParaDropInf = ReadTypeListFrom(*ini, Section, "YuriParaDropInf", YuriParaDropInf); // +0xCAC
	intList("YuriParaDropNum", YuriParaDropNum); // +0xCC8
	AnimToInfantry = ReadTypeListFrom(*ini, Section, "AnimToInfantry", AnimToInfantry); // +0xCE4
	intList("AIIonCannonConYardValue", AIIonCannonConYardValue); // +0x1194
	intList("AIIonCannonWarFactoryValue", AIIonCannonWarFactoryValue); // +0x11B0
	intList("AIIonCannonPowerValue", AIIonCannonPowerValue); // +0x11CC
	intList("AIIonCannonTechCenterValue", AIIonCannonTechCenterValue); // +0x11E8
	intList("AIIonCannonEngineerValue", AIIonCannonEngineerValue); // +0x1204
	intList("AIIonCannonThiefValue", AIIonCannonThiefValue); // +0x1220
	intList("AIIonCannonHarvesterValue", AIIonCannonHarvesterValue); // +0x123C
	intList("AIIonCannonMCVValue", AIIonCannonMCVValue); // +0x1258
	intList("AIIonCannonAPCValue", AIIonCannonAPCValue); // +0x1274
	intList("AIIonCannonBaseDefenseValue", AIIonCannonBaseDefenseValue); // +0x1290
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		intList("AIIonCannonPlugValue", AIIonCannonPlugValue); // +0x12AC
		intList("AIIonCannonHelipadValue", AIIonCannonHelipadValue); // +0x12C8
		intList("AIIonCannonTempleValue", AIIonCannonTempleValue); // +0x12E4
	}
	readDouble("CloakDelay", CloakDelay); // +0x1410
	readDouble("GameSpeedBias", GameSpeedBias); // +0x1418
	readDouble("BaseBias", BaseBias); // +0x1420
	readBool("SeparateAircraft", SeparateAircraft); // +0x17E8
	readDouble("BaseDefenseDelay", BaseDefenseDelay); // +0x14D8
	readInt("SuspendPriority", SuspendPriority); // +0x14E0
	readDouble("SuspendDelay", SuspendDelay); // +0x14E8
	readDouble("SurvivorRate", SurvivorRate); // +0x14F0
	readInt("AlliedSurvivorDivisor", AlliedSurvivorDivisor); // +0x14F8
	readInt("SovietSurvivorDivisor", SovietSurvivorDivisor); // +0x14FC
	readInt("ThirdSurvivorDivisor", ThirdSurvivorDivisor); // +0x1500
	readDouble("ReloadRate", ReloadRate); // +0x1508
	readDouble("BuildupTime", BuildupTime); // +0x1518
	readDouble("HarvesterDumpRate", HarvesterDumpRate); // +0x1528
	readInt("HarvesterLoadRate", HarvesterLoadRate); // +0x1520
	readDouble("BuildSpeed", BuildSpeed); // +0x1748
	readDouble("DamageDelay", DamageDelay); // +0x16B0
	readDouble("GrowthRate", GrowthRate); // +0x1638
	readDouble("RefundPercent", RefundPercent); // +0x1738
	readDouble("RepairPercent", RepairPercent); // +0x16D0
	readInt("RepairStep", RepairStep); // +0x16CC
	readInt("IRepairStep", IRepairStep); // +0x16D8
	readDouble("RepairRate", RepairRate); // +0x16E0
	readDouble("URepairRate", URepairRate); // +0x16E8
	readDouble("IRepairRate", IRepairRate); // +0x16F0
	Stray = ini->ReadLeptons(Section, "Stray", Stray); // +0x171C
	RelaxedStray = ini->ReadLeptons(Section, "RelaxedStray", RelaxedStray); // +0x1720
	GuardModeStray = ini->ReadLeptons(Section, "GuardModeStray", GuardModeStray); // +0x1724
	CloseEnough = ini->ReadLeptons(Section, "CloseEnough", CloseEnough); // +0x1718
	readBool("BlendedFog", BlendedFog); // +0x17E2
	readInt("AttackingAircraftSightRange", AttackingAircraftSightRange); // +0x18
	readInt("LeptonsPerSightIncrease", LeptonsPerSightIncrease); // +0x16BC
	readInt("TiberiumTransmogrify", TiberiumTransmogrify); // +0x1688
	readInt("LightningDeferment", LightningDeferment); // +0x1794
	readInt("LightningDamage", LightningDamage); // +0x1798
	readInt("LightningStormDuration", LightningStormDuration); // +0x179C
	readInt("LightningHitDelay", LightningHitDelay); // +0x17A0
	readInt("LightningScatterDelay", LightningScatterDelay); // +0x17A4
	readInt("LightningCellSpread", LightningCellSpread); // +0x17A8
	readInt("LightningSeparation", LightningSeparation); // +0x17AC
	LightningWarhead = ReadType(*ini, Section, "LightningWarhead", LightningWarhead); // +0x17B4
	readBool("LightningPrintText", LightningPrintText); // +0x17B0
	readInt("ForceShieldRadius", ForceShieldRadius); // +0x17B8
	readInt("ForceShieldDuration", ForceShieldDuration); // +0x17BC
	readInt("ForceShieldBlackoutDuration", ForceShieldBlackoutDuration); // +0x17C0
	readInt("ForceShieldPlayFadeSoundTime", ForceShieldPlayFadeSoundTime); // +0x17C4
	readBool("MutateExplosion", MutateExplosion); // +0x17C8
	PrismType = ReadType(*ini, Section, "PrismType", PrismType); // +0x498
	// An int read as a double and kept times 100 (the double 0x7E2AC0,
	// _ftol). Quirk kept: the default is the field itself, so without the
	// key the field is multiplied by 100 again (100 becomes 10000).
	PrismSupportModifier = FPU::Ftol(FPU::Chop_Multiply(ini->ReadDouble(Section, "PrismSupportModifier", PrismSupportModifier), 100.0)); // +0x49C
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): without the key the field stays.
		PrismSupportModifier = Library::Gamma1::Prism_Support_Modifier(PrismSupportModifier,
			ini->Exists(Section, "PrismSupportModifier"));
		// LIBRARY Beta4 (NPatch Extended's fix 5): the same.
		PrismSupportModifier = Library::Beta4::Prism_Support_Modifier(PrismSupportModifier,
			ini->Exists(Section, "PrismSupportModifier"));
	}
	readInt("PrismSupportMax", PrismSupportMax); // +0x4A0
	readInt("PrismSupportDelay", PrismSupportDelay); // +0x4A4
	readInt("PrismSupportDuration", PrismSupportDuration); // +0x4A8
	readInt("PrismSupportHeight", PrismSupportHeight); // +0x4AC
	readInt("V3RocketPauseFrames", V3Rocket.PauseFrames); // +0x4B0
	readInt("V3RocketTiltFrames", V3Rocket.TiltFrames); // +0x4B4
	readFloat("V3RocketPitchInitial", V3Rocket.PitchInitial); // +0x4B8
	readFloat("V3RocketPitchFinal", V3Rocket.PitchFinal); // +0x4BC
	readFloat("V3RocketTurnRate", V3Rocket.TurnRate); // +0x4C0
	V3Rocket.RaiseRate = FPU::Ftol(ini->ReadDouble(Section, "V3RocketRaiseRate", V3Rocket.RaiseRate)); // +0x4C4
	readFloat("V3RocketAcceleration", V3Rocket.Acceleration); // +0x4C8
	readInt("V3RocketAltitude", V3Rocket.Altitude); // +0x4CC
	readInt("V3RocketDamage", V3Rocket.Damage); // +0x4D0
	readInt("V3RocketEliteDamage", V3Rocket.EliteDamage); // +0x4D4
	readInt("V3RocketBodyLength", V3Rocket.BodyLength); // +0x4D8
	readBool("V3RocketLazyCurve", V3Rocket.LazyCurve); // +0x4DC
	V3Rocket.Type = ReadType(*ini, Section, "V3RocketType", V3Rocket.Type); // +0x4E0
	readInt("DMislPauseFrames", DMisl.PauseFrames); // +0x4E4
	readInt("DMislTiltFrames", DMisl.TiltFrames); // +0x4E8
	readFloat("DMislPitchInitial", DMisl.PitchInitial); // +0x4EC
	readFloat("DMislPitchFinal", DMisl.PitchFinal); // +0x4F0
	readFloat("DMislTurnRate", DMisl.TurnRate); // +0x4F4
	DMisl.RaiseRate = FPU::Ftol(ini->ReadDouble(Section, "DMislRaiseRate", DMisl.RaiseRate)); // +0x4F8
	readFloat("DMislAcceleration", DMisl.Acceleration); // +0x4FC
	readInt("DMislAltitude", DMisl.Altitude); // +0x500
	readInt("DMislDamage", DMisl.Damage); // +0x504
	readInt("DMislEliteDamage", DMisl.EliteDamage); // +0x508
	readInt("DMislBodyLength", DMisl.BodyLength); // +0x50C
	readBool("DMislLazyCurve", DMisl.LazyCurve); // +0x510
	DMisl.Type = ReadType(*ini, Section, "DMislType", DMisl.Type); // +0x514
	readInt("CMislPauseFrames", CMisl.PauseFrames); // +0x518
	readInt("CMislTiltFrames", CMisl.TiltFrames); // +0x51C
	readFloat("CMislPitchInitial", CMisl.PitchInitial); // +0x520
	readFloat("CMislPitchFinal", CMisl.PitchFinal); // +0x524
	readFloat("CMislTurnRate", CMisl.TurnRate); // +0x528
	CMisl.RaiseRate = FPU::Ftol(ini->ReadDouble(Section, "CMislRaiseRate", CMisl.RaiseRate)); // +0x52C
	// Quirk kept: the default is DMislAcceleration's field (+0x4FC, loaded at 0x67164D).
	CMisl.Acceleration = FPU::Chop_To_Float(ini->ReadDouble(Section, "CMislAcceleration", DMisl.Acceleration)); // +0x530
	readInt("CMislAltitude", CMisl.Altitude); // +0x534
	readInt("CMislDamage", CMisl.Damage); // +0x538
	readInt("CMislEliteDamage", CMisl.EliteDamage); // +0x53C
	readInt("CMislBodyLength", CMisl.BodyLength); // +0x540
	readBool("CMislLazyCurve", CMisl.LazyCurve); // +0x544
	CMisl.Type = ReadType(*ini, Section, "CMislType", CMisl.Type); // +0x548
	readInt("ParadropRadius", ParadropRadius); // +0x54C
	readInt("SpotlightMovementRadius", SpotlightMovementRadius); // +0x788
	readInt("SpotlightLocationRadius", SpotlightLocationRadius); // +0x78C
	readDouble("SpotlightSpeed", SpotlightSpeed); // +0x790
	readDouble("SpotlightAcceleration", SpotlightAcceleration); // +0x798
	readDouble("SpotlightAngle", SpotlightAngle); // +0x7A0
	readInt("SpotlightRadius", SpotlightRadius); // +0x7A8
	readInt("RevealTriggerRadius", RevealTriggerRadius); // +0x62C
	readDouble("ChargeToDrainRatio", ChargeToDrainRatio); // +0x760
	readDouble("WallBuildSpeedCoefficient", WallBuildSpeedCoefficient); // +0x758
	readDouble("ConditionYellowSparkingProbability", ConditionYellowSparkingProbability); // +0x560
	readDouble("ConditionRedSparkingProbability", ConditionRedSparkingProbability); // +0x558
	readDouble("AITriggerSuccessWeightDelta", AITriggerSuccessWeightDelta); // +0xC0
	readDouble("AITriggerFailureWeightDelta", AITriggerFailureWeightDelta); // +0xC8
	readDouble("AITriggerTrackRecordCoefficient", AITriggerTrackRecordCoefficient); // +0xD0
	readInt("WeedCapacity", WeedCapacity); // +0x17D0
	readInt("FlashFrameTime", FlashFrameTime); // +0x88
	readInt("RadarCombatFlashTime", RadarCombatFlashTime); // +0x8C
	readFloat("RadarEventSpeed", RadarEventSpeed); // +0x80
	readFloat("RadarEventRotationSpeed", RadarEventRotationSpeed); // +0x84
	intList("RadarEventSuppressionDistances", RadarEventSuppressionDistances); // +0x43C
	intList("RadarEventVisibilityDurations", RadarEventVisibilityDurations); // +0x458
	intList("RadarEventDurations", RadarEventDurations); // +0x474
	readInt("RadarEventMinRadius", RadarEventMinRadius); // +0x7C
	readFloat("RadarEventColorSpeed", RadarEventColorSpeed); // +0x78
	readDouble("MyEffectivenessCoefficientDefault", MyEffectivenessCoefficientDefault); // +0x1040
	readDouble("TargetEffectivenessCoefficientDefault", TargetEffectivenessCoefficientDefault); // +0x1048
	readDouble("TargetSpecialThreatCoefficientDefault", TargetSpecialThreatCoefficientDefault); // +0x1050
	readDouble("TargetStrengthCoefficientDefault", TargetStrengthCoefficientDefault); // +0x1058
	readDouble("TargetDistanceCoefficientDefault", TargetDistanceCoefficientDefault); // +0x1060
	readDouble("DumbMyEffectivenessCoefficient", DumbMyEffectivenessCoefficient); // +0x1068
	readDouble("DumbTargetEffectivenessCoefficient", DumbTargetEffectivenessCoefficient); // +0x1070
	readDouble("DumbTargetSpecialThreatCoefficient", DumbTargetSpecialThreatCoefficient); // +0x1078
	readDouble("DumbTargetStrengthCoefficient", DumbTargetStrengthCoefficient); // +0x1080
	readDouble("DumbTargetDistanceCoefficient", DumbTargetDistanceCoefficient); // +0x1088
	readDouble("EnemyHouseThreatBonus", EnemyHouseThreatBonus); // +0x1090
	readInt("VeinholeMonsterStrength", VeinholeMonsterStrength); // +0xD8
	readInt("MaxVeinholeGrowth", MaxVeinholeGrowth); // +0xDC
	readInt("VeinholeGrowthRate", VeinholeGrowthRate); // +0xE0
	readInt("VeinholeShrinkRate", VeinholeShrinkRate); // +0xE4
	readInt("VeinDamage", VeinDamage); // +0xEC
	VeinholeTypeClass = ReadType(*ini, Section, "VeinholeTypeClass", VeinholeTypeClass); // +0xFF4
	DefaultMirageDisguises = ReadTypeListFrom(*ini, Section, "DefaultMirageDisguises", DefaultMirageDisguises); // +0xFF8
	readInt("InfantryBlinkDisguiseTime", InfantryBlinkDisguiseTime); // +0x1014
	readInt("MaximumQueuedObjects", MaximumQueuedObjects); // +0xF0
	readInt("MaxWaypointPathLength", MaxWaypointPathLength); // +0x90
	readInt("TreeStrength", TreeStrength); // +0x1144
	readFloat("EngineerCaptureLevel", EngineerCaptureLevel); // +0x17F8
	// The same key again into the next field, its own default (0x671E16).
	readFloat("EngineerCaptureLevel", EngineerCaptureLevel_); // +0x17FC
	// Kept as the value times 60 (the double 0x7E1728, _ftol); the default
	// is the field, as an unsigned 64-bit integer, times the float 1/60
	// (0x3C888889 at 0x7F0DB8).
	TalkBubbleTime = FPU::Ftol(FPU::Chop_Multiply(ini->ReadDouble(Section, "TalkBubbleTime",
		FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(TalkBubbleTime)), static_cast<double>(0.016666668f))), 60.0)); // +0x1800
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own [General] keys, after the
		// executable's (docs/LIBRARIES.md).
		Library::Read_General(ini);
	}
	return true;
}
