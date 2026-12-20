#include "ini/cciniclass.h"

#include "library/alpha2.h"
#include "library/beta4.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "theater/theater.h"

#include <cstdio>
#include <cstring>

namespace {

// The executable's name tables, read from re/gamemd-spawn.exe at the
// addresses given; a (name, value) pair per entry where it has values.
struct NamedValue
{
	char const * Name;
	int Value;
};

NamedValue const PipNames[11] = { // 0x81B958
	{"green", 1}, {"yellow", 2}, {"white", 3}, {"red", 4}, {"blue", 5}, {"persongreen", 7},
	{"personyellow", 8}, {"personwhite", 9}, {"personred", 10}, {"personblue", 11}, {"personpurple", 12},
};

NamedValue const PipScaleNames[5] = { // 0x81B9B0
	{"Ammo", 1}, {"Tiberium", 2}, {"Passengers", 3}, {"Power", 4}, {"MindControl", 5},
};

NamedValue const FoundationNames[22] = { // 0x81B9D8
	{"1x1", 0}, {"2x1", 1}, {"1x2", 2}, {"2x2", 3}, {"2x3", 4}, {"3x2", 5}, {"3x3", 6}, {"3x5", 7},
	{"4x2", 8}, {"3x3Refinery", 9}, {"1x3", 10}, {"3x1", 11}, {"4x3", 12}, {"1x4", 13}, {"1x5", 14},
	{"2x6", 15}, {"2x5", 16}, {"5x3", 17}, {"4x4", 18}, {"3x4", 19}, {"6x4", 20}, {"0x0", 21},
};

char const * const MovementZoneNames[13] = { // 0x81BA88
	"Normal", "Crusher", "Destroyer", "AmphibiousDestroyer", "AmphibiousCrusher", "Amphibious",
	"Subterannean", "Infantry", "InfantryDestroyer", "Fly", "Water", "WaterBeach", "CrusherAll",
};

char const * const VHPScanNames[3] = { // 0x81BABC
	"None", "Normal", "Strong",
};

} // namespace

// Exported (cciniclass.h): library Alpha 7 reads the names.
char const * const SWActionNames[73] = { // 0x7E4C50
	"None", "Move", "NoMove", "Enter", "Self", "Attack", "Harvest", "Select", "ToggleSelect", "Capture",
	"Eaten", "Repair", "Sell", "SellUnit", "NoSell", "NoRepair", "Sabotage", "Tote", "DontUse2", "DontUse3",
	"Nuke", "DontUse4", "DontUse5", "DontUse6", "DontUse7", "DontUse8", "GuardArea", "Heal", "Damage", "GRepair",
	"NoDeploy", "NoEnter", "NoGRepair", "TogglePower", "NoTogglePower", "EnterTunnel", "NoEnterTunnel", "IronCurtain",
	"LightningStorm", "ChronoSphere", "ChronoWarp", "ParaDrop", "PlaceWaypoint", "TibSunBug", "EnterWaypointMode",
	"FollowWaypoint", "SelectWaypoint", "LoopWaypointPath", "DragWaypoint", "AttackWaypoint", "EnterWaypoint",
	"PatrolWaypoint", "AreaAttack", "IvanBomb", "NoIvanBomb", "Detonate", "DetonateAll", "DisarmBomb", "SelectNode",
	"AttackSupport", "PlaceBeacon", "SelectBeacon", "AttackMoveNav", "AttackMoveTar", "Demolish", "AmerParaDrop",
	"PsychicDominator", "SpyPlane", "GeneticConverter", "ForceShield", "NoForceShield", "Airstrike", "PsychicReveal",
};

