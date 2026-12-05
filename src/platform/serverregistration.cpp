#include "platform/serverregistration.h"

#include "platform/registry.h"

#include <map>
#include <string>
#include <utility>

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

std::string Upper(char const * text)
{
	std::string result = text;
	for (char & c : result) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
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

} // namespace

long Platform::Registry_Create_Key(unsigned root, char const * path, unsigned access, void ** key)
{
	if (RegistryCreateKeyHandler != nullptr) {
		return RegistryCreateKeyHandler(root, path, access, key);
	}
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
	return path != nullptr && Created().count({root, Upper(path)}) != 0;
}

void Platform::Registry_Clear_Created()
{
	Created().clear();
}

int Platform::String_From_GUID(ClassID const & id, WideChar * out, int capacity)
{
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
	return static_cast<long>(0x80029C4Au); // TYPE_E_CANTLOADLIBRARY
}

long (*Platform::RegistryDeleteKeyHandler)(unsigned, char const *) = nullptr;

long Platform::Registry_Delete_Key(unsigned root, char const * path)
{
	if (RegistryDeleteKeyHandler != nullptr) {
		return RegistryDeleteKeyHandler(root, path);
	}
	if (path == nullptr || Created().erase({root, Upper(path)}) == 0) {
		return 2; // ERROR_FILE_NOT_FOUND
	}
	return Success;
}
