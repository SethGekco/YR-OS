#include "file/ccfileclass.h"

#include "mix/mixfileclass.h"

// gamemd 0x4739F0 CCFileClass::CCFileClass(const char*)
CCFileClass::CCFileClass(char const * fileName)
	: CDFileClass()
	, Buffer(nullptr, 0)
	, Position(0)
	, Availablility(0)
{
	// A direct call of CDFileClass's body, not through the vtable.
	CDFileClass::SetFileName(fileName);
}

// gamemd 0x473FC0 CCFileClass::SetFileName(const char*)
char const * CCFileClass::SetFileName(char const * fileName)
{
	Availablility = 0;
	return CDFileClass::SetFileName(fileName);
}

// gamemd 0x473C50 CCFileClass::Exists(bool)
bool CCFileClass::Exists(bool writeShared)
{
	(void)writeShared; // not read
	if (Availablility == 1) {
		return true;
	}
	if (HasHandle()) { // slot 6
		Availablility = 1;
		return true;
	}
	if (MixFileClass::Offset(GetFileName(), nullptr, nullptr, nullptr, nullptr)) { // slot 1
		Availablility = 1;
		return true;
	}
	if (BufferIOFileClass::Exists(false)) {
		Availablility = 1;
		return true;
	}
	Availablility = 2;
	return false;
}

// gamemd 0x473CD0 CCFileClass::HasHandle()
bool CCFileClass::HasHandle() const
{
	if (Buffer.Block != nullptr) {
		return true;
	}
	return BufferIOFileClass::HasHandle();
}

// gamemd 0x473C00 CCFileClass::GetFileSize()
int CCFileClass::GetFileSize()
{
	if (Buffer.Block != nullptr) {
		return Buffer.Size;
	}
	if (!BufferIOFileClass::Exists(false)) {
		int length = 0;
		MixFileClass::Offset(GetFileName(), nullptr, nullptr, nullptr, &length); // slot 1
		return length;
	}
	return BufferIOFileClass::GetFileSize();
}

// gamemd 0x401980 CCFileClass::OpenEx(const char*, FileAccessMode)
bool CCFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	SetFileName(fileName); // slot 2
	return Open(access);   // slot 7
}
