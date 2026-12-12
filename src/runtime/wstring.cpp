#include "runtime/wstring.h"

#include "platform/wcsstr.h"
#include "runtime/fixes.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// Zero-initialized storage at 0x889F64 / 0x887734 in the original: the
// empty string handed out for a null buffer.
char const EmptyNarrow[1] = {0}; // 0x889F64
WideChar const EmptyWide[1] = {0}; // 0x887734

// The C runtime's wide string functions (wcslen 0x7CA405, wcscpy 0x7CA489,
// wcscat 0x7CA45F, wcscmp 0x7CA5D3, wcschr 0x7CA8C6, wcsncpy 0x7CA422 in
// ledger/library.tsv) on the game's 16-bit characters; replacements, not
// game functions. Each is marked `// crt NAME` for tools/vc6/translate.py,
// which calls the runtime's in the VC6 copy.
// crt wcslen
std::size_t WideLength(WideChar const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	return n;
}

// crt wcscpy
WideChar * WideCopy(WideChar * dest, WideChar const * source)
{
	WideChar * out = dest;
	while ((*out++ = *source++) != 0) {
	}
	return dest;
}

// crt wcscat
WideChar * WideConcat(WideChar * dest, WideChar const * source)
{
	WideCopy(dest + WideLength(dest), source);
	return dest;
}

// crt wcscmp
int WideCompare(WideChar const * a, WideChar const * b)
{
	while (*a == *b) {
		if (*a == 0) {
			return 0;
		}
		++a;
		++b;
	}
	return *a < *b ? -1 : 1;
}

// crt wcschr
WideChar const * WideFind(WideChar const * text, WideChar ch)
{
	for (;; ++text) {
		if (*text == ch) {
			return text;
		}
		if (*text == 0) {
			return nullptr;
		}
	}
}

// wcsncpy: up to `count` characters, zero-padded.
// crt wcsncpy
void WideCopyN(WideChar * dest, WideChar const * source, std::size_t count)
{
	std::size_t i = 0;
	for (; i < count && source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	for (; i < count; ++i) {
		dest[i] = 0;
	}
}

// A fresh copy of a narrow or wide string.
char * Duplicate(char const * text)
{
	char * copy = new char[std::strlen(text) + 1];
	std::strcpy(copy, text);
	return copy;
}

WideChar * Duplicate(WideChar const * text)
{
	WideChar * copy = new WideChar[WideLength(text) + 1];
	WideCopy(copy, text);
	return copy;
}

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

// gamemd 0x7B6290 Wstring::FromInteger(int value)
// YRpp's name. The routine sets Buffer to null before allocating and never
// frees it (a constructor's shape; as a method on a live string it leaks the
// old buffer, kept). The text is sprintf(buffer, "%d", value) into a 16-byte
// stack buffer.
void Wstring::FromInteger(int value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "%d", value);
	Buffer = nullptr;
	Buffer = Duplicate(text);
}

// gamemd 0x7B6320 Wstring::FromInteger(int value, int leadingZeros)
// As above, with the format built first: sprintf(format, "%%0%dd", zeros)
// then sprintf(buffer, format, value), both into 16-byte stack buffers. A
// width over 15 overruns the text's buffer, as in the original (the format
// always fits).
void Wstring::FromInteger(int value, int leadingZeros)
{
	char format[16];
	std::sprintf(format, "%%0%dd", leadingZeros); // at most 15 bytes
	char text[16];
	if constexpr (Fixes::Enabled) {
		// FIX WstringZeroWidthBound: the executable prints a number wider
		// than 15 characters into its 16-byte stack buffer unbounded (an
		// overrun); this cuts the text to what fits.
		std::snprintf(text, sizeof(text), format, value);
	} else {
		std::sprintf(text, format, value); // unbounded, as in the executable
	}
	Buffer = nullptr;
	Buffer = Duplicate(text);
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

// gamemd 0x7B48D0
// Wstring::operator=(char const *) (the ledger regex does not take =)
Wstring & Wstring::operator=(char const * text)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	std::size_t const size = text != nullptr ? std::strlen(text) + 1 : 1;
	Buffer = new char[size];
	Buffer[0] = 0;
	if (text != nullptr) {
		std::strcpy(Buffer, text);
	}
	return *this;
}

// gamemd 0x7B4940
// Wstring::operator=(Wstring const &) (the ledger regex does not take =)
Wstring & Wstring::operator=(Wstring const & other)
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return *this;
	}
	if (Buffer != nullptr && other.Buffer != nullptr && std::strcmp(Buffer, other.Buffer) == 0) {
		return *this;
	}
	// Quirk: a null other makes this the empty string, not null.
	char const * source = other.Buffer != nullptr ? other.Buffer : EmptyNarrow;
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	Buffer = new char[std::strlen(source) + 1];
	Buffer[0] = 0;
	std::strcpy(Buffer, source);
	return *this;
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

// gamemd 0x7B4860
// Wstring::operator!=(Wstring const &) const (the ledger regex does not take = or !)
bool Wstring::operator!=(Wstring const & other) const
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return false;
	}
	if (Buffer == nullptr || other.Buffer == nullptr) {
		return true;
	}
	return std::strcmp(Buffer, other.Buffer) != 0;
}

namespace {

// The concatenation the four Concat / operator+= bodies share: a block for
// both texts, the old buffer copied in (or an empty string), `text` catted
// on, the old buffer freed. `text` is never null here.
void AppendTo(char *& buffer, char const * text)
{
	std::size_t size = std::strlen(text) + 1;
	if (buffer != nullptr) {
		size += std::strlen(buffer);
	}
	char * block = new char[size];
	if (buffer == nullptr) {
		block[0] = 0;
	} else {
		std::strcpy(block, buffer);
	}
	std::strcat(block, text);
	delete[] buffer;
	buffer = block;
}

} // namespace

// gamemd 0x7B4A10 Wstring::Concat(char const * text)
bool Wstring::Concat(char const * text)
{
	if (text == nullptr) {
		return true;
	}
	AppendTo(Buffer, text);
	return true;
}

// gamemd 0x7B4C20
// Wstring::operator+=(char const *) (the ledger regex does not take + or =)
Wstring & Wstring::operator+=(char const * text)
{
	if (text != nullptr) {
		AppendTo(Buffer, text);
	}
	return *this;
}

// gamemd 0x7B4CD0
// Wstring::operator+=(Wstring const &) (the ledger regex does not take + or =)
Wstring & Wstring::operator+=(Wstring const & other)
{
	// A null other appends the empty string (allocating a fresh buffer).
	AppendTo(Buffer, other.Buffer != nullptr ? other.Buffer : EmptyNarrow);
	return *this;
}

// gamemd 0x7B4DA0
// Wstring::operator+(char const *) const (the ledger regex does not take +)
// The result object arrives on the stack, `text` after it.
Wstring Wstring::operator+(char const * text) const
{
	// A copy of this string (null stays null) has `text` catted on (only
	// when it is not null), and that is copied into the result; the copy
	// is freed.
	Wstring joined(*this);
	if (text != nullptr) {
		AppendTo(joined.Buffer, text);
	}
	Wstring result;
	if (joined.Buffer != nullptr) {
		result.Buffer = Duplicate(joined.Buffer);
	}
	return result;
}

// gamemd 0x7B5020 Wstring::TrimRange(int start, int count)
bool Wstring::TrimRange(int start, int count)
{
	if (Buffer == nullptr) {
		// The original measures a null buffer (a crash); nothing is done.
		return false;
	}
	int const length = static_cast<int>(std::strlen(Buffer));
	if (length < start + count) {
		start = length - count;
	}
	if (start < 0) {
		count += start;
		start = 0;
	}
	if (count < 1) {
		return false;
	}
	char * block = new char[length - count + 1];
	// The removed range is cut out of the old buffer in place (its first
	// and last byte zeroed) and the two halves copied around it.
	Buffer[start] = 0;
	Buffer[start - 1 + count] = 0;
	std::strcpy(block, Buffer);
	std::strcat(block, Buffer + start + count);
	delete[] Buffer;
	Buffer = block;
	return true;
}