namespace {

// The name tables above lie end to end in the executable: the pips
// (0x81B958, 11 pairs), the pip scales (0x81B9B0, 5 pairs) and the
// foundations (0x81B9D8, 22 pairs) as (name, value) pairs, then the
// movement zone (0x81BA88, 13) and VHPScan (0x81BABC, 3) names as
// pointers. The word `word` (4 bytes each, counted from 0x81B958) as the
// writers below read it: a value that indexes past one table takes the
// next one's name. Null for a word that is no name (a pair's value, or
// outside 0x81B958 .. 0x81BAC8), which the executable takes as a name
// pointer (garbage, or a fault).
char const * Table_Word(long long word)
{
	if (word < 0) {
		return nullptr;
	}
	if (word < 22) {
		return word % 2 == 0 ? PipNames[word / 2].Name : nullptr;
	}
	word -= 22;
	if (word < 10) {
		return word % 2 == 0 ? PipScaleNames[word / 2].Name : nullptr;
	}
	word -= 10;
	if (word < 44) {
		return word % 2 == 0 ? FoundationNames[word / 2].Name : nullptr;
	}
	word -= 44;
	if (word < 13) {
		return MovementZoneNames[word];
	}
	word -= 13;
	if (word < 3) {
		return VHPScanNames[word];
	}
	return nullptr;
}

// The shared body of the three-byte readers: the defaults printed as
// "%d,%d,%d" make the default text; a value is parsed with the same format.
void Read_Three(INIClass & ini, unsigned char * result, char const * section, char const * key,
	unsigned char const * defaultValue, bool zeroFirst)
{
	char defaults[64];
	std::snprintf(defaults, sizeof(defaults), "%d,%d,%d", defaultValue[0], defaultValue[1], defaultValue[2]);
	char value[64];
	if (ini.ReadString(section, key, defaults, value, sizeof(value)) != 0) {
		// ReadColor zeroes the three words before the parse; Read3Bytes
		// does not, so a value with fewer than three numbers leaves the
		// rest undefined there. Both are zeroed here (the observable
		// difference is the undefined bytes).
		int r = 0;
		int g = 0;
		int b = 0;
		(void)zeroFirst;
		std::sscanf(value, "%d,%d,%d", &r, &g, &b);
		result[0] = static_cast<unsigned char>(r);
		result[1] = static_cast<unsigned char>(g);
		result[2] = static_cast<unsigned char>(b);
		return;
	}
	result[0] = defaultValue[0];
	result[1] = defaultValue[1];
	result[2] = defaultValue[2];
}

} // namespace

// gamemd 0x474B50 CCINIClass::Read3Bytes(byte*, const char*, const char*, byte*)
void CCINIClass::Read3Bytes(unsigned char * result, char const * section, char const * key, unsigned char const * defaultValue)
{
	Read_Three(*this, result, section, key, defaultValue, false);
}

// gamemd 0x474C70 CCINIClass::ReadColor(ColorStruct*, const char*, const char*, ColorStruct const&)
void CCINIClass::ReadColor(ColorStruct * result, char const * section, char const * key, ColorStruct const & defaultValue)
{
	unsigned char const defaults[3] = {defaultValue.R, defaultValue.G, defaultValue.B};
	unsigned char bytes[3];
	Read_Three(*this, bytes, section, key, defaults, true);
	result->R = bytes[0];
	result->G = bytes[1];
	result->B = bytes[2];
}

// gamemd 0x474C20 CCINIClass::Write3Bytes(const char*, const char*, byte*)
void CCINIClass::Write3Bytes(char const * section, char const * key, unsigned char const * value)
{
	char text[64];
	std::snprintf(text, sizeof(text), "%d,%d,%d", value[0], value[1], value[2]);
	WriteString(section, key, text);
}

// gamemd 0x474D50 CCINIClass::WriteColor(const char* const, const char* const, ColorStruct const&)
void CCINIClass::WriteColor(char const * section, char const * key, ColorStruct const & value)
{
	char text[64];
	std::snprintf(text, sizeof(text), "%d,%d,%d", value.R, value.G, value.B);
	WriteString(section, key, text);
}

// gamemd 0x475870 CCINIClass::ReadTheater(const char*, const char*, int)
int CCINIClass::ReadTheater(char const * section, char const * key, int defaultValue)
{
	char value[0x80];
	if (ReadString(section, key, "", value, sizeof(value)) != 0) {
		return Theater::FindIndex(value);
	}
	return defaultValue;
}

// gamemd 0x4748A0 CCINIClass::ReadPip(const char*, const char*, int)
int CCINIClass::ReadPip(char const * section, char const * key, int defaultIndex)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 pip distortion bug and pips (Ares 0.4).
		int pip = 0;
		if (Library::Gamma4::Read_Pip(this, section, key, defaultIndex, pip)) {
			return pip;
		}
		// LIBRARY Beta4 fix 88 (NPatch Extended): a key left out keeps the
		// pip.
		if (Library::Beta4::Pip_Kept(this, section, key)) {
			return defaultIndex;
		}
	}
	// The default indexes the name table unchecked.
	char value[0x20];
	ReadString(section, key, PipNames[defaultIndex].Name, value, sizeof(value));
	for (NamedValue const & pip : PipNames) {
		if (Platform_Stricmp(value, pip.Name) == 0) {
			return pip.Value;
		}
	}
	return 1;
}

// gamemd 0x474940 CCINIClass::ReadPipScale(const char*, const char*, int)
int CCINIClass::ReadPipScale(char const * section, char const * key, int defaultValue)
{
	char value[0x20];
	if (ReadString(section, key, "", value, sizeof(value)) < 1) {
		return defaultValue;
	}
	for (NamedValue const & scale : PipScaleNames) {
		if (Platform_Stricmp(value, scale.Name) == 0) {
			return scale.Value;
		}
	}
	return 0;
}

