#include "file/cdfileclass.h"

#include <cstring>

CDFileClass::SearchPath * CDFileClass::First = nullptr;

// gamemd 0x47AA30 CDFileClass::CDFileClass()
CDFileClass::CDFileClass()
	: BufferIOFileClass()
{
	IsDisabled = false;
}

// gamemd 0x47AE10 CDFileClass::SetFileName(const char*)
char const * CDFileClass::SetFileName(char const * fileName)
{
	BufferIOFileClass::SetFileName(fileName);
	if (IsDisabled || First == nullptr || BufferIOFileClass::Exists(false)) {
		return GetFileName(); // slot 1
	}
	for (SearchPath const * path = First; path != nullptr; path = path->Next) {
		char candidate[260];
		std::strncpy(candidate, path->Path, sizeof(candidate) - 1);
		candidate[sizeof(candidate) - 1] = '\0';
		std::strncat(candidate, fileName, sizeof(candidate) - 1 - std::strlen(candidate));
		BufferIOFileClass::SetFileName(candidate);
		if (BufferIOFileClass::Exists(false)) {
			return GetFileName();
		}
	}
	BufferIOFileClass::SetFileName(fileName);
	return GetFileName();
}
