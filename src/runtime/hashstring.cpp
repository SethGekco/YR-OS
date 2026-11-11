#include "runtime/hashstring.h"

#include <cctype>
#include <cstring>

namespace {

// The executable's unbounded strcpy into the 0x100 bytes of a key. A text
// of 256 characters or more overran the key there; here it is cut to 255
// (deliberate: the write past the buffer is dropped).
void Copy_Text(char * to, char const * from)
{
	std::strncpy(to, from, 0xFF);
	to[0xFF] = '\0';
}

} // namespace

// gamemd 0x4F4C30 HashString::HashString(char const *) (?)
HashString::HashString(char const * text)
{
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
