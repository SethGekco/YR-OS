#include "ini/cciniclass.h"

#include "text/stringtable.h"
#include "text/strtrim.h"

#include <cstring>

// gamemd 0x529160 CCINIClass::ReadStringtableEntry(const char*, const char*, wchar_t*, size_t)
int CCINIClass::ReadStringtableEntry(char const * section, char const * key, WideChar * buffer, std::size_t size)
{
	// The label; the original leaves it uninitialized when a name is null
	// and looks that garbage up. Empty here.
	char label[1024];
	label[0] = '\0';
	if (section != nullptr && key != nullptr) {
		// GetEntry: the section through the pointer-compared cache, then
		// the key, as every reader does it.
		{
			INIEntry * entry = GetEntry(section, key);
			if (entry != nullptr && entry->Value != nullptr) {
				// 1,024 characters copied and the last forced to NUL.
				std::strncpy(label, entry->Value, sizeof(label));
				label[sizeof(label) - 1] = '\0';
				strtrim(label);
			}
		}
	}
	// The debug print's file and line ("D:\ra2mdpost\Ini.CPP", 1858) ride
	// along as in the original.
	WideChar const * text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\Ini.CPP", 0x742);
	// wcsncpy: at most `size` units, zero-padded; then the last unit is
	// forced to NUL (one before the buffer with a size of zero: dropped).
	std::size_t i = 0;
	for (; i < size && text[i] != 0; ++i) {
		buffer[i] = text[i];
	}
	for (; i < size; ++i) {
		buffer[i] = 0;
	}
	if (size != 0) {
		buffer[size - 1] = 0;
	}
	int length = 0;
	while (buffer[length] != 0) {
		++length;
	}
	return length;
}
