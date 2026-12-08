#include "platform/registry.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

namespace {

struct Value
{
	unsigned Type = 0;
	std::vector<unsigned char> Bytes;
};

// Root and path (Windows compares key names without regard to case; the
// path is kept upper-cased) to the values by name (likewise).
using Key = std::map<std::string, Value>;
using Table = std::map<std::pair<unsigned, std::string>, Key>;

Table & Values()
{
	static Table table;
	return table;
}

std::string Upper(char const * text)
{
	std::string result = text != nullptr ? text : "";
	for (char & c : result) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return result;
}

// A key's path as the table holds it: without case and without trailing
// backslashes (the system opens a path that ends in one, as the
// executable's WOLAPI key does, as the key without it).
std::string Key_Path(char const * path)
{
	std::string result = Upper(path);
	while (!result.empty() && result.back() == '\\') {
		result.pop_back();
	}
	return result;
}

constexpr long Success = 0;
constexpr long NotFound = 2;
constexpr long MoreData = 234;
constexpr long InvalidHandle = 6;

#ifdef _WIN32

// The keys the table handed out; any other handle is the system's.
std::set<void *> & Table_Handles()
{
	static std::set<void *> handles;
	return handles;
}

bool From_Table(void * key)
{
	return Table_Handles().count(key) != 0;
}

HKEY Native(void * key)
{
	return static_cast<HKEY>(key);
}

HKEY Native_Root(unsigned root)
{
	return reinterpret_cast<HKEY>(static_cast<std::uintptr_t>(root));
}

// RegQueryValueExA (0x7E1008) with the shim's words; the type and size
// are given back when the call gives them (found, or too big).
long Query_Native(HKEY key, char const * name, unsigned * type, void * data, unsigned * size)
{
	DWORD kind = 0;
	DWORD length = size != nullptr ? *size : 0;
	LONG const result = ::RegQueryValueExA(key, name, nullptr, type != nullptr ? &kind : nullptr,
		static_cast<BYTE *>(data), size != nullptr ? &length : nullptr);
	if (result == ERROR_SUCCESS || result == ERROR_MORE_DATA) {
		if (type != nullptr) {
			*type = kind;
		}
		if (size != nullptr) {
			*size = length;
		}
	}
	return result;
}

#endif

} // namespace

long Registry_Open_Key(unsigned root, char const * path, unsigned access, void ** key)
{
	(void)access;
	auto const found = Values().find({root, Key_Path(path)});
	if (found == Values().end()) {
#ifdef _WIN32
		HKEY opened = nullptr;
		LONG const result = ::RegOpenKeyExA(Native_Root(root), path, 0, access, &opened); // 0x7E100C
		if (key != nullptr) {
			*key = result == ERROR_SUCCESS ? opened : nullptr;
		} else if (result == ERROR_SUCCESS) {
			::RegCloseKey(opened);
		}
		return result;
#else
		if (key != nullptr) {
			*key = nullptr;
		}
		return NotFound;
#endif
	}
#ifdef _WIN32
	Table_Handles().insert(&found->second);
#endif
	if (key != nullptr) {
		*key = &found->second;
	}
	return Success;
}

long Registry_Query_Value(void * key, char const * name, unsigned * type, void * data, unsigned * size)
{
#ifdef _WIN32
	if (!From_Table(key)) {
		return Query_Native(Native(key), name, type, data, size);
	}
#endif
	if (key == nullptr) {
		return InvalidHandle;
	}
	Key const & values = *static_cast<Key *>(key);
	auto const found = values.find(Upper(name));
	if (found == values.end()) {
		return NotFound;
	}
	if (type != nullptr) {
		*type = found->second.Type;
	}
	unsigned const length = static_cast<unsigned>(found->second.Bytes.size());
	if (size == nullptr) {
		return Success;
	}
	unsigned const room = *size;
	*size = length;
	if (data == nullptr) {
		return Success;
	}
	if (length > room) {
		return MoreData;
	}
	if (length != 0) {
		std::memcpy(data, found->second.Bytes.data(), length);
	}
	return Success;
}

long Registry_Delete_Value(void * key, char const * name)
{
#ifdef _WIN32
	if (!From_Table(key)) {
		return ::RegDeleteValueA(Native(key), name); // 0x7E1010
	}
#endif
	if (key == nullptr) {
		return InvalidHandle;
	}
	return static_cast<Key *>(key)->erase(Upper(name)) != 0 ? Success : NotFound;
}

long Registry_Close_Key(void * key)
{
#ifdef _WIN32
	if (!From_Table(key)) {
		return ::RegCloseKey(Native(key)); // 0x7E1004
	}
#endif
	return key != nullptr ? Success : InvalidHandle;
}

void Registry_Set_Value(unsigned root, char const * path, char const * name, unsigned type, void const * data,
	unsigned size)
{
	Value & value = Values()[{root, Key_Path(path)}][Upper(name)];
	value.Type = type;
	unsigned char const * const bytes = static_cast<unsigned char const *>(data);
	value.Bytes.assign(bytes, bytes + size);
}

bool Registry_Has_Value(unsigned root, char const * path, char const * name)
{
	auto const found = Values().find({root, Key_Path(path)});
	if (found != Values().end() && found->second.count(Upper(name)) != 0) {
		return true;
	}
#ifdef _WIN32
	HKEY key = nullptr;
	if (::RegOpenKeyExA(Native_Root(root), path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
		return false;
	}
	bool const there = ::RegQueryValueExA(key, name, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
	::RegCloseKey(key);
	return there;
#else
	return false;
#endif
}

void Registry_Clear()
{
#ifdef _WIN32
	Table_Handles().clear();
#endif
	Values().clear();
}

} // namespace Platform