// gamemd 0x7B50F0 Wstring::RemoveCharacter(char ch)
bool Wstring::RemoveCharacter(char ch)
{
	if (Buffer == nullptr) {
		return false;
	}
	if (ch == 0) {
		// strchr finds the terminator and the original then moves a
		// negative byte count (a crash); nothing is done.
		return false;
	}
	int length = static_cast<int>(std::strlen(Buffer));
	char * found = std::strchr(Buffer, ch);
	if (found == nullptr) {
		return false;
	}
	do {
		// The tail after the character slides down one; the terminator is
		// then placed by hand.
		std::memmove(found, found + 1, static_cast<std::size_t>(length - static_cast<int>(found - Buffer) - 1));
		--length;
		Buffer[length] = 0;
		found = std::strchr(Buffer, ch);
	} while (found != nullptr);
	// The buffer is reallocated to the shorter text.
	char * block = Duplicate(Buffer);
	delete[] Buffer;
	Buffer = block;
	return true;
}

// gamemd 0x7B51B0 Wstring::RemoveSpaces()
void Wstring::RemoveSpaces()
{
	RemoveCharacter(' ');
	RemoveCharacter('\t');
}

// gamemd 0x7B51D0 Wstring::TrimToFirstDifference(Wstring const & other)
void Wstring::TrimToFirstDifference(Wstring const & other)
{
	int i = 0;
	for (;;) {
		int const length = Buffer != nullptr ? static_cast<int>(std::strlen(Buffer)) : 0;
		if (length <= i) {
			break;
		}
		char const * set = other.Buffer != nullptr ? other.Buffer : EmptyNarrow;
		if (std::strchr(set, Buffer[i]) == nullptr) {
			break;
		}
		++i;
	}
	if (i > 0) {
		TrimRange(0, i);
	}
}

// gamemd 0x7B5230 Wstring::TrimTrailingCharacters(Wstring const & other)
// (?) named by behavior
void Wstring::TrimTrailingCharacters(Wstring const & other)
{
	std::size_t count = Buffer != nullptr ? std::strlen(Buffer) : 0;
	while (count != 0) {
		char const * set = other.Buffer != nullptr ? other.Buffer : EmptyNarrow;
		if (std::strchr(set, Buffer[count - 1]) == nullptr) {
			break;
		}
		--count;
	}
	// The first `count` characters go through a temporary (strncpy into a
	// block of count + 1) and are then assigned back; a null string
	// becomes "".
	char const * source = Buffer != nullptr ? Buffer : EmptyNarrow;
	char * temp = new char[count + 1];
	temp[0] = 0;
	std::strncpy(temp, source, count);
	temp[count] = 0;
	*this = temp;
	delete[] temp;
}

// gamemd 0x7B5340 Wstring::ReleaseBuffer()
void Wstring::ReleaseBuffer()
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
}

// gamemd 0x7B5360 Wstring::Reverse(int size)
// YRpp's name, see the header.
void Wstring::Reverse(int size)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	if (size >= 0) {
		Buffer = new char[size];
		std::memset(Buffer, 0, static_cast<std::size_t>(size));
	}
}

// gamemd 0x7B5410 Wstring::GetChar(unsigned index) const
// gamemd 0x7B5450 Wstring::GetChar(unsigned index) const
// gamemd 0x7B5480 Wstring::GetChar(unsigned index) const
// (0x7B5450 and 0x7B5480 are byte-for-byte copies of 0x7B5410.)
char Wstring::GetChar(unsigned index) const
{
	if (Buffer == nullptr) {
		// The original measures a null buffer (a crash).
		return 0;
	}
	if (index < std::strlen(Buffer)) {
		return Buffer[index];
	}
	return 0;
}

// gamemd 0x7B5A40 Wstring::Set(char const * text)
bool Wstring::Set(char const * text)
{
	*this = text;
	return true;
}

// gamemd 0x7B5AE0 Wstring::Replace(unsigned size, char const * text)
bool Wstring::Replace(unsigned size, char const * text)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	Buffer = new char[size + 1];
	Buffer[0] = 0;
	if (text != nullptr) {
		std::strncpy(Buffer, text, size);
	}
	Buffer[size] = 0;
	return true;
}

namespace {

// The in-place case folds: only ASCII letters of the one case, through the
// runtime's tolower (0x7CAFF4) / toupper (0x7C97D3); the length is measured
// again every step.
void LowerInPlace(char * buffer)
{
	for (std::size_t i = 0; buffer != nullptr && i < std::strlen(buffer); ++i) {
		char const c = buffer[i];
		if (c > '@' && c < '[') {
			buffer[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
	}
}

void UpperInPlace(char * buffer)
{
	for (std::size_t i = 0; buffer != nullptr && i < std::strlen(buffer); ++i) {
		char const c = buffer[i];
		if (c > '`' && c < '{') {
			buffer[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		}
	}
}

} // namespace

// gamemd 0x7B5B30 Wstring::ToLower()
void Wstring::ToLower()
{
	LowerInPlace(Buffer);
}

// gamemd 0x7B5B80 Wstring::LowerCopy() const
// (?) named by behavior; returns through a hidden result object.
Wstring Wstring::LowerCopy() const
{
	Wstring result;
	if (Buffer != nullptr) {
		char * copy = Duplicate(Buffer);
		LowerInPlace(copy);
		result.Buffer = Duplicate(copy);
		delete[] copy;
	}
	return result;
}

// gamemd 0x7B5C50 Wstring::ToUpper()
void Wstring::ToUpper()
{
	UpperInPlace(Buffer);
}

// gamemd 0x7B5CA0 Wstring::UpperCopy() const
// (?) named by behavior; returns through a hidden result object.
Wstring Wstring::UpperCopy() const
{
	Wstring result;
	if (Buffer != nullptr) {
		char * copy = Duplicate(Buffer);
		UpperInPlace(copy);
		result.Buffer = Duplicate(copy);
		delete[] copy;
	}
	return result;
}

// gamemd 0x7B5D70 Wstring::Resize(unsigned length)
bool Wstring::Resize(unsigned length)
{
	// The first `length` characters (zero-padded by strncpy) through a
	// temporary, then assigned back; a null string becomes "".
	char const * source = Buffer != nullptr ? Buffer : EmptyNarrow;
	char * temp = new char[length + 1];
	temp[0] = 0;
	std::strncpy(temp, source, length);
	temp[length] = 0;
	*this = temp;
	delete[] temp;
	return true;
}

// gamemd 0x7B5E30 Wstring::ResizeToChar(char ch)
bool Wstring::ResizeToChar(char ch)
{
	if (Buffer == nullptr) {
		return false;
	}
	char const * found = std::strchr(Buffer, ch);
	if (found == nullptr) {
		return false;
	}
	// A NUL finds the terminator: the whole string is kept.
	Resize(static_cast<unsigned>(found - Buffer));
	return true;
}

// gamemd 0x7B6280 Wstring::ToInteger() const
int Wstring::ToInteger() const
{
	if (Buffer == nullptr) {
		// The original hands atoi a null pointer (a crash).
		return 0;
	}
	return std::atoi(Buffer);
}

// gamemd 0x7B6630 Wstring::Contains(char const * characters) const
bool Wstring::Contains(char const * characters) const
{
	if (characters == nullptr || Buffer == nullptr) {
		return false;
	}
	return std::strcspn(Buffer, characters) < std::strlen(Buffer);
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

// gamemd 0x7B63C0
// operator+(char const *, Wstring const &) (the ledger regex does not take +)
// The result object arrives in ECX, `left` in EDX, `right` on the stack.
Wstring operator+(char const * left, Wstring const & right)
{
	// A copy of `left` ("" for null) is copied once more, the right-hand
	// text ("" for a null string) catted on, and that copied into the
	// result.
	Wstring temp(left);
	Wstring joined(temp);
	joined.Concat(right.Buffer != nullptr ? right.Buffer : EmptyNarrow);
	Wstring result;
	result.Buffer = Duplicate(joined.Buffer);
	return result;
}

// gamemd 0x7B64E0
// operator+(Wstring const &, Wstring const &) (the ledger regex does not take +)
// The result object arrives in ECX, `left` in EDX, `right` on the stack.
// gamemd 0x7B4ED0
// Wstring::operator+(Wstring const &) const, the member form (`this` in
// ECX, the result object then `right` on the stack): the same steps, so
// one definition stands for both here (a member operator+ next to this one
// would make every string + string ambiguous).
Wstring operator+(Wstring const & left, Wstring const & right)
{
	// A copy of left (null stays null) has the right-hand text ("" for a
	// null string) catted on, so the result is never null.
	Wstring joined(left);
	AppendTo(joined.Buffer, right.Buffer != nullptr ? right.Buffer : EmptyNarrow);
	Wstring result;
	result.Buffer = Duplicate(joined.Buffer);
	return result;
}

// --- WideWstring ---------------------------------------------------------

// gamemd 0x7B66C0 WideWstring::WideWstring()
WideWstring::WideWstring()
{
	Buffer = nullptr;
}

// gamemd 0x7B66D0 WideWstring::WideWstring(WideChar const * text)
WideWstring::WideWstring(WideChar const * text)
{
	Buffer = nullptr;
	std::size_t const size = text != nullptr ? WideLength(text) + 1 : 1;
	Buffer = new WideChar[size];
	Buffer[0] = 0;
	if (text != nullptr) {
		WideCopy(Buffer, text);
	}
}

// The C runtime's swprintf (0x7CA564) with L"%d" (0x81B3D0) writes the same
// ASCII digits the host's snprintf does; they are widened one by one. The
// original asks whether its stack buffer's address is null before taking
// the length (never).
// gamemd 0x7B7DD0 WideWstring::FromInteger(int) (?)
void WideWstring::FromInteger(int value)
{
	char digits[32];
	std::snprintf(digits, sizeof(digits), "%d", value);
	WideChar text[32];
	std::size_t length = 0;
	for (; digits[length] != '\0'; ++length) {
		text[length] = static_cast<WideChar>(static_cast<unsigned char>(digits[length]));
	}
	text[length] = 0;
	Buffer = nullptr;
	Buffer = new WideChar[length + 1];
	Buffer[0] = 0;
	WideCopy(Buffer, text);
}

// gamemd 0x7B6720 WideWstring::WideWstring(WideWstring const & other)
WideWstring::WideWstring(WideWstring const & other)
{
	Buffer = nullptr;
	if (other.Buffer != nullptr) {
		Buffer = new WideChar[WideLength(other.Buffer) + 1];
		WideCopy(Buffer, other.Buffer);
	}
}

// gamemd 0x7B6760 WideWstring::~WideWstring()
// gamemd 0x624480 WideWstring::~WideWstring() (deleting)
// Not a ledger leaf, see Wstring::~Wstring.
WideWstring::~WideWstring()
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
}

// gamemd 0x7B6880
// WideWstring::operator=(WideChar const *) (the ledger regex does not take =)
WideWstring & WideWstring::operator=(WideChar const * text)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	std::size_t const size = text != nullptr ? WideLength(text) + 1 : 1;
	Buffer = new WideChar[size];
	Buffer[0] = 0;
	if (text != nullptr) {
		WideCopy(Buffer, text);
	}
	return *this;
}

// gamemd 0x7B68E0
// WideWstring::operator=(WideWstring const &) (the ledger regex does not take =)
WideWstring & WideWstring::operator=(WideWstring const & other)
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return *this;
	}
	if (Buffer != nullptr && other.Buffer != nullptr && WideCompare(Buffer, other.Buffer) == 0) {
		return *this;
	}
	// Quirk: a null other makes this the empty string, not null.
	WideChar const * source = other.Buffer != nullptr ? other.Buffer : EmptyWide;
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	Buffer = new WideChar[WideLength(source) + 1];
	Buffer[0] = 0;
	WideCopy(Buffer, source);
	return *this;
}

