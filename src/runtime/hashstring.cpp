#include "runtime/hashstring.h"

#include "runtime/fixes.h"

#include <cctype>
#include <cstring>

namespace {

// The executable's strcpy in line into the 0x100 bytes of a key: a text of
// 256 characters or more runs past the key (FIX HashStringKeyBound, at the
// constructor, cuts it to 255).
void Copy_Text(char * to, char const * from)
{
	if constexpr (Fixes::Enabled) {
		std::strncpy(to, from, 0xFF);
		to[0xFF] = '\0';
		return;
	}
	std::strcpy(to, from);
}

} // namespace

// gamemd 0x4F4C30 HashString::HashString(char const *) (?)
HashString::HashString(char const * text)
{
	// FIX HashStringKeyBound: the executable copies a text of any length
	// into the 0x100 bytes of the key (strcpy in line, here and in the copy
	// constructor 0x4F4C70 and operator= 0x4F4CB0), a longer one running
	// past it; this cuts it at 255 characters (Copy_Text).
	Copy_Text(Text, text);
	// _strupr 0x7DCFC4.
	for (char * p = Text; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
}

// gamemd 0x4F4C70 HashString::HashString(HashString const &) (?)
HashString::HashString(HashString const & other)
{
	Copy_Text(Text, other.Text);
}

// gamemd 0x4F4CB0 HashString::operator=(HashString const &) (?)
HashString & HashString::operator=(HashString const & other)
{
	// No self-assignment test in the original (a strcpy onto itself).
	if (this != &other) {
		Copy_Text(Text, other.Text);
	}
	return *this;
}

// gamemd 0x4F4CA0 HashString::IsEmpty() const (?)
bool HashString::IsEmpty() const
{
	return Text[0] == '\0';
}

// gamemd 0x4F4CE0 HashString::operator==(HashString const &) const (?)
bool HashString::operator==(HashString const & other) const
{
	return std::strcmp(Text, other.Text) == 0;
}

// gamemd 0x4F4D30 HashString::operator!=(HashString const &) const (?)
bool HashString::operator!=(HashString const & other) const
{
	return std::strcmp(Text, other.Text) != 0;
}
