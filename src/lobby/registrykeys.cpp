// The lobby pass's registry key tree (lobby/registrykeys.h): a platform
// shim, not a conversion.

#include "lobby/registrykeys.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace RegistryKeys {

namespace {

struct Value
{
	unsigned Type = 0;
	std::vector<unsigned char> Bytes;
};

struct Node
{
	std::string Name; // as it was given
	// By upper-cased name (Windows compares and orders key names without
	// regard to case).
	std::map<std::string, std::unique_ptr<Node>> Children;
	std::map<std::string, Value> Values;
};

struct Handle
{
	Node * Key;
};

std::map<unsigned, Node> & Roots()
{
	static std::map<unsigned, Node> roots;
	return roots;
}

std::set<Handle *> & Handles()
{
	static std::set<Handle *> handles;
	return handles;
}

constexpr long Success = 0;
constexpr long NotFound = 2;
constexpr long InvalidHandle = 6;
constexpr long MoreData = 234;
constexpr long NoMoreItems = 259;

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

bool Is_Root(void * key)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(key);
	return value >= 0x80000000u && value <= 0x80000006u;
}

// The key a handle names, null for an invalid one.
Node * Resolve(void * key)
{
	if (key == nullptr) {
		return nullptr;
	}
	if (Is_Root(key)) {
		return &Roots()[static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key))];
	}
	Handle * const handle = static_cast<Handle *>(key);
	return Handles().count(handle) != 0 ? handle->Key : nullptr;
}

std::vector<std::string> Parts(char const * path)
{
	std::vector<std::string> parts;
	std::string part;
	for (char const * c = path != nullptr ? path : ""; *c != 0; ++c) {
		if (*c == '\\') {
			if (!part.empty()) {
				parts.push_back(part);
			}
			part.clear();
		} else {
			part += *c;
		}
	}
	if (!part.empty()) {
		parts.push_back(part);
	}
	return parts;
}

Node * Make(unsigned root, char const * path)
{
	Node * node = &Roots()[root];
	for (std::string const & part : Parts(path)) {
		std::unique_ptr<Node> & child = node->Children[Upper(part.c_str())];
		if (child == nullptr) {
			child = std::make_unique<Node>();
			child->Name = part;
		}
		node = child.get();
	}
	return node;
}

} // namespace

void * Root(unsigned root)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(root));
}

long Open_Key(void * key, char const * path, unsigned access, void ** result)
{
	(void)access;
	if (result != nullptr) {
		*result = nullptr;
	}
	Node * node = Resolve(key);
	if (node == nullptr) {
		return InvalidHandle;
	}
	for (std::string const & part : Parts(path)) {
		auto const found = node->Children.find(Upper(part.c_str()));
		if (found == node->Children.end()) {
			return NotFound;
		}
		node = found->second.get();
	}
	Handle * const handle = new Handle{node};
	Handles().insert(handle);
	if (result != nullptr) {
		*result = handle;
	}
	return Success;
}

long Query_Info_Key(void * key, char * className, unsigned * classSize, unsigned * subKeys,
	unsigned * maxSubKeyLength, unsigned * maxClassLength)
{
	Node const * const node = Resolve(key);
	if (node == nullptr) {
		return InvalidHandle;
	}
	if (className != nullptr && classSize != nullptr && *classSize != 0) {
		className[0] = 0;
	}
	if (classSize != nullptr) {
		*classSize = 0;
	}
	unsigned longest = 0;
	for (auto const & child : node->Children) {
		if (child.second->Name.size() > longest) {
			longest = static_cast<unsigned>(child.second->Name.size());
		}
	}
	if (subKeys != nullptr) {
		*subKeys = static_cast<unsigned>(node->Children.size());
	}
	if (maxSubKeyLength != nullptr) {
		*maxSubKeyLength = longest;
	}
	if (maxClassLength != nullptr) {
		*maxClassLength = 0;
	}
	return Success;
}

long Enum_Key(void * key, unsigned index, char * name, unsigned * nameSize, char * className, unsigned * classSize)
{
	Node const * const node = Resolve(key);
	if (node == nullptr) {
		return InvalidHandle;
	}
	if (index >= node->Children.size()) {
		return NoMoreItems;
	}
	auto child = node->Children.begin();
	for (unsigned i = 0; i < index; ++i) {
		++child;
	}
	std::string const & text = child->second->Name;
	if (name == nullptr || nameSize == nullptr || text.size() + 1 > *nameSize) {
		return MoreData;
	}
	std::memcpy(name, text.c_str(), text.size() + 1);
	*nameSize = static_cast<unsigned>(text.size());
	if (className != nullptr && classSize != nullptr && *classSize != 0) {
		className[0] = 0;
	}
	if (classSize != nullptr) {
		*classSize = 0;
	}
	return Success;
}

long Query_Value(void * key, char const * name, unsigned * type, void * data, unsigned * size)
{
	Node const * const node = Resolve(key);
	if (node == nullptr) {
		return InvalidHandle;
	}
	auto const found = node->Values.find(Upper(name));
	if (found == node->Values.end()) {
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

long Close_Key(void * key)
{
	if (key != nullptr && Is_Root(key)) {
		return Success;
	}
	Handle * const handle = static_cast<Handle *>(key);
	if (Handles().erase(handle) == 0) {
		return InvalidHandle;
	}
	delete handle;
	return Success;
}

void Add_Key(unsigned root, char const * path)
{
	Make(root, path);
}

void Set_Value(unsigned root, char const * path, char const * name, unsigned type, void const * data, unsigned size)
{
	Value & value = Make(root, path)->Values[Upper(name)];
	value.Type = type;
	unsigned char const * const bytes = static_cast<unsigned char const *>(data);
	value.Bytes.assign(bytes, bytes + size);
}

void Set_String(unsigned root, char const * path, char const * name, char const * text)
{
	Set_Value(root, path, name, String, text, static_cast<unsigned>(std::strlen(text) + 1));
}

void Clear()
{
	for (Handle * handle : Handles()) {
		delete handle;
	}
	Handles().clear();
	Roots().clear();
}

int Open_Handles()
{
	return static_cast<int>(Handles().size());
}

} // namespace RegistryKeys