// gamemd 0x7B6780
// WideWstring::operator==(WideChar const *) const (the ledger regex does not take =)
bool WideWstring::operator==(WideChar const * text) const
{
	if (Buffer == nullptr && text == nullptr) {
		return true;
	}
	if (Buffer != nullptr && text != nullptr) {
		return WideCompare(Buffer, text) == 0;
	}
	return false;
}

// gamemd 0x7B67C0
// WideWstring::operator==(WideWstring const &) const (the ledger regex does not take =)
bool WideWstring::operator==(WideWstring const & other) const
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return true;
	}
	if (Buffer != nullptr && other.Buffer != nullptr) {
		return WideCompare(Buffer, other.Buffer) == 0;
	}
	return false;
}

namespace {

// The wide concatenation the Concat / operator+= bodies share. Quirk noted:
// the original asks for twice the bytes it needs (count * 4); the extra is
// never read, so the block is sized exactly here.
void AppendTo(WideChar *& buffer, WideChar const * text)
{
	std::size_t size = WideLength(text) + 1;
	if (buffer != nullptr) {
		size += WideLength(buffer);
	}
	WideChar * block = new WideChar[size];
	if (buffer == nullptr) {
		block[0] = 0;
	} else {
		WideCopy(block, buffer);
	}
	WideConcat(block, text);
	delete[] buffer;
	buffer = block;
}

} // namespace

// gamemd 0x7B6970 WideWstring::Concat(WideChar const * text)
bool WideWstring::Concat(WideChar const * text)
{
	if (text == nullptr) {
		return true;
	}
	AppendTo(Buffer, text);
	return true;
}

// gamemd 0x7B6AE0
// WideWstring::operator+=(WideChar const *) (the ledger regex does not take + or =)
WideWstring & WideWstring::operator+=(WideChar const * text)
{
	if (text != nullptr) {
		AppendTo(Buffer, text);
	}
	return *this;
}

// gamemd 0x7B6B60
// WideWstring::operator+=(WideWstring const &) (the ledger regex does not take + or =)
WideWstring & WideWstring::operator+=(WideWstring const & other)
{
	AppendTo(Buffer, other.Buffer != nullptr ? other.Buffer : EmptyWide);
	return *this;
}

// gamemd 0x7B6BE0
// WideWstring::operator+(WideChar const *) const (the ledger regex does not take +)
WideWstring WideWstring::operator+(WideChar const * right) const
{
	// A copy of this (null stays null) gets `right` catted on when there
	// is one; the result copies that (so it is null only when both are).
	WideWstring joined(*this);
	if (right != nullptr) {
		AppendTo(joined.Buffer, right);
	}
	WideWstring result;
	if (joined.Buffer != nullptr) {
		result.Buffer = Duplicate(joined.Buffer);
	}
	return result;
}

// gamemd 0x7B6CB0
// WideWstring::operator+(WideWstring const &) const (the ledger regex does not take +)
// gamemd 0x7B8170
// operator+(WideWstring const &, WideWstring const &), the free form (the
// result in ECX, `left` in EDX, `right` on the stack): the same steps (its
// joined block is allocated four bytes a character, twice what it needs;
// the result is copied out of it at its length), so one definition stands
// for both here (a free operator+ next to this member would make every
// wide string + wide string ambiguous).
WideWstring WideWstring::operator+(WideWstring const & right) const
{
	WideWstring joined(*this);
	AppendTo(joined.Buffer, right.Buffer != nullptr ? right.Buffer : EmptyWide);
	WideWstring result;
	result.Buffer = Duplicate(joined.Buffer);
	return result;
}

// gamemd 0x7B6D90 WideWstring::TrimRange(int start, int count)
bool WideWstring::TrimRange(int start, int count)
{
	if (Buffer == nullptr) {
		// The original measures a null buffer (a crash); nothing is done.
		return false;
	}
	int const length = static_cast<int>(WideLength(Buffer));
	if (length < start + count) {
		start = length - count;
	}
	if (start < 0) {
		count += start;
		start = 0;
	}
	if (count < 1) {
		return false;
	}
	WideChar * block = new WideChar[length - count + 1];
	Buffer[start] = 0;
	Buffer[start + count - 1] = 0;
	WideCopy(block, Buffer);
	WideConcat(block, Buffer + start + count);
	delete[] Buffer;
	Buffer = block;
	return true;
}

// gamemd 0x7B6E20 WideWstring::RemoveCharacter(WideChar ch)
bool WideWstring::RemoveCharacter(WideChar ch)
{
	if (Buffer == nullptr) {
		return false;
	}
	if (ch == 0) {
		// wcschr finds the terminator and the original then moves a
		// negative byte count (a crash); nothing is done.
		return false;
	}
	int length = static_cast<int>(WideLength(Buffer));
	WideChar * found = const_cast<WideChar *>(WideFind(Buffer, ch));
	if (found == nullptr) {
		return false;
	}
	do {
		// The original mixes a byte length with a character index and moves
		// (2 * length - index - 2) bytes: past the block for an index above
		// two. The text that results is the tail slid down one character,
		// which is what is done here.
		int const index = static_cast<int>(found - Buffer);
		std::memmove(found, found + 1, static_cast<std::size_t>(length - index - 1) * sizeof(WideChar));
		--length;
		Buffer[length] = 0;
		found = const_cast<WideChar *>(WideFind(Buffer, ch));
	} while (found != nullptr);
	WideChar * block = Duplicate(Buffer);
	delete[] Buffer;
	Buffer = block;
	return true;
}

