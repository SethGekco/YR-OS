// The registry shims' Windows paths (wave 28a): platform/registry.h and
// the lobby's key tree (lobby/registrykeys.h). On Windows the defaults
// (nothing in the shims' own tables) are checked against what the API
// answers directly and the effect they leave, only under
// HKEY_CURRENT_USER\Software\OpenYR-RE-test, which the test makes and
// removes; the tables still answer first. On the host the tables alone.
// Expected values by hand.
#include "lobby/registrykeys.h"
#include "platform/registry.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// HKEY_CURRENT_USER as the executable's constants are written.
constexpr unsigned CurrentUser = 0x80000001u;
constexpr char const TestKey[] = "Software\\OpenYR-RE-test";
constexpr unsigned KeyRead = 0x20019;

void TestTableFirst()
{
	unsigned const mine = 0xBEEF;
	Platform::Registry_Set_Value(CurrentUser, TestKey, "Number", Platform::RegistryDword, &mine, 4);
	void * key = nullptr;
	Check("table: the table's key", Platform::Registry_Open_Key(CurrentUser, TestKey, KeyRead, &key) == 0);
	unsigned value = 0;
	unsigned type = 0;
	unsigned size = 4;
	Check("table: its value", Platform::Registry_Query_Value(key, "number", &type, &value, &size) == 0
		&& value == 0xBEEF && type == 4 && size == 4);
	Check("table: closed", Platform::Registry_Close_Key(key) == 0);
	Platform::Registry_Clear();

	RegistryKeys::Set_String(CurrentUser, "Software\\OpenYR-RE-test\\Tree", "Name", "tree");
	void * tree = nullptr;
	Check("tree: the tree's key", RegistryKeys::Open_Key(RegistryKeys::Root(CurrentUser), TestKey, KeyRead, &tree) == 0);
	Check("tree: one handle open", RegistryKeys::Open_Handles() == 1);
	unsigned subKeys = 0;
	Check("tree: its one key", RegistryKeys::Query_Info_Key(tree, nullptr, nullptr, &subKeys, nullptr, nullptr) == 0
		&& subKeys == 1);
	Check("tree: closed", RegistryKeys::Close_Key(tree) == 0 && RegistryKeys::Open_Handles() == 0);
	RegistryKeys::Clear();
}

#ifdef _WIN32

void Remove_Test_Key()
{
	HKEY key = nullptr;
	if (::RegOpenKeyExA(HKEY_CURRENT_USER, TestKey, 0, KEY_ALL_ACCESS, &key) == ERROR_SUCCESS) {
		::RegDeleteKeyA(key, "Beta");
		::RegDeleteKeyA(key, "alpha");
		::RegCloseKey(key);
	}
	::RegDeleteKeyA(HKEY_CURRENT_USER, TestKey);
}

void Make_Test_Key()
{
	Remove_Test_Key();
	HKEY key = nullptr;
	::RegCreateKeyExA(HKEY_CURRENT_USER, TestKey, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, nullptr);
	DWORD const number = 0x1234;
	::RegSetValueExA(key, "Number", 0, REG_DWORD, reinterpret_cast<BYTE const *>(&number), 4);
	::RegSetValueExA(key, "Text", 0, REG_SZ, reinterpret_cast<BYTE const *>("hello"), 6);
	HKEY sub = nullptr;
	::RegCreateKeyExA(key, "alpha", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &sub, nullptr);
	::RegSetValueExA(sub, "Inner", 0, REG_SZ, reinterpret_cast<BYTE const *>("in"), 3);
	::RegCloseKey(sub);
	::RegCreateKeyExA(key, "Beta", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &sub, nullptr);
	::RegCloseKey(sub);
	::RegCloseKey(key);
}

void TestRegistry()
{
	void * key = nullptr;
	Check("registry: the test key opened", Platform::Registry_Open_Key(CurrentUser, TestKey, KeyRead, &key) == 0
		&& key != nullptr);
	unsigned value = 0;
	unsigned type = 0;
	unsigned size = 4;
	Check("registry: a DWORD", Platform::Registry_Query_Value(key, "Number", &type, &value, &size) == 0
		&& type == REG_DWORD && size == 4 && value == 0x1234);
	char text[8] = {};
	size = 2;
	Check("registry: too small", Platform::Registry_Query_Value(key, "Text", &type, text, &size) == ERROR_MORE_DATA
		&& size == 6);
	size = sizeof text;
	Check("registry: a text", Platform::Registry_Query_Value(key, "TEXT", &type, text, &size) == 0 && type == REG_SZ
		&& size == 6 && std::strcmp(text, "hello") == 0);
	size = sizeof text;
	Check("registry: a value not there", Platform::Registry_Query_Value(key, "None", &type, text, &size)
		== ERROR_FILE_NOT_FOUND);
	Check("registry: there", Platform::Registry_Has_Value(CurrentUser, TestKey, "Number"));
	Check("registry: a read key cannot delete", Platform::Registry_Delete_Value(key, "Number") == ERROR_ACCESS_DENIED);
	Check("registry: closed", Platform::Registry_Close_Key(key) == 0);

	Check("registry: opened to write", Platform::Registry_Open_Key(CurrentUser, TestKey, 0xF003F, &key) == 0);
	Check("registry: deleted", Platform::Registry_Delete_Value(key, "Number") == 0);
	Check("registry: deleted twice", Platform::Registry_Delete_Value(key, "Number") == ERROR_FILE_NOT_FOUND);
	Platform::Registry_Close_Key(key);
	HKEY direct = nullptr;
	::RegOpenKeyExA(HKEY_CURRENT_USER, TestKey, 0, KEY_READ, &direct);
	Check("registry: gone from the registry", ::RegQueryValueExA(direct, "Number", nullptr, nullptr, nullptr, nullptr)
		== ERROR_FILE_NOT_FOUND);
	::RegCloseKey(direct);
	Check("registry: not there", !Platform::Registry_Has_Value(CurrentUser, TestKey, "Number"));

	key = reinterpret_cast<void *>(1);
	Check("registry: a key not there", Platform::Registry_Open_Key(CurrentUser, "Software\\OpenYR-RE-test\\None",
		KeyRead, &key) == ERROR_FILE_NOT_FOUND && key == nullptr);
}

