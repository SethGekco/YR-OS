#include "runtime/wstring.h"

#include <cstring>

namespace {

// Zero-initialized storage at 0x889F64 / 0x887734 in the original: the
// empty string handed out for a null buffer.
char const EmptyNarrow[1] = {0};
WideChar const EmptyWide[1] = {0};

} // namespace

// gamemd 0x7B4620 Wstring::Wstring()
Wstring::Wstring()
{
	Buffer = nullptr;
}

// gamemd 0x7B4630 Wstring::Wstring(char const * text)
Wstring::Wstring(char const * text)
{
	Buffer = nullptr;
	std::size_t size = text != nullptr ? std::strlen(text) + 1 : 1;
	Buffer = new char[size];
	Buffer[0] = 0;
	if (text != nullptr) {
		std::strcpy(Buffer, text);
	}
}

// gamemd 0x7B4690 Wstring::Wstring(Wstring const & other)
Wstring::Wstring(Wstring const & other)
{
	Buffer = nullptr;
	if (other.Buffer != nullptr) {
		Buffer = new char[std::strlen(other.Buffer) + 1];
		std::strcpy(Buffer, other.Buffer);
	}
}

// gamemd 0x7B46F0 Wstring::~Wstring()
// Not a ledger leaf: its only callee is the runtime's operator delete. Taken
// along because the class cannot be used without it.
Wstring::~Wstring()
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
}

// gamemd 0x7B4710
// Wstring::operator==(char const *) const (the ledger regex does not take = or !)
bool Wstring::operator==(char const * text) const
{
	if (Buffer == nullptr && text == nullptr) {
		return true;
	}
	if (Buffer == nullptr || text == nullptr) {
		return false;
	}
	// Compared as unsigned bytes, two at a time in the original.
	return std::strcmp(Buffer, text) == 0;
}

// gamemd 0x7B4780
// Wstring::operator==(Wstring const &) const (the ledger regex does not take = or !)
bool Wstring::operator==(Wstring const & other) const
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return true;
	}
	if (Buffer == nullptr || other.Buffer == nullptr) {
		return false;
	}
	return std::strcmp(Buffer, other.Buffer) == 0;
}

// gamemd 0x7B47F0
// Wstring::operator!=(char const *) const (the ledger regex does not take = or !)
bool Wstring::operator!=(char const * text) const
{
	if (Buffer == nullptr && text == nullptr) {
		return false;
	}
	if (Buffer == nullptr || text == nullptr) {
		return true;
	}
	return std::strcmp(Buffer, text) != 0;
}

// gamemd 0x7B5400 Wstring::PeekBuffer() const
// 0x7B5400 and 0x7B5440 are byte-for-byte the same; which is the const
// overload is a guess.
char const * Wstring::PeekBuffer() const
{
	return Buffer != nullptr ? Buffer : EmptyNarrow;
}

// gamemd 0x7B5440 Wstring::PeekBuffer()
char * Wstring::PeekBuffer()
{
	// The original returns a pointer into writable zeroed storage for the
	// null case; writing through it would corrupt the shared empty string.
	return Buffer != nullptr ? Buffer : const_cast<char *>(EmptyNarrow);
}

// gamemd 0x7B54B0 Wstring::Length() const
std::size_t Wstring::Length() const
{
	if (Buffer == nullptr) {
		return 0;
	}
	return std::strlen(Buffer);
}

// gamemd 0x7B66C0 WideWstring::WideWstring()
WideWstring::WideWstring()
{
	Buffer = nullptr;
}

// gamemd 0x7B6760 WideWstring::~WideWstring()
// Not a ledger leaf, see Wstring::~Wstring.
WideWstring::~WideWstring()
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
}

// gamemd 0x7B7100 WideWstring::PeekBuffer() const
WideChar const * WideWstring::PeekBuffer() const
{
	return Buffer != nullptr ? Buffer : EmptyWide;
}

// gamemd 0x7B7140 WideWstring::PeekBuffer()
WideChar * WideWstring::PeekBuffer()
{
	return Buffer != nullptr ? Buffer : const_cast<WideChar *>(EmptyWide);
}
