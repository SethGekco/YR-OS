// Wave 22a (lobby pass): the modem descriptions in the registry
// (lobby/modemregistry) over the lobby's key tree (lobby/registrykeys, a
// platform shim). The subkey opener, the value search and the entry's
// constructor on Windows NT and 95, with the handles each leaves open
// (the quirks kept). Expected values by hand from the disassembly of
// 0x7741C0, 0x5BB580 and 0x5BB6E0. The key tree itself (not a game
// function) is tested without VERIFIES.
// VERIFIES 0x7741C0
// VERIFIES 0x5BB580
// VERIFIES 0x5BB6E0
#include "ipx/nullmodemclass.h"
#include "lobby/modemregistry.h"
#include "lobby/registrykeys.h"
#include "platform/osversion.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

constexpr unsigned HKLM = RegistryKeys::LocalMachine;

std::string Text(char const * text)
{
	return text != nullptr ? std::string(text) : std::string("(null)");
}

std::string Value(void * key, char const * name)
{
	char data[0x100] = {};
	unsigned size = sizeof data;
	unsigned type = 0;
	if (RegistryKeys::Query_Value(key, name, &type, data, &size) != 0) {
		return "(none)";
	}
	return std::string(data);
}

// --- the key tree (not a game function) --------------------------------------

void TestKeys()
{
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, "Software\\Test", "Name", "value");
	RegistryKeys::Add_Key(HKLM, "Software\\Test\\beta");
	RegistryKeys::Add_Key(HKLM, "Software\\Test\\Alpha");
	void * key = nullptr;
	Check("keys: open ignoring case", RegistryKeys::Open_Key(RegistryKeys::Root(HKLM), "SOFTWARE\\test", 0, &key) == 0
		&& key != nullptr && RegistryKeys::Open_Handles() == 1);
	Check("keys: value ignoring case", Value(key, "NAME") == "value");
	unsigned subKeys = 0;
	unsigned longest = 0;
	unsigned longestClass = 7;
	char className[4] = "xx";
	unsigned classSize = sizeof className;
	Check("keys: info", RegistryKeys::Query_Info_Key(key, className, &classSize, &subKeys, &longest, &longestClass) == 0
		&& subKeys == 2 && longest == 5 && longestClass == 0 && classSize == 0 && className[0] == 0);
	char name[8] = {};
	unsigned nameSize = sizeof name;
	Check("keys: enumerated in order", RegistryKeys::Enum_Key(key, 0, name, &nameSize, nullptr, nullptr) == 0
		&& std::string(name) == "Alpha" && nameSize == 5);
	nameSize = 4;
	Check("keys: a name that does not fit", RegistryKeys::Enum_Key(key, 1, name, &nameSize, nullptr, nullptr) == 234);
	nameSize = sizeof name;
	Check("keys: past the last", RegistryKeys::Enum_Key(key, 2, name, &nameSize, nullptr, nullptr) == 259);
	char small[3] = {};
	unsigned size = sizeof small;
	Check("keys: a value that does not fit", RegistryKeys::Query_Value(key, "Name", nullptr, small, &size) == 234
		&& size == 6);
	void * missing = &key;
	Check("keys: missing key", RegistryKeys::Open_Key(key, "gamma", 0, &missing) == 2 && missing == nullptr);
	Check("keys: close", RegistryKeys::Close_Key(key) == 0 && RegistryKeys::Open_Handles() == 0
		&& RegistryKeys::Close_Key(key) == 6);
	Check("keys: a root needs no closing", RegistryKeys::Close_Key(RegistryKeys::Root(HKLM)) == 0);
}

// --- 0x7741C0 ----------------------------------------------------------------

void TestOpenSubkey()
{
	RegistryKeys::Clear();
	RegistryKeys::Add_Key(HKLM, "Top\\Alpha");
	RegistryKeys::Set_String(HKLM, "Top\\Settings", "Mark", "here");
	RegistryKeys::Add_Key(HKLM, "Top\\zeta");
	void * top = nullptr;
	RegistryKeys::Open_Key(RegistryKeys::Root(HKLM), "Top", 0, &top);
	void * const found = ModemRegistry::Open_Subkey(top, "SETTINGS", false);
	Check("open subkey: found ignoring case", found != nullptr && Value(found, "Mark") == "here");
	Check("open subkey: the key left open", RegistryKeys::Open_Handles() == 2);
	RegistryKeys::Close_Key(found);
	void * const again = ModemRegistry::Open_Subkey(top, "settings", true);
	Check("open subkey: `close` closes the key", again != nullptr && RegistryKeys::Open_Handles() == 1);
	RegistryKeys::Close_Key(again);
	RegistryKeys::Open_Key(RegistryKeys::Root(HKLM), "Top", 0, &top);
	Check("open subkey: none, the key left open", ModemRegistry::Open_Subkey(top, "Beta", false) == nullptr
		&& RegistryKeys::Open_Handles() == 1);
	Check("open subkey: none, the key closed", ModemRegistry::Open_Subkey(top, "Beta", true) == nullptr
		&& RegistryKeys::Open_Handles() == 0);
	// A key whose information cannot be read: null, and `close` does not
	// close it (quirk kept; the handle here is a stale one).
	int stale = 0;
	Check("open subkey: no key information", ModemRegistry::Open_Subkey(&stale, "Alpha", true) == nullptr);
	// From a root.
	void * const root = ModemRegistry::Open_Subkey(RegistryKeys::Root(HKLM), "top", false);
	Check("open subkey: from a root", root != nullptr && RegistryKeys::Open_Handles() == 1);
	RegistryKeys::Close_Key(root);
}

