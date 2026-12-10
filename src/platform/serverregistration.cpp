#include "platform/serverregistration.h"

#include "platform/comsystem.h"
#include "platform/registry.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

long (*Platform::RegistryCreateKeyHandler)(unsigned, char const *, unsigned, void **) = nullptr;
long (*Platform::RegistryWriteValueHandler)(void *, char const *, unsigned, void const *, unsigned) = nullptr;
long (*Platform::LoadTypeLibHandler)(WideChar const *, ITypeLib **) = nullptr;

namespace {

constexpr long Success = 0;
constexpr long InvalidHandle = 6;

// A created key: its root and path as given (registry.h's table compares
// them without case).
struct CreatedKey
{
	unsigned Root = 0;
	std::string Path;
};

// A key's path without case and without trailing backslashes (the system
// takes a path that ends in one as the key without it), as registry.cpp's
// table holds it.
std::string Upper(char const * text)
{
	std::string result = text;
	for (char & c : result) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	while (!result.empty() && result.back() == '\\') {
		result.pop_back();
	}
	return result;
}

// By root and upper-cased path; the map's nodes keep their addresses, so a
// key's handle is the address of its record.
std::map<std::pair<unsigned, std::string>, CreatedKey> & Created()
{
	static std::map<std::pair<unsigned, std::string>, CreatedKey> created;
	return created;
}

#ifdef _WIN32

HKEY Native_Root(unsigned root)
{
	return reinterpret_cast<HKEY>(static_cast<std::uintptr_t>(root));
}

// The type library LoadTypeLib gave, behind the shim's ITypeLib (the
// game only releases it).
class SystemTypeLib final : public Platform::ITypeLib
{
public:
	explicit SystemTypeLib(void * library) : Library(library) {}

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		if (out != nullptr) {
			*out = nullptr;
		}
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}

	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		return ++References;
	}

	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			Platform::ComSystem::Release(Library);
			delete this;
		}
		return left;
	}

private:
	void * Library;
	unsigned long References = 1;
};

#endif

} // namespace

long Platform::Registry_Create_Key(unsigned root, char const * path, unsigned access, void ** key)
{
	if (RegistryCreateKeyHandler != nullptr) {
		return RegistryCreateKeyHandler(root, path, access, key);
	}
#ifdef _WIN32
	if (key == nullptr) {
		return InvalidHandle;
	}
	HKEY made = nullptr;
	LONG const result = ::RegCreateKeyExA(Native_Root(root), path, 0, nullptr, 0, access, nullptr, &made, nullptr); // 0x7E1018
	*key = result == ERROR_SUCCESS ? made : nullptr;
	return result;
#endif
	if (path == nullptr || key == nullptr) {
		return InvalidHandle;
	}
	CreatedKey & record = Created()[{root, Upper(path)}];
	record.Root = root;
	record.Path = path;
	*key = &record;
	return Success;
}

long Platform::Registry_Write_Value(void * key, char const * name, unsigned type, void const * data, unsigned size)
{
	if (RegistryWriteValueHandler != nullptr) {
		return RegistryWriteValueHandler(key, name, type, data, size);
	}
#ifdef _WIN32
	return ::RegSetValueExA(static_cast<HKEY>(key), name, 0, type, static_cast<BYTE const *>(data), size); // 0x7E1014
#endif
	for (auto & entry : Created()) {
		if (&entry.second == key) {
			Registry_Set_Value(entry.second.Root, entry.second.Path.c_str(), name != nullptr ? name : "", type, data,
				size);
			return Success;
		}
	}
	return InvalidHandle;
}

bool Platform::Registry_Key_Created(unsigned root, char const * path)
{
#ifdef _WIN32
	// Whether the system's key is there.
	HKEY opened = nullptr;
	if (path == nullptr || ::RegOpenKeyExA(Native_Root(root), path, 0, KEY_READ, &opened) != ERROR_SUCCESS) {
		return false;
	}
	::RegCloseKey(opened);
	return true;
#endif
	return path != nullptr && Created().count({root, Upper(path)}) != 0;
}

void Platform::Registry_Clear_Created()
{
	Created().clear();
}

int Platform::String_From_GUID(ClassID const & id, WideChar * out, int capacity)
{
#ifdef _WIN32
	return ComSystem::String_From_GUID(id, out, capacity); // 0x7E15E0
#endif
	if (out == nullptr || capacity < 39) {
		return 0;
	}
	static char const digits[] = "0123456789ABCDEF";
	int at = 0;
	auto const put = [&](unsigned value, int count) {
		for (int shift = (count - 1) * 4; shift >= 0; shift -= 4) {
			out[at++] = static_cast<WideChar>(digits[(value >> shift) & 0xF]);
		}
	};
	out[at++] = u'{';
	put(id.Data1, 8);
	out[at++] = u'-';
	put(id.Data2, 4);
	out[at++] = u'-';
	put(id.Data3, 4);
	out[at++] = u'-';
	put(id.Data4[0], 2);
	put(id.Data4[1], 2);
	out[at++] = u'-';
	for (int i = 2; i < 8; ++i) {
		put(id.Data4[i], 2);
	}
	out[at++] = u'}';
	out[at++] = 0;
	return at;
}

long Platform::Load_Type_Lib(WideChar const * file, ITypeLib ** library)
{
	if (LoadTypeLibHandler != nullptr) {
		return LoadTypeLibHandler(file, library);
	}
#ifdef _WIN32
	void * loaded = nullptr;
	long const result = ComSystem::Load_Type_Lib(file, &loaded); // 0x7E1360
	if (static_cast<int>(result) >= 0 && loaded != nullptr && library != nullptr) {
		*library = new SystemTypeLib(loaded);
	}
	return result;
#endif
	return static_cast<long>(0x80029C4Au); // TYPE_E_CANTLOADLIBRARY
}

long (*Platform::RegistryDeleteKeyHandler)(unsigned, char const *) = nullptr;

long Platform::Registry_Delete_Key(unsigned root, char const * path)
{
	if (RegistryDeleteKeyHandler != nullptr) {
		return RegistryDeleteKeyHandler(root, path);
	}
#ifdef _WIN32
	return ::RegDeleteKeyA(Native_Root(root), path); // 0x7E1020
#endif
	if (path == nullptr || Created().erase({root, Upper(path)}) == 0) {
		return 2; // ERROR_FILE_NOT_FOUND
	}
	return Success;
}