// gamemd 0x474DA0 CCINIClass::ReadFoundation(const char*, const char*, int)
int CCINIClass::ReadFoundation(char const * section, char const * key, int defaultIndex)
{
	char value[0x20];
	ReadString(section, key, FoundationNames[defaultIndex].Name, value, sizeof(value));
	for (NamedValue const & foundation : FoundationNames) {
		if (Platform_Stricmp(value, foundation.Name) == 0) {
			return foundation.Value;
		}
	}
	return 0;
}

// gamemd 0x474E40 CCINIClass::ReadMovementZone(const char*, const char*, int)
int CCINIClass::ReadMovementZone(char const * section, char const * key, int defaultValue)
{
	char value[0x20];
	ReadString(section, key, MovementZoneNames[defaultValue], value, sizeof(value));
	for (int i = 0; i < 13; ++i) {
		if (Platform_Stricmp(value, MovementZoneNames[i]) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x477590 CCINIClass::ReadVHPScan(const char*, const char*, int)
int CCINIClass::ReadVHPScan(char const * section, char const * key, int defaultValue)
{
	char value[0x80];
	ReadString(section, key, VHPScanNames[defaultValue], value, sizeof(value));
	// strtok(value, ","): the text up to the first comma. An empty value
	// gives strtok null, which is handed to _stricmp (a fault).
	char const * token = std::strtok(value, ",");
	if constexpr (Fixes::Enabled) {
		// FIX VHPScanEmptyValue: the executable hands the null strtok
		// gives for an empty value (or one of commas only) to _stricmp (a
		// fault); this answers the default.
		if (token == nullptr) {
			return defaultValue;
		}
	}
	if (Platform_Stricmp(token, "None") == 0) {
		return 0;
	}
	if (Platform_Stricmp(token, "Normal") == 0) {
		return 1;
	}
	if (Platform_Stricmp(token, "Strong") == 0) {
		return 2;
	}
	return defaultValue;
}

// gamemd 0x474EE0 CCINIClass::ReadSWAction(const char*, const char*, int)
int CCINIClass::ReadSWAction(char const * section, char const * key, int defaultValue)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): the custom actions' names
		// after these.
		if (Library::Alpha2::Has_Custom_Actions()) {
			return Library::Alpha2::Read_SW_Action(this, section, key, defaultValue, SWActionNames, 73);
		}
	}
	char value[0x20];
	ReadString(section, key, SWActionNames[defaultValue], value, sizeof(value));
	for (int i = 0; i < 73; ++i) {
		if (Platform_Stricmp(value, SWActionNames[i]) == 0) {
			return i;
		}
	}
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for CCINIClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x538A90 VectorClass<CCINIClass *>::~VectorClass() (deleting)
// gamemd 0x538AE0 DynamicVectorClass<CCINIClass *>::~DynamicVectorClass() (deleting)
template VectorClass<CCINIClass *>::~VectorClass();
// gamemd 0x538520 VectorClass<CCINIClass *>::operator==(VectorClass<CCINIClass *> const &) const
template bool VectorClass<CCINIClass *>::operator==(VectorClass<CCINIClass *> const &) const;
// gamemd 0x538560 VectorClass<CCINIClass *>::SetCapacity(int, CCINIClass * *)
template bool VectorClass<CCINIClass *>::SetCapacity(int, CCINIClass * *);
// gamemd 0x5386A0 DynamicVectorClass<CCINIClass *>::SetCapacity(int, CCINIClass * *)
template bool DynamicVectorClass<CCINIClass *>::SetCapacity(int, CCINIClass * *);
// gamemd 0x538610 VectorClass<CCINIClass *>::Clear()
template void VectorClass<CCINIClass *>::Clear();
// gamemd 0x5384C0 DynamicVectorClass<CCINIClass *>::Clear()
template void DynamicVectorClass<CCINIClass *>::Clear();
// gamemd 0x538640 VectorClass<CCINIClass *>::FindItemIndex(CCINIClass * const &) const
template int VectorClass<CCINIClass *>::FindItemIndex(CCINIClass * const &) const;
// gamemd 0x538750 DynamicVectorClass<CCINIClass *>::FindItemIndex(CCINIClass * const &) const
template int DynamicVectorClass<CCINIClass *>::FindItemIndex(CCINIClass * const &) const;
// gamemd 0x538680 VectorClass<CCINIClass *>::GetItemIndex(CCINIClass * const *) const
// gamemd 0x5384F0 VectorClass<CCINIClass *>::GetItemIndex(CCINIClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CCINIClass *>::GetItemIndex(CCINIClass * const *) const;
// gamemd 0x538510 VectorClass<CCINIClass *>::GetItem(int) const
template CCINIClass * VectorClass<CCINIClass *>::GetItem(int) const;

// gamemd 0x535B30 CCINIClass::CCINIClass()
CCINIClass::CCINIClass()
	: INIClass() // inlined in the executable (0x535AA0's steps)
{
	// The vtable is CCINIClass's (0x7E1AF4, the compiler's); the byte
	// +0x40 cleared; the 20 bytes of Digest (+0x41) are not written.
	Digested = false;
}

// The five static INIs: each start-up initializer inlines the
// constructor's steps (the list and index of INIClass, the vtable,
// Digested cleared; Digest is in zeroed storage) and registers the exit
// destructor (atexit 0x7C978A).

// gamemd 0x40DFB0 CCINIClass::INI_Art initializer
// gamemd 0x40E050 CCINIClass::INI_Art exit routine (?)
// The art INI (0x887180; see the header). Exit routine 0x40E050.
CCINIClass CCINIClass::INI_Art; // 0x887180
// gamemd 0x40E270 CCINIClass::INI_RA2MD initializer
// gamemd 0x40E310 CCINIClass::INI_RA2MD exit routine (?)
// The settings INI (0x8870C0; see the header).
CCINIClass CCINIClass::INI_RA2MD; // 0x8870C0
CCINIClass * CCINIClass::INI_Rules = nullptr; // 0x887048
// gamemd 0x40E060 CCINIClass::INI_UIMD initializer
// gamemd 0x40E100 CCINIClass::INI_UIMD exit routine (?)
CCINIClass CCINIClass::INI_UIMD; // 0x887208
// gamemd 0x40E110 CCINIClass::INI_AI initializer
// gamemd 0x40E1B0 CCINIClass::INI_AI exit routine (?)
CCINIClass CCINIClass::INI_AI; // 0x887128
// gamemd 0x40E1C0 CCINIClass::INI_Unused initializer (?)
// gamemd 0x40E260 CCINIClass::INI_Unused exit routine (?)
CCINIClass CCINIClass::INI_Unused; // 0x887058

// gamemd 0x474910 CCINIClass::WritePip(char const *, char const *, int) (?)
bool CCINIClass::WritePip(char const * section, char const * key, int value)
{
	if (value == 0) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ini-pip-write-name: the executable indexes the pip names by
		// the value (pip 1, "green", writes "yellow"; 11 and 12 take the
		// pip scale names after the table, a value outside the tables
		// garbage); this writes the name whose value it is, nothing
		// (false) for a value no pip has.
		for (NamedValue const & pip : PipNames) {
			if (pip.Value == value) {
				return WriteString(section, key, pip.Name);
			}
		}
		return false;
	}
	return WriteString(section, key, Table_Word(2LL * value)); // [value * 8 + 0x81B958]; 0x528660
}

