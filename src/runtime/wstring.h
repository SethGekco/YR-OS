#pragma once

#include "core/basicstructures.h"

#include <cstddef>

// The game's simple heap-owned string: one pointer to a NUL-terminated
// buffer, or null. Names from YRpp's Wstring.h (Wstring_base<char>); the
// methods below are converted from gamemd 0x7B4620-0x7B54B0.
class Wstring
{
public:
	Wstring();                               // null string
	explicit Wstring(char const * text);     // copy of `text`; "" for null
	Wstring(Wstring const & other);          // copy; null stays null
	~Wstring();

	// Not converted here (gamemd 0x7B48D0 / 0x7B4940 are not leaves); deleted
	// so the compiler cannot generate a pointer copy.
	Wstring & operator=(Wstring const &) = delete;

	// Two null strings are equal; a null string equals nothing else.
	bool operator==(char const * text) const;
	bool operator==(Wstring const & other) const;
	bool operator!=(char const * text) const;

	// The buffer, or "" when null.
	char const * PeekBuffer() const;
	char * PeekBuffer();

	// strlen of the buffer, 0 when null.
	std::size_t Length() const;

	char * Buffer;  // +0x00
};

// The 16-bit-character counterpart (Wstring_base<wchar_t> in YRpp).
class WideWstring
{
public:
	WideWstring();
	~WideWstring();

	WideWstring(WideWstring const &) = delete;
	WideWstring & operator=(WideWstring const &) = delete;

	// The buffer, or u"" when null.
	WideChar const * PeekBuffer() const;
	WideChar * PeekBuffer();

	WideChar * Buffer;  // +0x00
};