// gamemd 0x7B6EC0 WideWstring::RemoveSpaces()
void WideWstring::RemoveSpaces()
{
	RemoveCharacter(u' ');
	RemoveCharacter(u'\t');
}

// gamemd 0x7B6F40 WideWstring::TrimTrailingCharacters(WideWstring const & other)
// (?) named by behavior, as Wstring's.
void WideWstring::TrimTrailingCharacters(WideWstring const & other)
{
	std::size_t count = Buffer != nullptr ? WideLength(Buffer) : 0;
	while (count != 0) {
		WideChar const * set = other.Buffer != nullptr ? other.Buffer : EmptyWide;
		if (WideFind(set, Buffer[count - 1]) == nullptr) {
			break;
		}
		--count;
	}
	WideChar const * source = Buffer != nullptr ? Buffer : EmptyWide;
	WideChar * temp = new WideChar[count + 1];
	temp[0] = 0;
	WideCopyN(temp, source, count);
	temp[count] = 0;
	*this = temp;
	delete[] temp;
}

// gamemd 0x7B7040 WideWstring::ReleaseBuffer()
void WideWstring::ReleaseBuffer()
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
}

// gamemd 0x7B7060 WideWstring::Reverse(int size)
// YRpp's name, see Wstring::Reverse.
void WideWstring::Reverse(int size)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	if (size >= 0) {
		Buffer = new WideChar[size];
		std::memset(Buffer, 0, static_cast<std::size_t>(size) * sizeof(WideChar));
	}
}

// gamemd 0x7B7110 WideWstring::GetChar(unsigned index) const
// gamemd 0x7B7180 WideWstring::GetChar(unsigned index) const
WideChar WideWstring::GetChar(unsigned index) const
{
	if (Buffer == nullptr) {
		// The original measures a null buffer (a crash).
		return 0;
	}
	if (index < WideLength(Buffer)) {
		return Buffer[index];
	}
	return 0;
}

// gamemd 0x7B7150
// WideWstring::operator[](unsigned) const (the ledger regex does not take [)
WideChar WideWstring::operator[](unsigned index) const
{
	return GetChar(index);
}

// gamemd 0x7B71B0 WideWstring::Length() const
std::size_t WideWstring::Length() const
{
	if (Buffer == nullptr) {
		return 0;
	}
	return WideLength(Buffer);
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

#include "text/convert.h"

// gamemd 0x7B57A0 Wstring::ReplaceAll(char const * what, char const * with)
// (?) named by behavior, see the header
bool Wstring::ReplaceAll(char const * what, char const * with)
{
	char const * cursor = Buffer != nullptr ? Buffer : EmptyNarrow;
	std::size_t const whatLength = std::strlen(what);
	// The accumulated result; the original rebuilds it with a fresh block
	// for every piece (operator new, strncpy/strcat, operator delete).
	char * result = nullptr;
	std::size_t resultLength = 0;
	auto appendPiece = [&](char const * piece, std::size_t length) {
		char * grown = new char[resultLength + length + 1];
		if (result != nullptr) {
			std::memcpy(grown, result, resultLength);
			delete[] result;
		}
		std::memcpy(grown + resultLength, piece, length);
		resultLength += length;
		grown[resultLength] = '\0';
		result = grown;
	};
	while (*cursor != '\0') {
		// The runtime's strstr (0x7CA4B0): an empty `what` is found at the
		// cursor, which never advances (the loop appends `with` forever).
		char const * found = std::strstr(cursor, what);
		if constexpr (Fixes::Enabled) {
			// FIX WstringReplaceEmpty: the executable finds an empty `what`
			// at the cursor without advancing, forever (the game hangs as
			// the text grows); this never finds it.
			if (whatLength == 0) {
				found = nullptr;
			}
		}
		if (found == nullptr) {
			appendPiece(cursor, std::strlen(cursor));
			break;
		}
		std::size_t const prefix = static_cast<std::size_t>(found - cursor);
		if (prefix != 0) {
			appendPiece(cursor, prefix);
		}
		if (with != nullptr) {
			appendPiece(with, std::strlen(with));
		}
		cursor = found + whatLength;
	}
	char const * const text = result != nullptr ? result : EmptyNarrow;
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = new char[std::strlen(text) + 1];
	std::strcpy(Buffer, text);
	delete[] result;
	return true;
}

// gamemd 0x7B5F10 Wstring::GetToken(int start, char const * delimiters, Wstring & token) const
// (?) named by behavior, see the header
int Wstring::GetToken(int start, char const * delimiters, Wstring & token) const
{
	if (start < 0) {
		return -1;
	}
	// The length is recomputed before every character test in the
	// original (strlen of a null buffer counts as 0).
	auto length = [this]() { return Buffer != nullptr ? static_cast<int>(std::strlen(Buffer)) : 0; };
	// Skip the delimiters (the runtime's strchr, 0x7CAF30).
	while (start < length() && std::strchr(delimiters, Buffer[start]) != nullptr) {
		++start;
	}
	if (length() <= start) {
		return -1;
	}
	int end = start;
	while (end < length() && std::strchr(delimiters, Buffer[end]) == nullptr) {
		++end;
	}
	// The original copies the rest of the string into `token`, then cuts
	// it to the token's length through a second copy; the result is the
	// characters [start, end).
	int const tokenLength = (end - 1) - start + 1;
	char * cut = new char[tokenLength + 2];
	std::strncpy(cut, Buffer + start, static_cast<std::size_t>(tokenLength));
	cut[tokenLength] = '\0';
	token.Set(cut);
	delete[] cut;
	return end;
}

// gamemd 0x7B7F90 Wstring::FromWide(WideWstring const & wide)
// (?) named by behavior, see the header
Wstring & Wstring::FromWide(WideWstring const & wide)
{
	std::size_t const length = wide.Buffer != nullptr ? WideLength(wide.Buffer) : 0;
	// WideToCharString into a block of the length plus one, then copied
	// into a block cut to the text (the two copies are one here).
	char * narrow = new char[length + 1];
	narrow[0] = '\0';
	if (wide.Buffer != nullptr) {
		WideToCharString(narrow, wide.Buffer, static_cast<int>(length));
	}
	delete[] Buffer; // leaked in the original
	Buffer = new char[std::strlen(narrow) + 1];
	std::strcpy(Buffer, narrow);
	delete[] narrow;
	return *this;
}

// gamemd 0x4335E0 Wstring::PackSevenBits(unsigned char const *, unsigned char *, int) (?)
int Wstring::PackSevenBits(unsigned char const * source, unsigned char * packed, int bits)
{
	unsigned outBit = 0;   // BL
	unsigned inBit = 0;    // [esp+0x20]
	unsigned counted = 0;  // [esp+0x10]
	int reached = 1;       // EBP
	*packed = static_cast<unsigned char>(*source & 1);
	while (--bits != 0) {
		++counted;
		if (counted % 7 == 0) {
			// A 1 bit before the next seven (bit 7 of the byte).
			if (++outBit == 8) {
				outBit = 0;
				++packed;
				*packed = 0;
			}
			*packed = static_cast<unsigned char>(*packed | (1u << outBit));
			++reached;
		}
		if (++inBit == 8) {
			inBit = 0;
			++source;
		}
		unsigned const bit = (*source & (1u << inBit)) != 0 ? 1u : 0u;
		if (++outBit == 8) {
			outBit = 0;
			++packed;
			*packed = 0;
		}
		*packed = static_cast<unsigned char>(*packed | (bit << outBit));
	}
	return reached;
}

// gamemd 0x7B82E0 Wstring::PackedFromWide(WideWstring const &) (?)
Wstring Wstring::PackedFromWide(WideWstring const & wide)
{
	int const length = wide.Buffer != nullptr ? static_cast<int>(WideLength(wide.Buffer)) : 0; // 0x7CA405
	int const bits = (length + 1) * 16;
	auto * const packed = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>((bits + 6) / 7))); // 0x7C8E17
	WideChar const * const text = wide.Buffer != nullptr ? wide.Buffer : EmptyWide; // 0x887734
	PackSevenBits(reinterpret_cast<unsigned char const *>(text), packed, bits); // 0x4335E0
	// The two copies (each a block of strlen + 1, 0x7C8E17) are one here.
	char const * const narrow = reinterpret_cast<char const *>(packed);
	Wstring result;
	result.Buffer = new char[std::strlen(narrow) + 1];
	std::strcpy(result.Buffer, narrow);
	::operator delete(packed); // 0x7C8B3D
	return result;
}

