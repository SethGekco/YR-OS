// The automation server's registration shim on Windows (wave 28d,
// platform/serverregistration.h): RegCreateKeyExA, RegSetValueExA and
// RegDeleteKeyA only under HKEY_CURRENT_USER\Software\OpenYR-RE-test
// (made and removed here), StringFromGUID2 and LoadTypeLib, each checked
// against what the API answers directly or the key it leaves. On the
// host the shim's own key table. Expected values by hand.
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "w28d_common.h"

#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ole2.h>
#include <oleauto.h>
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

constexpr unsigned CurrentUser = 0x80000001u;
constexpr char const TestKey[] = "Software\\OpenYR-RE-test\\w28d";
ClassID const Id{0x9B5A6E20u, 0x28D0, 0x4D28, {0x8D, 0x00, 0x57, 0x28, 0xD0, 0x0C, 0x0E, 0x02}};

void TestKeys()
{
	void * key = nullptr;
	Check("create: the key", Platform::Registry_Create_Key(CurrentUser, TestKey, Platform::RegistryAllAccess, &key) == 0
		&& key != nullptr);
	Check("write: the default value", Platform::Registry_Write_Value(key, nullptr, Platform::RegistryString, "w28d", 5) == 0);
	Check("closed", Platform::Registry_Close_Key(key) == 0);
	Check("created: there", Platform::Registry_Key_Created(CurrentUser, TestKey));
#ifdef _WIN32
	HKEY opened = nullptr;
	char value[16] = {};
	DWORD size = sizeof value;
	DWORD type = 0;
	Check("write: the system's value", ::RegOpenKeyExA(HKEY_CURRENT_USER, TestKey, 0, KEY_READ, &opened) == ERROR_SUCCESS
		&& ::RegQueryValueExA(opened, nullptr, nullptr, &type, reinterpret_cast<BYTE *>(value), &size) == ERROR_SUCCESS
		&& type == REG_SZ && size == 5 && std::strcmp(value, "w28d") == 0);
	if (opened != nullptr) {
		::RegCloseKey(opened);
	}
#endif
	Check("delete: the key", Platform::Registry_Delete_Key(CurrentUser, TestKey) == 0
		&& !Platform::Registry_Key_Created(CurrentUser, TestKey));
	Check("delete: a missing key", Platform::Registry_Delete_Key(CurrentUser, TestKey) == 2 + Mutate);
#ifdef _WIN32
	::RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\OpenYR-RE-test"); // only when empty
#endif
	Platform::Registry_Clear_Created();
	Platform::Registry_Clear();
}

void TestGuidText()
{
	WideChar text[40] = {};
	int const units = Platform::String_From_GUID(Id, text, 40);
	std::u16string const expected = u"{9B5A6E20-28D0-4D28-8D00-5728D00C0E02}";
	Check("StringFromGUID2: the text", units == 39 && expected == text);
	Check("StringFromGUID2: too short", Platform::String_From_GUID(Id, text, 38) == 0);
#ifdef _WIN32
	OLECHAR direct[40] = {};
	Check("StringFromGUID2: the system's", ::StringFromGUID2(*reinterpret_cast<GUID const *>(&Id), direct, 40) == units
		&& std::memcmp(direct, text, 39 * 2) == 0);
#endif
}

#ifdef _WIN32

void TestTypeLibrary()
{
	char system[MAX_PATH];
	::GetSystemDirectoryA(system, sizeof system);
	std::string const path = std::string(system) + "\\stdole2.tlb";
	std::u16string const file(path.begin(), path.end());
	Platform::ITypeLib * library = nullptr;
	long const loaded = Platform::Load_Type_Lib(file.c_str(), &library);
	ITypeLib * direct = nullptr;
	HRESULT const directLoaded = ::LoadTypeLib(reinterpret_cast<OLECHAR const *>(file.c_str()), &direct);
	Check("LoadTypeLib: as the API", loaded == directLoaded && (loaded != 0 || library != nullptr));
	if (library != nullptr) {
		Check("LoadTypeLib: released", library->Release() == 0);
	}
	if (direct != nullptr) {
		direct->Release();
	}
	Platform::ITypeLib * none = nullptr;
	long const missing = Platform::Load_Type_Lib(u"C:\\openyr-w28d-missing.tlb", &none);
	Check("LoadTypeLib: a missing file", missing < 0 && none == nullptr
		&& missing == ::LoadTypeLib(L"C:\\openyr-w28d-missing.tlb", &direct));
}

#endif

} // namespace

int main()
{
	TestKeys();
	TestGuidText();
#ifdef _WIN32
	TestTypeLibrary();
#endif
	return W28d::Result("w28d_serverregistration_test");
}