void TestKeyTree()
{
	void * key = nullptr;
	Check("keys: opened from the root", RegistryKeys::Open_Key(RegistryKeys::Root(CurrentUser), TestKey, KeyRead,
		&key) == 0 && key != nullptr);
	Check("keys: no handle of the tree", RegistryKeys::Open_Handles() == 0);
	char className[16] = "x";
	unsigned classSize = sizeof className;
	unsigned subKeys = 0;
	unsigned longest = 0;
	unsigned longestClass = 9;
	Check("keys: the key's information", RegistryKeys::Query_Info_Key(key, className, &classSize, &subKeys, &longest,
		&longestClass) == 0);
	DWORD directSubKeys = 0;
	DWORD directLongest = 0;
	::RegQueryInfoKeyA(static_cast<HKEY>(key), nullptr, nullptr, nullptr, &directSubKeys, &directLongest, nullptr,
		nullptr, nullptr, nullptr, nullptr, nullptr);
	Check("keys: two keys, the longest 5", subKeys == 2 && longest == 5 && subKeys == directSubKeys
		&& longest == directLongest);
	Check("keys: no class", classSize == 0 && className[0] == 0);

	char name[16] = {};
	char seen[2][16] = {};
	for (unsigned index = 0; index < 2; ++index) {
		unsigned nameSize = sizeof name;
		classSize = sizeof className;
		Check("keys: enumerated", RegistryKeys::Enum_Key(key, index, name, &nameSize, className, &classSize) == 0
			&& nameSize == std::strlen(name));
		std::strcpy(seen[index], name);
	}
	bool const both = (std::strcmp(seen[0], "alpha") == 0 && std::strcmp(seen[1], "Beta") == 0)
		|| (std::strcmp(seen[0], "Beta") == 0 && std::strcmp(seen[1], "alpha") == 0);
	Check("keys: alpha and Beta", both);
	unsigned nameSize = 3;
	Check("keys: a name too long", RegistryKeys::Enum_Key(key, 0, name, &nameSize, nullptr, nullptr) == ERROR_MORE_DATA);
	nameSize = sizeof name;
	Check("keys: no more", RegistryKeys::Enum_Key(key, 2, name, &nameSize, nullptr, nullptr) == ERROR_NO_MORE_ITEMS);

	void * inner = nullptr;
	Check("keys: opened below an open key", RegistryKeys::Open_Key(key, "ALPHA", KeyRead, &inner) == 0);
	char text[8] = {};
	unsigned type = 0;
	unsigned size = sizeof text;
	Check("keys: its value", RegistryKeys::Query_Value(inner, "Inner", &type, text, &size) == 0 && type == REG_SZ
		&& size == 3 && std::strcmp(text, "in") == 0);
	size = 1;
	Check("keys: too small", RegistryKeys::Query_Value(inner, "Inner", &type, text, &size) == ERROR_MORE_DATA
		&& size == 3);
	Check("keys: the inner closed", RegistryKeys::Close_Key(inner) == 0);
	Check("keys: a key not there", RegistryKeys::Open_Key(key, "Gamma", KeyRead, &inner) == ERROR_FILE_NOT_FOUND
		&& inner == nullptr);
	Check("keys: closed", RegistryKeys::Close_Key(key) == 0);
}

#else

void TestHost()
{
	void * key = reinterpret_cast<void *>(1);
	Check("host: no registry", Platform::Registry_Open_Key(CurrentUser, TestKey, KeyRead, &key) == 2 && key == nullptr);
	Check("host: no value", !Platform::Registry_Has_Value(CurrentUser, TestKey, "Number"));
	key = reinterpret_cast<void *>(1);
	Check("host: no key in the tree", RegistryKeys::Open_Key(RegistryKeys::Root(CurrentUser), TestKey, KeyRead, &key)
		== 2 && key == nullptr);
}

#endif

} // namespace

int main()
{
#ifdef _WIN32
	Make_Test_Key();
	TestTableFirst();
	TestRegistry();
	TestKeyTree();
	Remove_Test_Key();
	HKEY left = nullptr;
	Check("registry: the test key removed", ::RegOpenKeyExA(HKEY_CURRENT_USER, TestKey, 0, KEY_READ, &left)
		== ERROR_FILE_NOT_FOUND);
#else
	TestTableFirst();
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