// --- 0x5BB580 ----------------------------------------------------------------

void TestFind()
{
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\A", "Driver", "Net\\0000");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\B\\Deep", "Driver", "Modem\\0001");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\B\\Deep", "PORTNAME", "COM4");
	// The right bytes but not a REG_SZ (REG_BINARY 3): passed over.
	RegistryKeys::Set_Value(HKLM, "Enum\\Bin", "Driver", 3, "Modem\\0001", 11);
	RegistryKeys::Set_String(HKLM, "Enum\\Bin", "PORTNAME", "COM9");
	RegistryKeys::Set_String(HKLM, "Enum\\Zed", "Driver", "Modem\\0001");
	RegistryKeys::Set_String(HKLM, "Enum\\Zed", "PORTNAME", "COM7");
	void * enumKey = nullptr;
	RegistryKeys::Open_Key(RegistryKeys::Root(HKLM), "Enum", 0, &enumKey);
	void * const found = ModemRegistry::Find_Key_With_Value(enumKey, "Driver", "Modem\\0001");
	// Bin (first) is passed over, Root searched in depth: Deep.
	Check("find: the first match in depth", found != nullptr && Value(found, "PORTNAME") == "COM4");
	Check("find: only the match and the key stay open", RegistryKeys::Open_Handles() == 2);
	RegistryKeys::Close_Key(found);
	Check("find: compared with case", ModemRegistry::Find_Key_With_Value(enumKey, "Driver", "modem\\0001") == nullptr
		&& RegistryKeys::Open_Handles() == 1);
	Check("find: none", ModemRegistry::Find_Key_With_Value(enumKey, "Driver", "Modem\\0002") == nullptr
		&& RegistryKeys::Open_Handles() == 1);
	RegistryKeys::Close_Key(enumKey);
}

// --- 0x5BB6E0 ----------------------------------------------------------------

void Free(ModemRegistryEntry & entry)
{
	entry.~ModemRegistryEntry();
	new (&entry) ModemRegistryEntry();
}

void TestConstructNT()
{
	OSVersionClass::Instance.IsWin9x = false;
	RegistryKeys::Clear();
	char const * const base = "System\\CurrentControlSet\\Control\\Class";
	RegistryKeys::Set_String(HKLM, (std::string(base) + "\\{A}").c_str(), "Class", "Net");
	RegistryKeys::Set_String(HKLM, (std::string(base) + "\\{B}").c_str(), "Class", "modem");
	std::string const modem = std::string(base) + "\\{B}\\0003";
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "Hayes 56k");
	RegistryKeys::Set_String(HKLM, modem.c_str(), "AttachedTo", "COM2");
	std::string const settings = modem + "\\Settings";
	RegistryKeys::Set_String(HKLM, settings.c_str(), "ErrorControl_On", "\\N3");
	RegistryKeys::Set_String(HKLM, settings.c_str(), "Compression_Off", "%C0");
	RegistryKeys::Set_String(HKLM, settings.c_str(), "FlowControl_Hard", "&K3");
	ModemRegistryEntry entry;
	entry.Name = reinterpret_cast<char *>(1); // cleared first (not freed)
	ModemRegistryEntry * const self = ModemRegistry::Construct(&entry, 3);
	Check("NT: answers itself", self == &entry);
	Check("NT: the name and port", Text(entry.Name) == "Hayes 56k" && Text(entry.Port) == "COM2");
	Check("NT: the settings", Text(entry.ErrorControlOn) == "\\N3" && entry.ErrorControlOff == nullptr
		&& entry.CompressionOn == nullptr && Text(entry.CompressionOff) == "%C0" && Text(entry.FlowControlHard) == "&K3");
	// Left open (quirk kept): the class list and both class keys looked at.
	Check("NT: three handles leaked", RegistryKeys::Open_Handles() == 3);
	Free(entry);

	// PnPAttachedTo (NT only) gives the port.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, (std::string(base) + "\\{B}").c_str(), "Class", "Modem");
	std::string const second = std::string(base) + "\\{B}\\0001";
	RegistryKeys::Set_String(HKLM, second.c_str(), "Model", "USR");
	RegistryKeys::Set_String(HKLM, second.c_str(), "PnPAttachedTo", "COM5");
	RegistryKeys::Add_Key(HKLM, (second + "\\Settings").c_str());
	ModemRegistry::Construct(&entry, 1);
	Check("NT: PnPAttachedTo", Text(entry.Name) == "USR" && Text(entry.Port) == "COM5" && entry.ErrorControlOn == nullptr);
	Free(entry);
	// No such modem: every field null.
	ModemRegistry::Construct(&entry, 2);
	Check("NT: no modem 0002", entry.Name == nullptr && entry.Port == nullptr);
	// No modem class: nothing.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, (std::string(base) + "\\{A}").c_str(), "Class", "Net");
	ModemRegistry::Construct(&entry, 0);
	Check("NT: no modem class", entry.Name == nullptr && entry.Port == nullptr);
	// A modem without Settings: the name and port only.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, (std::string(base) + "\\{B}").c_str(), "Class", "Modem");
	RegistryKeys::Set_String(HKLM, second.c_str(), "Model", "USR");
	RegistryKeys::Set_String(HKLM, second.c_str(), "AttachedTo", "COM1");
	RegistryKeys::Set_String(HKLM, (second + "\\Other").c_str(), "ErrorControl_On", "x");
	ModemRegistry::Construct(&entry, 1);
	Check("NT: no Settings", Text(entry.Name) == "USR" && Text(entry.Port) == "COM1" && entry.ErrorControlOn == nullptr);
	Free(entry);
}