// gamemd 0x7B7600 WideWstring::Set(WideChar const * text)
// (?) named by behavior, see the header
bool WideWstring::Set(WideChar const * text)
{
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = nullptr;
	std::size_t const length = text != nullptr ? WideLength(text) + 1 : 1;
	Buffer = new WideChar[length];
	Buffer[0] = 0;
	if (text != nullptr) {
		WideCopy(Buffer, text);
	}
	return true;
}

// gamemd 0x7B71D0 WideWstring::Insert(WideChar const * text, unsigned position)
// (?) named by behavior, see the header
bool WideWstring::Insert(WideChar const * text, unsigned position)
{
	if (Buffer == nullptr) {
		// The same block-and-copy as Set, inlined.
		return Set(text);
	}
	std::size_t const length = WideLength(Buffer);
	if (length < position) {
		position = static_cast<unsigned>(length);
	}
	std::size_t const insertLength = WideLength(text);
	// A zeroed block for both, the string copied in, its tail (with the
	// terminator) moved up by the inserted length (the runtime's memcpy
	// moves overlapping blocks correctly), and the text written into the
	// gap.
	WideChar * grown = new WideChar[length + insertLength + 1]();
	WideCopy(grown, Buffer);
	std::memmove(grown + position + insertLength, grown + position, (length + 1 - position) * sizeof(WideChar));
	std::memmove(grown + position, text, insertLength * sizeof(WideChar));
	delete[] Buffer;
	Buffer = grown;
	return true;
}

// gamemd 0x7B7740 WideWstring::LowerCopy() const
// (?) named by behavior, see the header; returns through a hidden result
// object.
WideWstring WideWstring::LowerCopy() const
{
	WideChar * copy = nullptr;
	if (Buffer != nullptr) {
		copy = Duplicate(Buffer); // wcslen 0x7CA405, operator new, wcscpy 0x7CA489
	}
	// The length is measured again each step (wcslen 0x7CA405); only 'A' to
	// 'Z' go through tolower (0x7CAFF4), whose ASCII path adds 0x20.
	for (std::size_t i = 0; copy != nullptr && i < WideLength(copy); ++i) {
		if (copy[i] >= 0x41 && copy[i] <= 0x5A) {
			copy[i] = static_cast<WideChar>(copy[i] + 0x20);
		}
	}
	WideWstring result;
	if (copy != nullptr) {
		result.Buffer = Duplicate(copy);
		delete[] copy; // 0x7C8B3D
	}
	return result;
}