// gamemd 0x4749B0 CCINIClass::WritePipScale(char const *, char const *, int) (?)
bool CCINIClass::WritePipScale(char const * section, char const * key, int value)
{
	if (value == 0) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ini-pipscale-write-name: the executable indexes the pip scale
		// names by the value (1, Ammo, writes "Tiberium"; 5 takes the first
		// foundation name, "1x1"); this writes the name whose value it is,
		// nothing (false) for a value no pip scale has.
		for (NamedValue const & scale : PipScaleNames) {
			if (scale.Value == value) {
				return WriteString(section, key, scale.Name);
			}
		}
		return false;
	}
	return WriteString(section, key, Table_Word(22LL + 2LL * value)); // [value * 8 + 0x81B9B0]; 0x528660
}

// gamemd 0x474E10 CCINIClass::WriteFoundation(char const *, char const *, int) (?)
bool CCINIClass::WriteFoundation(char const * section, char const * key, int value)
{
	if (value == -1) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ini-foundation-write-bound: the executable reads the
		// foundation names (0x81B9D8, 22) at `value` unchecked, the
		// movement zone names after them, then garbage; this writes
		// nothing (false) for a value outside the table.
		if (value < 0 || value >= 22) {
			return false;
		}
	}
	return WriteString(section, key, Table_Word(32LL + 2LL * value)); // [value * 8 + 0x81B9D8]; 0x528660
}

// gamemd 0x474EB0 CCINIClass::WriteMovementZone(char const *, char const *, int) (?)
bool CCINIClass::WriteMovementZone(char const * section, char const * key, int value)
{
	if (value == -1) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ini-movementzone-write-bound: the executable reads the
		// movement zone names (0x81BA88, 13) at `value` unchecked, the
		// VHPScan names after them, then garbage; this writes nothing
		// (false) for a value outside the table.
		if (value < 0 || value >= 13) {
			return false;
		}
	}
	return WriteString(section, key, Table_Word(76LL + value)); // [value * 4 + 0x81BA88]; 0x528660
}
