#include "platform/registry.h"

#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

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

constexpr long Success = 0;
constexpr long NotFound = 2;
constexpr long MoreData = 234;
constexpr long InvalidHandle = 6;

} // namespace

long Registry_Open_Key(unsigned root, char const * path, unsigned access, void ** key)
{
	(void)access;
	auto const found = Values().find({root, Upper(path)});
	if (found == Values().end()) {
		if (key != nullptr) {
			*key = nullptr;
		}
		return NotFound;
	}
	if (key != nullptr) {
		*key = &found->second;
	}
	return Success;
}

long Registry_Query_Value(void * key, char const * name, unsigned * type, void * data, unsigned * size)
{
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
	if (key == nullptr) {
		return InvalidHandle;
	}
	return static_cast<Key *>(key)->erase(Upper(name)) != 0 ? Success : NotFound;
}

long Registry_Close_Key(void * key)
{
	return key != nullptr ? Success : InvalidHandle;
}

void Registry_Set_Value(unsigned root, char const * path, char const * name, unsigned type, void const * data,
	unsigned size)
{
	Value & value = Values()[{root, Upper(path)}][Upper(name)];
	value.Type = type;
	unsigned char const * const bytes = static_cast<unsigned char const *>(data);
	value.Bytes.assign(bytes, bytes + size);
}

bool Registry_Has_Value(unsigned root, char const * path, char const * name)
{
	auto const found = Values().find({root, Upper(path)});
	return found != Values().end() && found->second.count(Upper(name)) != 0;
}

void Registry_Clear()
{
	Values().clear();
}

} // namespace Platform
