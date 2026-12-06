#include "platform/versionresource.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <cstddef>
#include <cstring>
#endif

namespace Platform {

void (*GetVersionResourceHandler)(VersionResource * resource) = nullptr;

#ifdef _WIN32

namespace {

// One block of a version resource as a 32-bit module keeps it: wLength,
// wValueLength, wType, the key (UTF-16 with its terminator), padding to
// four bytes, the value, padding, the child blocks.
struct Block
{
	std::string Key;
	unsigned char const * Children = nullptr;
	unsigned char const * End = nullptr;
};

unsigned char const * Align(unsigned char const * base, unsigned char const * at)
{
	return base + ((at - base + 3) & ~static_cast<std::ptrdiff_t>(3));
}

unsigned Word_At(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

// The block at `at`, which must end by `limit`; false for a malformed one.
bool Read_Block(unsigned char const * base, unsigned char const * at, unsigned char const * limit, Block & block)
{
	if (limit - at < 6) {
		return false;
	}
	unsigned const length = Word_At(at);
	unsigned const valueLength = Word_At(at + 2);
	unsigned const type = Word_At(at + 4);
	if (length < 6 || static_cast<std::ptrdiff_t>(length) > limit - at) {
		return false;
	}
	block.End = at + length;
	std::wstring key;
	unsigned char const * p = at + 6;
	for (;;) {
		if (block.End - p < 2) {
			return false;
		}
		wchar_t const c = static_cast<wchar_t>(Word_At(p));
		p += 2;
		if (c == 0) {
			break;
		}
		key += c;
	}
	block.Key.clear();
	if (!key.empty()) {
		int const size = ::WideCharToMultiByte(CP_ACP, 0, key.c_str(), static_cast<int>(key.size()), nullptr, 0,
			nullptr, nullptr);
		block.Key.resize(static_cast<std::size_t>(size));
		::WideCharToMultiByte(CP_ACP, 0, key.c_str(), static_cast<int>(key.size()), block.Key.data(), size, nullptr,
			nullptr);
	}
	p = Align(base, p);
	// A text value counts characters, a binary one bytes.
	p += type == 1 ? valueLength * 2 : valueLength;
	p = Align(base, p);
	block.Children = p < block.End ? p : block.End;
	return true;
}

// Every "\StringFileInfo\<table>\<name>" the resource holds, each value
// as VerQueryValueA (0x7E1518) answers it: what the executable's look-up
// finds is there.
void Read_Strings(unsigned char const * data, unsigned size, VersionResource * resource)
{
	unsigned char const * const base = data;
	Block root;
	if (!Read_Block(base, data, data + size, root)) {
		return;
	}
	for (unsigned char const * at = root.Children; at < root.End;) {
		Block info;
		if (!Read_Block(base, at, root.End, info)) {
			return;
		}
		at = Align(base, info.End);
		if (::lstrcmpiA(info.Key.c_str(), "StringFileInfo") != 0) {
			continue;
		}
		for (unsigned char const * t = info.Children; t < info.End;) {
			Block table;
			if (!Read_Block(base, t, info.End, table)) {
				break;
			}
			t = Align(base, table.End);
			for (unsigned char const * v = table.Children; v < table.End;) {
				Block entry;
				if (!Read_Block(base, v, table.End, entry)) {
					break;
				}
				v = Align(base, entry.End);
				std::string const subBlock = "\\StringFileInfo\\" + table.Key + "\\" + entry.Key;
				char * value = nullptr;
				UINT length = 0;
				std::string text;
				if (::VerQueryValueA(data, subBlock.c_str(), reinterpret_cast<void **>(&value), &length) && length != 0
					&& value != nullptr) {
					text = value;
				}
				resource->Strings.emplace_back(subBlock, text);
			}
		}
	}
}

} // namespace

#endif

void Get_Version_Resource(VersionResource * resource)
{
	if (GetVersionResourceHandler != nullptr) {
		GetVersionResourceHandler(resource);
		return;
	}
	*resource = VersionResource();
#ifdef _WIN32
	// The module at 0xB732F0 is the game's own: null names it.
	char file[0x104];
	if (::GetModuleFileNameA(nullptr, file, sizeof file) == 0) {
		return;
	}
	DWORD unused = 0;
	DWORD const size = ::GetFileVersionInfoSizeA(file, &unused); // 0x7E151C
	if (size == 0) {
		return;
	}
	std::string data(size, '\0');
	if (!::GetFileVersionInfoA(file, 0, size, data.data())) { // 0x7E1520
		return;
	}
	resource->Found = true;
	WORD const * translation = nullptr;
	UINT length = 0;
	if (::VerQueryValueA(data.data(), "\\VarFileInfo\\Translation", reinterpret_cast<void **>(
		const_cast<WORD **>(&translation)), &length) && length >= 4 && translation != nullptr) {
		resource->HasTranslation = true;
		resource->Language = translation[0];
		resource->CodePage = translation[1];
	}
	Read_Strings(reinterpret_cast<unsigned char const *>(data.data()), size, resource);
#endif
}

char const * VersionResource::Find(char const * subBlock) const
{
	for (auto const & entry : Strings) {
		if (entry.first == subBlock) {
			return entry.second.empty() ? nullptr : entry.second.c_str();
		}
	}
	return nullptr;
}

} // namespace Platform