// gamemd 0x7B7D90 WideWstring::IsNarrowable() const
// (?) named by behavior, see the header
bool WideWstring::IsNarrowable() const
{
	if (Buffer != nullptr) {
		std::size_t const length = WideLength(Buffer);
		for (std::size_t i = 0; i < length; ++i) {
			if (Buffer[i] > 0xFF) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x7B7ED0 WideWstring::FromNarrow(Wstring const & narrow)
// (?) named by behavior, see the header
void WideWstring::FromNarrow(Wstring const & narrow)
{
	std::size_t const length = narrow.Buffer != nullptr ? std::strlen(narrow.Buffer) : 0;
	// CharToWideString into a block of the length plus one, copied into a
	// block cut to the text, copied once more into the buffer (one copy
	// here).
	WideChar * wide = new WideChar[length + 1];
	wide[0] = 0;
	if (narrow.Buffer != nullptr) {
		CharToWideString(wide, narrow.Buffer, static_cast<int>(length));
	}
	if constexpr (Fixes::Enabled) {
		// FIX WideWstringFromNarrowLeak: the executable sets the buffer to
		// null without freeing the old one (a leak each call); this frees it.
		delete[] Buffer;
	}
	Buffer = new WideChar[WideLength(wide) + 1];
	WideCopy(Buffer, wide);
	delete[] wide;
}

// gamemd 0x7B73F0 WideWstring::ReplaceAll(WideChar const * what, WideChar const * with)
// (?) named by behavior, see the header (wave 20a)
bool WideWstring::ReplaceAll(WideChar const * what, WideChar const * with)
{
	WideChar const * cursor = Buffer != nullptr ? Buffer : EmptyWide; // 0x887734
	// The accumulated result; the original rebuilds it with a fresh block
	// for every piece (operator new of twice the characters needed,
	// wcscpy and wcsncat or wcscat, operator delete).
	WideChar * result = nullptr;
	auto append = [&result](WideChar const * piece, std::size_t limit) {
		std::size_t const have = result != nullptr ? WideLength(result) : 0;
		std::size_t length = 0;
		while (length < limit && piece[length] != 0) {
			++length;
		}
		WideChar * grown = new WideChar[have + length + 1];
		if (result != nullptr) {
			WideCopy(grown, result);
			delete[] result;
		}
		std::memcpy(grown + have, piece, length * sizeof(WideChar));
		grown[have + length] = 0;
		result = grown;
	};
	std::size_t const whatLength = WideLength(what);
	while (*cursor != 0) {
		// The runtime's wcsstr (0x7CC682): an empty `what` is found at the
		// cursor without advancing, forever, as in the narrow ReplaceAll.
		WideChar const * found = Platform_Wcsstr(cursor, what);
		if constexpr (Fixes::Enabled) {
			// FIX WideWstringReplaceEmpty: the executable finds an empty
			// `what` at the cursor without advancing, forever (the game
			// hangs as the text grows); this never finds it.
			if (whatLength == 0) {
				found = nullptr;
			}
		}
		if (found == nullptr) {
			append(cursor, static_cast<std::size_t>(-1)); // wcscat
			break;
		}
		std::size_t const prefix = static_cast<std::size_t>(found - cursor);
		if (prefix != 0) {
			// Quirk kept: the text before the match is appended with
			// wcsncat (0x7CB504) given the pointer difference in bytes,
			// twice its characters: the match and what follows it are
			// copied too, up to twice the prefix's length or the string's
			// end, before `with`.
			append(cursor, prefix * sizeof(WideChar));
		}
		if (with != nullptr) {
			append(with, static_cast<std::size_t>(-1)); // wcscat
		}
		cursor = found + whatLength;
	}
	WideChar const * const text = result != nullptr ? result : EmptyWide;
	if (Buffer != nullptr) {
		delete[] Buffer;
	}
	Buffer = new WideChar[WideLength(text) + 1];
	WideCopy(Buffer, text);
	delete[] result;
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for Wstring: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x69CBA0 VectorClass<Wstring>::GetItemIndex(Wstring const *) const
// gamemd 0x69C560 VectorClass<Wstring>::GetItemIndex(Wstring const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<Wstring>::GetItemIndex(Wstring const *) const;
// Wave 22u: the template bodies again, each item through Wstring's own
// operators (== 0x7B4780, != 0x7B4860, the copy constructor 0x7B4690).
// gamemd 0x69C580 VectorClass<Wstring>::GetItem(int) const
// (one function in both vtables; the copy returned through a hidden result)
template Wstring VectorClass<Wstring>::GetItem(int) const;
// gamemd 0x69C970 VectorClass<Wstring>::operator==(VectorClass<Wstring> const &) const
template bool VectorClass<Wstring>::operator==(VectorClass<Wstring> const &) const;
// gamemd 0x69CB50 VectorClass<Wstring>::FindItemIndex(Wstring const &) const
template int VectorClass<Wstring>::FindItemIndex(Wstring const &) const;
// gamemd 0x69CD00 DynamicVectorClass<Wstring>::FindItemIndex(Wstring const &) const
template int DynamicVectorClass<Wstring>::FindItemIndex(Wstring const &) const;

// The storage of the Wstring vectors (runtime/wstring.h). The executable's
// block is an array new (operator new 0x7C8E17 of count * 4 + 4, the count
// in the first word, Items one word in, each item made by 0x7B4620); its
// release runs ~Wstring (0x7B46F0) on every item, from the last, and frees
// the block (0x7C8B3D). Here that is the host's array new and delete. A
// failed allocation is null as there (nothrow). With a caller's block the
// original's placement array new writes the count into the block's first
// word and builds the items from the second; here the items are built from
// the block's start (Modelling: the host's array new has no count word
// to place; nothing reads it).
namespace {

Wstring * NewWstrings(int count, Wstring * items)
{
	if (items == nullptr) {
		return new (std::nothrow) Wstring[count];
	}
	for (int i = 0; i < count; ++i) {
		new (&items[i]) Wstring(); // 0x7B4620
	}
	return items;
}

} // namespace

// gamemd 0x69D7C0 VectorClass<Wstring>::VectorClass(int, Wstring *)
template<>
VectorClass<Wstring>::VectorClass(int capacity, Wstring * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			Items = NewWstrings(capacity, items);
		} else {
			// Owned also when the allocation failed (Items null).
			Items = NewWstrings(capacity, nullptr);
			IsAllocated = true;
		}
	}
}

// DynamicVectorClass<Wstring>'s destructor (0x69D520) has the same body
// (VectorClass's inlined, nothing of its own).
// gamemd 0x69D4B0 VectorClass<Wstring>::~VectorClass()
// gamemd 0x69D520 DynamicVectorClass<Wstring>::~DynamicVectorClass()
template<>
VectorClass<Wstring>::~VectorClass()
{
	if (Items != nullptr && IsAllocated) {
		delete[] Items;
		Items = nullptr;
	}
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x69CB00 VectorClass<Wstring>::Clear()
template<>
void VectorClass<Wstring>::Clear()
{
	if (Items != nullptr && IsAllocated) {
		delete[] Items;
		Items = nullptr;
	}
	// A caller's block stays in Items with Capacity 0, as in the template.
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x69C500 DynamicVectorClass<Wstring>::Clear()
template<>
void DynamicVectorClass<Wstring>::Clear()
{
	this->Count = 0;
	if (this->Items != nullptr && this->IsAllocated) {
		delete[] this->Items;
		this->Items = nullptr;
	}
	this->IsAllocated = false;
	this->Capacity = 0;
}

// gamemd 0x69C9C0 VectorClass<Wstring>::SetCapacity(int, Wstring *)
template<>
bool VectorClass<Wstring>::SetCapacity(int capacity, Wstring * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	IsInitialized = false;
	Wstring * const block = NewWstrings(capacity, items);
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		// The items that fit (min of old and new capacity) are assigned
		// over (0x7B4940); an old block that is not the vector's own is
		// left as it is.
		int const kept = (Capacity <= capacity) ? Capacity : capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) {
			delete[] Items;
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// gamemd 0x69CBC0 DynamicVectorClass<Wstring>::SetCapacity(int, Wstring *)
template<>
bool DynamicVectorClass<Wstring>::SetCapacity(int capacity, Wstring * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		this->IsInitialized = false;
		Wstring * const block = NewWstrings(capacity, items);
		this->IsInitialized = true;
		if (block == nullptr) {
			return false; // the Count is not cut then
		}
		if (this->Items != nullptr) {
			int const kept = (this->Capacity <= capacity) ? this->Capacity : capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = this->Items[i]; // 0x7B4940
			}
			if (this->IsAllocated) {
				delete[] this->Items; // 0x40AFD0 over ~Wstring, then 0x7C8B3D
				this->Items = nullptr;
			}
		}
		this->Items = block;
		this->Capacity = capacity;
		this->IsAllocated = (items == nullptr);
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}

// --- WideWstring, wave 22u ------------------------------------------------

// gamemd 0x7B7660 WideWstring::SetChar(WideChar, unsigned) (?)
bool WideWstring::SetChar(WideChar ch, unsigned index)
{
	// wcslen (0x7CA405) of the buffer unchecked (a fault for a null one).
	if constexpr (Fixes::Enabled) {
		// FIX WideWstringSetCharNull: the executable measures a null
		// string through null (a fault); this fails.
		if (Buffer == nullptr) {
			return false;
		}
	}
	if (WideLength(Buffer) <= index) {
		return false;
	}
	Buffer[index] = ch;
	return true;
}

// gamemd 0x7B7690 WideWstring::Replace(unsigned size, WideChar const * text)
bool WideWstring::Replace(unsigned size, WideChar const * text)
{
	if (Buffer != nullptr) {
		delete[] Buffer; // 0x7C8B3D
	}
	Buffer = nullptr;
	Buffer = new WideChar[size + 1];
	Buffer[0] = 0;
	if (text != nullptr) {
		WideCopyN(Buffer, text, size); // 0x7CA422
	}
	Buffer[size] = 0;
	return true;
}

// gamemd 0x7B76F0 WideWstring::ToLower()
void WideWstring::ToLower()
{
	// tolower 0x7CAFF4 on 'A' to 'Z' (its ASCII path adds 0x20).
	for (std::size_t i = 0; Buffer != nullptr && i < WideLength(Buffer); ++i) {
		if (Buffer[i] > 0x40 && Buffer[i] < 0x5B) {
			Buffer[i] = static_cast<WideChar>(Buffer[i] + 0x20);
		}
	}
}

// gamemd 0x7B77E0 WideWstring::ToUpper()
void WideWstring::ToUpper()
{
	// toupper 0x7C97D3 on 'a' to 'z' (its ASCII path takes 0x20 off).
	for (std::size_t i = 0; Buffer != nullptr && i < WideLength(Buffer); ++i) {
		if (Buffer[i] > 0x60 && Buffer[i] < 0x7B) {
			Buffer[i] = static_cast<WideChar>(Buffer[i] - 0x20);
		}
	}
}

// gamemd 0x7B7830 WideWstring::UpperCopy() const
// Returns through a hidden result object.
WideWstring WideWstring::UpperCopy() const
{
	WideChar * copy = nullptr;
	if (Buffer != nullptr) {
		copy = Duplicate(Buffer); // wcslen 0x7CA405, operator new, wcscpy 0x7CA489
	}
	for (std::size_t i = 0; copy != nullptr && i < WideLength(copy); ++i) {
		if (copy[i] > 0x60 && copy[i] < 0x7B) {
			copy[i] = static_cast<WideChar>(copy[i] - 0x20);
		}
	}
	WideWstring result;
	if (copy != nullptr) {
		result.Buffer = Duplicate(copy);
		delete[] copy; // 0x7C8B3D
	}
	return result;
}

// gamemd 0x7B78D0 WideWstring::Resize(unsigned length)
bool WideWstring::Resize(unsigned length)
{
	// The first `length` characters (zero-padded by wcsncpy) through a
	// temporary, then assigned back (inline); a null string becomes u"".
	WideChar const * source = Buffer != nullptr ? Buffer : EmptyWide;
	WideChar * temp = new WideChar[length + 1];
	temp[0] = 0;
	WideCopyN(temp, source, length); // 0x7CA422
	temp[length] = 0;
	*this = temp;
	delete[] temp;
	return true;
}

// gamemd 0x7B7980 WideWstring::ResizeToChar(WideChar ch)
bool WideWstring::ResizeToChar(WideChar ch)
{
	if (Buffer == nullptr) {
		return false;
	}
	WideChar const * const found = WideFind(Buffer, ch); // wcschr 0x7CA8C6
	if (found == nullptr) {
		return false;
	}
	// A 0 finds the terminator: the whole string is kept. Resize inline.
	Resize(static_cast<unsigned>(found - Buffer));
	return true;
}

// gamemd 0x7B72F0 WideWstring::InsertChar(WideChar, unsigned) (?)
bool WideWstring::InsertChar(WideChar ch, unsigned position)
{
	WideChar const single[2] = {ch, 0};
	if (Buffer == nullptr) {
		*this = single; // inline
		return true;
	}
	std::size_t const length = WideLength(Buffer); // 0x7CA405
	if (length < position) {
		position = static_cast<unsigned>(length);
	}
	// A block of the length plus two; the head copied (the string cut at
	// `position` for the wcscpy and mended), the character and the tail
	// catted on (wcscat 0x7CA45F).
	WideChar * const grown = new WideChar[length + 2];
	WideChar const saved = Buffer[position];
	Buffer[position] = 0;
	WideCopy(grown, Buffer); // 0x7CA489
	Buffer[position] = saved;
	WideConcat(grown, single);
	WideConcat(grown, Buffer + position);
	delete[] Buffer; // 0x7C8B3D
	Buffer = grown;
	return true;
}

// gamemd 0x7B7A60 WideWstring::GetToken(int start, WideChar const * delimiters, WideWstring & token) const
int WideWstring::GetToken(int start, WideChar const * delimiters, WideWstring & token) const
{
	if (start < 0) {
		return -1;
	}
	// The length is recomputed before every character test (wcslen of a
	// null buffer counts as 0); the delimiters searched with wcschr
	// (0x7CA8C6).
	auto length = [this]() { return Buffer != nullptr ? static_cast<int>(WideLength(Buffer)) : 0; };
	while (start < length() && WideFind(delimiters, Buffer[start]) != nullptr) {
		++start;
	}
	if (length() <= start) {
		return -1;
	}
	int end = start;
	while (end < length() && WideFind(delimiters, Buffer[end]) == nullptr) {
		++end;
	}
	// The rest of the string copied into `token`, then cut to the token
	// through a second copy: the characters [start, end).
	int const tokenLength = (end - 1) - start + 1;
	WideChar * cut = new WideChar[tokenLength + 1];
	WideCopyN(cut, Buffer + start, static_cast<std::size_t>(tokenLength));
	cut[tokenLength] = 0;
	token = cut;
	delete[] cut;
	return end;
}

// gamemd 0x7B7D80 WideWstring::ToInteger() const
int WideWstring::ToInteger() const
{
	// The buffer handed to wcstol unchecked (a null one is read through).
	if constexpr (Fixes::Enabled) {
		// FIX WideWstringToIntegerNull: the executable hands wcstol a null
		// pointer for a null string (a fault); this gives 0.
		if (Buffer == nullptr) {
			return 0;
		}
	}
	// wcstol base 10 (0x7CB9B8): blanks, a sign and the digits; out of
	// range saturates as the runtime's does.
	WideChar const * text = Buffer;
	while (*text == u' ' || (*text >= 0x09 && *text <= 0x0D)) {
		++text;
	}
	bool negative = false;
	if (*text == u'-' || *text == u'+') {
		negative = *text == u'-';
		++text;
	}
	long long value = 0;
	bool overflow = false;
	for (; *text >= u'0' && *text <= u'9'; ++text) {
		value = value * 10 + (*text - u'0');
		if (value > 0x80000000LL) {
			overflow = true;
			value = 0x80000000LL;
		}
	}
	if (overflow || (!negative && value > 0x7FFFFFFFLL)) {
		return negative ? static_cast<int>(-0x7FFFFFFF - 1) : 0x7FFFFFFF;
	}
	return static_cast<int>(negative ? -value : value);
}

// gamemd 0x7B7E40 WideWstring::FromInteger(int, int) (?)
void WideWstring::FromInteger(int value, int leadingZeros)
{
	// The executable formats the text into the 32-character buffer that
	// holds the format ("%0Nd", swprintf 0x7CA564 twice, the second reading
	// its format from the buffer it writes): that gives the text while it
	// is no longer than the format (four characters for a one-digit width,
	// as its callers ask). A longer text overwrites the format's end, and
	// the runtime reads each character it wrote as more format to copy:
	// it runs away past the buffer.
	char format[32];
	std::snprintf(format, sizeof(format), "%%0%dd", leadingZeros);
	char digits[32];
	std::snprintf(digits, sizeof(digits), format, value);
	WideChar text[32];
	std::size_t length = 0;
	for (; digits[length] != '\0'; ++length) {
		text[length] = static_cast<WideChar>(static_cast<unsigned char>(digits[length]));
	}
	text[length] = 0;
	if constexpr (!Fixes::Enabled) {
		std::size_t const formatLength = std::strlen(format);
		if (length > formatLength) {
			// The runaway: the last character written is read back as the
			// next format character and written after it, without end (the
			// stack past the 32 units is overwritten until the game faults).
			WideChar volatile * const out = text;
			for (std::size_t at = length;; ++at) {
				out[at] = out[at - 1];
			}
		}
	}
	// FIX WideWstringFromIntegerOverlap: the executable's in-place format
	// runs away past its buffer for a text longer than its format (a
	// fault); this formats through two buffers, as the shorter texts come
	// out.
	Buffer = nullptr;
	Buffer = new WideChar[length + 1];
	Buffer[0] = 0;
	WideCopy(Buffer, text);
}

// gamemd 0x7B8090
// operator+(WideChar const *, WideWstring const &) (the ledger regex does not take +)
// The result object arrives in ECX, `left` in EDX, `right` on the stack.
WideWstring operator+(WideChar const * left, WideWstring const & right)
{
	// A copy of `left` (u"" for null) copied once more, the right-hand text
	// (u"" for a null string) catted on (0x7B6970), and that copied into
	// the result.
	WideChar * const temp = Duplicate(left != nullptr ? left : EmptyWide);
	WideWstring joined;
	joined.Buffer = Duplicate(temp);
	joined.Concat(right.Buffer != nullptr ? right.Buffer : EmptyWide);
	WideWstring result;
	if (joined.Buffer != nullptr) {
		result.Buffer = Duplicate(joined.Buffer);
	}
	delete[] temp;
	return result;
}

// Wave 25b: the members no caller in the executable reaches.

// gamemd 0x7B4AC0 Wstring::Concat(unsigned, char const *) (?)
bool Wstring::Concat(unsigned count, char const * text)
{
	char * const old = Buffer;
	std::size_t size = static_cast<std::size_t>(count) + 1;
	if (old != nullptr) {
		size += std::strlen(old);
	}
	Buffer = new char[size]; // 0x7C8E17
	if (old == nullptr) {
		Buffer[0] = 0;
	} else {
		std::strcpy(Buffer, old);
	}
	if (text != nullptr) {
		std::strncat(Buffer, text, count);
	}
	delete[] old; // 0x7C8B3D, when there was one
	return true;
}

// gamemd 0x7B4B50 Wstring::Concat(Wstring const &) (?)
bool Wstring::Concat(Wstring const & other)
{
	AppendTo(Buffer, other.Buffer != nullptr ? other.Buffer : EmptyNarrow); // 0x889F64
	return true;
}

// gamemd 0x7B53B0 Wstring::Copy_Padded(char *, unsigned) const (?)
void Wstring::Copy_Padded(char * out, unsigned size) const
{
	if constexpr (Fixes::Enabled) {
		// FIX WstringPaddedNull: the executable copies from and measures a
		// null buffer (a fault); this pads the whole field instead.
		if (Buffer == nullptr) {
			std::memset(out, ' ', size);
			out[size] = 0;
			return;
		}
	}
	std::strncpy(out, Buffer, size);
	std::size_t const length = std::strlen(Buffer);
	if (length < size) {
		std::memset(out + length, ' ', size - length); // rep stos of "    ", then the odd bytes
	}
	out[size] = 0;
}

// gamemd 0x7B54D0 Wstring::Insert(char const *, unsigned) (?)
bool Wstring::Insert(char const * text, unsigned position)
{
	if (Buffer == nullptr) {
		*this = text; // operator=(char const *) in line
		return true;
	}
	std::size_t const length = std::strlen(Buffer);
	if (length < position) {
		position = static_cast<unsigned>(length);
	}
	std::size_t const insertLength = std::strlen(text);
	// A zeroed block for both, the string copied in, its tail (with the
	// terminator) moved up by the inserted length (memmove 0x7CA090, which
	// moves overlapping blocks correctly in this runtime), the text
	// written into the gap.
	char * grown = new char[length + insertLength + 1]();
	std::strcpy(grown, Buffer);
	std::memmove(grown + position + insertLength, grown + position, length + 1 - position);
	std::memmove(grown + position, text, insertLength);
	delete[] Buffer;
	Buffer = grown;
	return true;
}

// gamemd 0x7B5640 Wstring::InsertChar(char, unsigned) (?)
bool Wstring::InsertChar(char ch, unsigned position)
{
	char const single[2] = {ch, 0};
	if (Buffer == nullptr) {
		*this = single; // inline
		return true;
	}
	std::size_t const length = std::strlen(Buffer);
	if (length < position) {
		position = static_cast<unsigned>(length);
	}
	// A block of the length plus two; the head copied (the string cut at
	// `position` for the strcpy and mended), the character and the tail
	// catted on.
	char * const grown = new char[length + 2];
	char const saved = Buffer[position];
	Buffer[position] = 0;
	std::strcpy(grown, Buffer);
	Buffer[position] = saved;
	std::strcat(grown, single);
	std::strcat(grown, Buffer + position);
	delete[] Buffer;
	Buffer = grown;
	return true;
}

// gamemd 0x7B5AB0 Wstring::SetChar(char, unsigned) (?)
bool Wstring::SetChar(char ch, unsigned index)
{
	if constexpr (Fixes::Enabled) {
		// FIX WstringSetCharNull: the executable measures a null string
		// through null (a fault); this fails.
		if (Buffer == nullptr) {
			return false;
		}
	}
	if (std::strlen(Buffer) <= index) {
		return false;
	}
	Buffer[index] = ch;
	return true;
}

// gamemd 0x7B60E0 Wstring::GetLine(int, Wstring &) const (?)
int Wstring::GetLine(int start, Wstring & line) const
{
	auto length = [this]() { return Buffer != nullptr ? static_cast<int>(std::strlen(Buffer)) : 0; };
	if (length() <= start) {
		return -1;
	}
	// The line's end: the first CR or LF (strchr 0x7CAF30 on "\r\n" at
	// 0x822050), the length measured before every test.
	int end = start;
	while (end < length() && std::strchr("\r\n", Buffer[end]) == nullptr) {
		++end;
	}
	if (Buffer[end] == '\r' && Buffer[end + 1] == '\n') {
		++end;
	}
	// The rest of the string first, then cut to the line (end included).
	line = Buffer + start;
	int const count = end - start + 1;
	char * const cut = new char[static_cast<std::size_t>(count) + 1];
	cut[0] = 0;
	std::strncpy(cut, line.Buffer != nullptr ? line.Buffer : EmptyNarrow, static_cast<std::size_t>(count));
	cut[count] = 0;
	line = cut;
	delete[] cut;
	return end + 1;
}

// gamemd 0x7B6670 Wstring::Contains(Wstring const &) const (?)
bool Wstring::Contains(Wstring const & other) const
{
	char const * const characters = other.Buffer != nullptr ? other.Buffer : EmptyNarrow; // 0x889F64
	if (Buffer == nullptr) {
		return false;
	}
	return std::strcspn(Buffer, characters) < std::strlen(Buffer); // 0x7CD790
}

// gamemd 0x7B6800
// WideWstring::operator!=(WideChar const *) const (the ledger regex does not take = or !)
bool WideWstring::operator!=(WideChar const * text) const
{
	if (Buffer == nullptr && text == nullptr) {
		return false;
	}
	if (Buffer != nullptr && text != nullptr) {
		return WideCompare(Buffer, text) != 0; // 0x7CA5D3
	}
	return true;
}

// gamemd 0x7B6840
// WideWstring::operator!=(WideWstring const &) const (the ledger regex does not take = or !)
bool WideWstring::operator!=(WideWstring const & other) const
{
	if (Buffer == nullptr && other.Buffer == nullptr) {
		return false;
	}
	if (Buffer != nullptr && other.Buffer != nullptr) {
		return WideCompare(Buffer, other.Buffer) != 0;
	}
	return true;
}

// gamemd 0x7B69F0 WideWstring::Concat(unsigned, WideChar const *) (?)
bool WideWstring::Concat(unsigned count, WideChar const * text)
{
	WideChar * const old = Buffer;
	std::size_t size = static_cast<std::size_t>(count) + 1;
	if (old != nullptr) {
		size += WideLength(old);
	}
	// The executable asks for size * 4 bytes (twice what it needs); the
	// extra is never read, so the block is sized exactly here.
	Buffer = new WideChar[size];
	if (old == nullptr) {
		Buffer[0] = 0;
	} else {
		WideCopy(Buffer, old); // 0x7CA489
	}
	if (text != nullptr) {
		// wcsncat (0x7CB504): up to `count` characters, then a terminator.
		WideChar * out = Buffer + WideLength(Buffer);
		for (unsigned i = 0; i < count && text[i] != 0; ++i) {
			*out++ = text[i];
		}
		*out = 0;
	}
	delete[] old;
	return true;
}

// gamemd 0x7B6A60 WideWstring::Concat(WideWstring const &) (?)
bool WideWstring::Concat(WideWstring const & other)
{
	AppendTo(Buffer, other.Buffer != nullptr ? other.Buffer : EmptyWide); // 0x887734
	return true;
}

// gamemd 0x7B6EE0 WideWstring::TrimToFirstDifference(WideWstring const &) (?)
void WideWstring::TrimToFirstDifference(WideWstring const & other)
{
	unsigned i = 0;
	while (Buffer != nullptr && i < WideLength(Buffer)) {
		WideChar const * const set = other.Buffer != nullptr ? other.Buffer : EmptyWide;
		if (WideFind(set, Buffer[i]) == nullptr) { // wcschr 0x7CA8C6
			break;
		}
		++i;
	}
	if (i != 0) {
		TrimRange(0, static_cast<int>(i)); // 0x7B6D90
	}
}

// gamemd 0x7B70B0 WideWstring::Copy_Padded(WideChar *, unsigned) const (?)
void WideWstring::Copy_Padded(WideChar * out, unsigned size) const
{
	if constexpr (Fixes::Enabled) {
		// FIX WideWstringPaddedNull: the executable copies from and
		// measures a null buffer (a fault); this pads the whole field.
		if (Buffer == nullptr) {
			for (unsigned i = 0; i < size; ++i) {
				out[i] = u' ';
			}
			out[size] = 0;
			return;
		}
	}
	WideCopyN(out, Buffer, size); // 0x7CA422
	std::size_t const length = WideLength(Buffer);
	for (std::size_t i = length; i < size; ++i) {
		out[i] = u' '; // 0x00200020 a pair at a time, then the odd one
	}
	out[size] = 0;
}

// gamemd 0x7B7C00 WideWstring::GetLine(int, WideWstring &) const (?)
int WideWstring::GetLine(int start, WideWstring & line) const
{
	auto length = [this]() { return Buffer != nullptr ? static_cast<int>(WideLength(Buffer)) : 0; };
	if (length() <= start) {
		return -1;
	}
	// strchr (0x7CAF30) on the narrow "\r\n" with the character
	// zero-extended: the runtime compares its low byte only (quirk kept).
	int end = start;
	while (end < length() && std::strchr("\r\n", static_cast<char>(Buffer[end] & 0xFF)) == nullptr) {
		++end;
	}
	if (Buffer[end] == u'\r' && Buffer[end + 1] == u'\n') {
		++end;
	}
	line = Buffer + start;
	int const count = end - start + 1;
	WideChar * const cut = new WideChar[static_cast<std::size_t>(count) + 1];
	cut[0] = 0;
	WideCopyN(cut, line.Buffer != nullptr ? line.Buffer : EmptyWide, static_cast<std::size_t>(count));
	cut[count] = 0;
	line = cut;
	delete[] cut;
	return end + 1;
}

namespace {

// wcscspn (0x7CD7CE): the length of the run of `text` with no character
// of `characters`.
// crt wcscspn
std::size_t WideSpanExcluding(WideChar const * text, WideChar const * characters)
{
	std::size_t n = 0;
	while (text[n] != 0 && WideFind(characters, text[n]) == nullptr) {
		++n;
	}
	return n;
}

} // namespace

// gamemd 0x7B8250 WideWstring::Contains(WideChar const *) const (?)
bool WideWstring::Contains(WideChar const * characters) const
{
	if (characters == nullptr || Buffer == nullptr) {
		return false;
	}
	return WideSpanExcluding(Buffer, characters) < WideLength(Buffer);
}

// gamemd 0x7B8290 WideWstring::Contains(WideWstring const &) const (?)
bool WideWstring::Contains(WideWstring const & other) const
{
	WideChar const * const characters = other.Buffer != nullptr ? other.Buffer : EmptyWide; // 0x887734
	if (Buffer == nullptr) {
		return false;
	}
	return WideSpanExcluding(Buffer, characters) < WideLength(Buffer);
}