void TestConstruct9x()
{
	OSVersionClass::Instance.IsWin9x = true;
	RegistryKeys::Clear();
	char const * const base = "System\\CurrentControlSet\\Services\\Class\\Modem";
	std::string const modem = std::string(base) + "\\0000";
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "PnP Modem");
	// PnPAttachedTo is not asked on Windows 95.
	RegistryKeys::Set_String(HKLM, modem.c_str(), "PnPAttachedTo", "COM8");
	RegistryKeys::Set_String(HKLM, (modem + "\\Settings").c_str(), "Compression_On", "%C1");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Other", "Driver", "Net\\0000");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\*PNP0500\\0000", "Driver", "Modem\\0000");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\*PNP0500\\0000", "PORTNAME", "COM3");
	ModemRegistryEntry entry;
	ModemRegistry::Construct(&entry, 0);
	Check("95: the plug-and-play port", Text(entry.Name) == "PnP Modem" && Text(entry.Port) == "COM3"
		&& Text(entry.CompressionOn) == "%C1");
	// Left open (quirk kept): the Modem class key and the key Driver was
	// found in; Enum is closed.
	Check("95: two handles leaked", RegistryKeys::Open_Handles() == 2);
	Free(entry);

	// Without a Driver match the port is the name's copy: both dropped.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "PnP Modem");
	RegistryKeys::Add_Key(HKLM, (modem + "\\Settings").c_str());
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Other", "Driver", "Net\\0000");
	ModemRegistry::Construct(&entry, 0);
	Check("95: no port, no modem", entry.Name == nullptr && entry.Port == nullptr);
	// A match without PORTNAME: the copy of the name stays.
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Mine", "Driver", "Modem\\0000");
	ModemRegistry::Construct(&entry, 0);
	Check("95: no PORTNAME", Text(entry.Name) == "PnP Modem" && Text(entry.Port) == "PnP Modem");
	Free(entry);
	// No Enum key: the copy stays.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "PnP Modem");
	RegistryKeys::Add_Key(HKLM, (modem + "\\Settings").c_str());
	ModemRegistry::Construct(&entry, 0);
	Check("95: no Enum", Text(entry.Name) == "PnP Modem" && Text(entry.Port) == "PnP Modem");
	Free(entry);
	// No Settings: the reading ends before the port search.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "PnP Modem");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Mine", "Driver", "Modem\\0000");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Mine", "PORTNAME", "COM3");
	ModemRegistry::Construct(&entry, 0);
	Check("95: no Settings", Text(entry.Name) == "PnP Modem" && Text(entry.Port) == "PnP Modem");
	Free(entry);
	// An attached modem is not looked for below Enum.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, modem.c_str(), "Model", "Ext");
	RegistryKeys::Set_String(HKLM, modem.c_str(), "AttachedTo", "COM1");
	RegistryKeys::Add_Key(HKLM, (modem + "\\Settings").c_str());
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Mine", "Driver", "Modem\\0000");
	RegistryKeys::Set_String(HKLM, "Enum\\Root\\Mine", "PORTNAME", "COM3");
	ModemRegistry::Construct(&entry, 0);
	Check("95: attached", Text(entry.Name) == "Ext" && Text(entry.Port) == "COM1");
	Free(entry);
	// No Model: nothing.
	RegistryKeys::Clear();
	RegistryKeys::Set_String(HKLM, modem.c_str(), "AttachedTo", "COM1");
	ModemRegistry::Construct(&entry, 0);
	Check("95: no Model", entry.Name == nullptr && entry.Port == nullptr);
	OSVersionClass::Instance.IsWin9x = false;
}

} // namespace

int main()
{
	TestKeys();
	TestOpenSubkey();
	TestFind();
	TestConstructNT();
	TestConstruct9x();
	RegistryKeys::Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
