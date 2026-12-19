#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstddef>

class WideWstring;

// The game's simple heap-owned string: one pointer to a NUL-terminated
// buffer, or null. Names from YRpp's Wstring.h (Wstring_base<char>); the
// methods below are converted from gamemd 0x7B4620-0x7B6630. Methods that
// take a Wstring treat a null one as "" (the executable's empty string at
// 0x889F64); methods that take a char const * usually refuse null.
class Wstring
{
public:
	Wstring();                               // null string
	explicit Wstring(char const * text);     // copy of `text`; "" for null
	Wstring(Wstring const & other);          // copy; null stays null
	~Wstring();

	// Replaces the buffer with a copy of `text` ("" for null).
	Wstring & operator=(char const * text);
	// Replaces the buffer with a copy of the other's when they differ; a
	// null other makes this "" (not null); two nulls stay null.
	Wstring & operator=(Wstring const & other);

	// Two null strings are equal; a null string equals nothing else.
	bool operator==(char const * text) const;
	bool operator==(Wstring const & other) const;
	bool operator!=(char const * text) const;
	bool operator!=(Wstring const & other) const;

	// Appends `text`; a null text is a no-op. Concat always answers true.
	bool Concat(char const * text);
	Wstring & operator+=(char const * text);
	Wstring & operator+=(Wstring const & other);
	// This string with `text` appended as a new string: a null text adds
	// nothing, and a null string with a null text gives a null string.
	Wstring operator+(char const * text) const;

	// Removes `count` characters from `start`, the window first pulled back
	// to end within the string; false (nothing done) when no characters
	// remain in it.
	bool TrimRange(int start, int count);

	// Removes every `ch`; true when there was one. Spaces and tabs for
	// RemoveSpaces.
	bool RemoveCharacter(char ch);
	void RemoveSpaces();

	// Removes the leading run of characters that occur in `other`.
	void TrimToFirstDifference(Wstring const & other);

	// (?) Removes the trailing run of characters that occur in `other`;
	// named by behavior (0x7B5230, not in YRpp's list).
	void TrimTrailingCharacters(Wstring const & other);

	// Frees the buffer (null string).
	void ReleaseBuffer();

	// YRpp's name for 0x7B5360: frees the buffer and, for a non-negative
	// size, replaces it with `size` zero bytes (no terminator of its own
	// beyond those).
	void Reverse(int size);

	// The character at `index`, 0 at or past the end (unsigned compare, so a
	// negative index is past the end).
	char GetChar(unsigned index) const;
	char operator[](unsigned index) const { return GetChar(index); }

	// Set is operator=(char const *) answering true; Replace keeps the first
	// `size` characters of `text` (none for null) in a buffer of size + 1.
	bool Set(char const * text);
	bool Replace(unsigned size, char const * text);

	// Lower/upper-case the ASCII letters in place; the *Copy forms (?) leave
	// this alone and answer the converted copy (named by behavior).
	void ToLower();
	void ToUpper();
	Wstring LowerCopy() const;
	Wstring UpperCopy() const;

	// Keeps the first `length` characters. ResizeToChar keeps what precedes
	// the first `ch`; false when the string is null or has no `ch`.
	bool Resize(unsigned length);
	bool ResizeToChar(char ch);

	// The decimal text of `value`; with `leadingZeros` the width to pad with
	// zeros to ("%0Nd").
	void OPENYR_FASTCALL FromInteger(int value);
	void OPENYR_FASTCALL FromInteger(int value, int leadingZeros);

	// atoi of the buffer; 0 for a null string (the original hands atoi a
	// null pointer).
	int ToInteger() const;

	// Whether any character of `characters` occurs in the string; false for
	// a null string or a null set.
	bool Contains(char const * characters) const;

	// (?) Replaces every occurrence of `what` with `with` (null `with`
	// removes them); the result is never a null string. Answers true.
	// Named by behavior (0x7B57A0 is not in YRpp's list). An empty `what`
	// makes the original loop forever; here nothing is replaced.
	bool ReplaceAll(char const * what, char const * with);

	// (?) The next token from index `start` on: the characters up to the
	// first one in `delimiters`, after skipping the delimiters there;
	// `token` receives it (an empty string when there is none) and the
	// index after it is answered, -1 when `start` is negative or nothing
	// is left. Named by behavior (0x7B5F10 is not in YRpp's list).
	int GetToken(int start, char const * delimiters, Wstring & token) const;

	// (?) Replaces the buffer with the narrow form of `wide` (each code
	// unit cut to a byte, through WideToCharString); a null wide string
	// gives "". Named by behavior (0x7B7F90). The original leaks the old
	// buffer; it is freed here.
	Wstring & OPENYR_FASTCALL FromWide(WideWstring const & wide);

	// (?) The text of `wide` (its UTF-16 code units and terminator, as the
	// bytes lie in memory: (length + 1) * 16 bits; a null wide string
	// packs its "") packed seven bits a byte by PackSevenBits into a
	// block of (bits + 6) / 7 bytes, then copied twice (strlen each time)
	// into the answer. Every byte but the last has its top bit set, so the
	// copies stop at the last, which holds only bits of the terminator
	// (0). A __fastcall (the answer in ECX, `wide` in EDX). Named by
	// behavior (0x7B82E0).
	static Wstring PackedFromWide(WideWstring const & wide);

	// (?) `bits` bits of `source` (bit i is bit i % 8 of byte i / 8) put
	// into `packed` seven to a byte: bits 0 to 6 of each byte, bit 7 a 1
	// before each further seven; each byte zeroed as it is reached. The
	// answer is the number of bytes reached (1 plus the 1 bits put in). A
	// __fastcall (`source` in ECX, `packed` in EDX, `bits` on the stack).
	// Named by behavior (0x4335E0).
	static int PackSevenBits(unsigned char const * source, unsigned char * packed, int bits);

	// The buffer, or "" when null.
	char const * PeekBuffer() const;
	char * PeekBuffer();

	// strlen of the buffer, 0 when null.
	std::size_t Length() const;

	// Wave 25b, the code no caller in the executable reaches (each named
	// by behavior, the narrow twins of WideWstring's where it has them):
	// (?) 0x7B4AC0: up to `count` characters of `text` appended (strncat
	// into a block of the length plus count plus one); the block is made
	// and the old one freed even for a null text. True.
	bool Concat(unsigned count, char const * text);
	// (?) 0x7B4B50: `other` appended ("" for a null one). True.
	bool Concat(Wstring const & other);
	// (?) 0x7B53B0: `size` characters into `out` (strncpy), the part past
	// the string's end filled with spaces, then a terminator at
	// out[size]. A null string is measured through null in the original
	// (a fault; FIX WstringPaddedNull copies only the spaces).
	void Copy_Padded(char * out, unsigned size) const;
	// (?) 0x7B54D0: `text` inserted at `position` (clamped to the length);
	// a null string takes a copy of `text`. True. The narrow twin of
	// WideWstring::Insert.
	bool Insert(char const * text, unsigned position);
	// (?) 0x7B5640: `ch` inserted at `position` (clamped to the length); a
	// null string takes the one-character string. `ch` 0 inserts nothing
	// (it is catted on), but the buffer is made again. True. The narrow
	// twin of WideWstring::InsertChar.
	bool InsertChar(char ch, unsigned position);
	// (?) 0x7B5AB0: character `index` set to `ch`: false (nothing done) at
	// or past the end (strlen; a null string is measured through null in
	// the original, a fault; FIX WstringSetCharNull fails it).
	bool SetChar(char ch, unsigned index);
	// (?) 0x7B60E0: the line from `start` into `line`: up to the first CR
	// or LF (strchr of "\r\n"), a CR LF pair taken as one, the end
	// character kept (the string's terminator when there is none); the
	// index after it is answered. -1 when `start` is at or past the end
	// (0 for a null string). `line` is set twice (the rest of the string,
	// then the cut), each through operator=.
	int GetLine(int start, Wstring & line) const;
	// (?) 0x7B6670: Contains with `other`'s text ("" for a null one).
	bool Contains(Wstring const & other) const;

	char * Buffer;  // +0x00
};

class WideWstring;

// `left` + `right` as a new string; a null Wstring reads as "".
Wstring operator+(char const * left, Wstring const & right);
Wstring operator+(Wstring const & left, Wstring const & right);

class WideWstring;
// `left` + `right` as a new wide string (0x7B8090, the wide twin of
// operator+(char const *, Wstring const &)): a null `left` reads as u"",
// a null right string as u"".
WideWstring operator+(WideChar const * left, WideWstring const & right);

// The 16-bit-character counterpart (Wstring_base<wchar_t> in YRpp); the
// empty string it hands out for a null buffer is at 0x887734. Converted
// from gamemd 0x7B66C0-0x7B71B0.
class WideWstring
{
public:
	WideWstring();
	explicit WideWstring(WideChar const * text);  // copy of `text`; u"" for null
	WideWstring(WideWstring const & other);       // copy; null stays null
	~WideWstring();

	WideWstring & operator=(WideChar const * text);
	// As Wstring's: a null other makes this u"", two nulls stay null.
	WideWstring & operator=(WideWstring const & other);

	bool operator==(WideChar const * text) const;
	bool operator==(WideWstring const & other) const;

	bool Concat(WideChar const * text);
	WideWstring & operator+=(WideChar const * text);
	WideWstring & operator+=(WideWstring const & other);
	WideWstring operator+(WideChar const * right) const;
	WideWstring operator+(WideWstring const & right) const;

	bool TrimRange(int start, int count);
	bool RemoveCharacter(WideChar ch);
	void RemoveSpaces();
	void TrimTrailingCharacters(WideWstring const & other);
	void ReleaseBuffer();
	void Reverse(int size);

	// Three byte-identical copies in the executable (0x7B7110 / 0x7B7150 /
	// 0x7B7180); which is operator[] is a guess.
	WideChar GetChar(unsigned index) const;
	WideChar operator[](unsigned index) const;

	// wcslen of the buffer, 0 when null.
	std::size_t Length() const;

	// The buffer, or u"" when null.
	WideChar const * PeekBuffer() const;
	WideChar * PeekBuffer();

	// (?) Replaces the buffer with a copy of `text` (u"" for null) and
	// answers true; the wide twin of Wstring::Set. Named by behavior
	// (0x7B7600).
	bool Set(WideChar const * text);

	// (?) Every occurrence of `what` replaced with `with` (null `with`
	// removes them); the result is never a null string. Answers true. The
	// wide twin of Wstring::ReplaceAll, with a quirk of its own: the text
	// before each match is appended at twice its length (see the
	// definition). An empty `what` makes the original loop forever; here
	// nothing is replaced. Named by behavior (0x7B73F0, wave 20a).
	bool ReplaceAll(WideChar const * what, WideChar const * with);

	// (?) Inserts `text` at `position` (clamped to the length); a null
	// string just takes a copy of `text`. Answers true. Named by behavior
	// (0x7B71D0).
	bool Insert(WideChar const * text, unsigned position);

	// (?) Whether every code unit fits a byte (also true for a null
	// string). Named by behavior (0x7B7D90).
	bool IsNarrowable() const;

	// (?) The decimal text of `value`, the wide twin of Wstring::FromInteger
	// (0x7B7DD0): swprintf(L"%d") into a 32-character stack buffer, then a
	// copy of it. Like the narrow one it sets Buffer to null before
	// allocating and never frees the old buffer (a constructor's shape; as
	// a method on a live string it leaks, kept). Named by behavior.
	void OPENYR_FASTCALL FromInteger(int value);

	// (?) A lower-cased copy (0x7B7740, a thiscall with the result object
	// on the stack): the buffer copied, each code unit 'A' to 'Z' lowered
	// through the runtime's tolower (0x7CAFF4: the ASCII fast path, so
	// plus 0x20) while the copy's length is re-measured every step, the
	// copy copied again into the result and freed; a null string gives a
	// null result. The wide twin of Wstring::LowerCopy. Named by behavior.
	WideWstring LowerCopy() const;

	// (?) Replaces the buffer with the wide form of `narrow` (each byte
	// widened, through CharToWideString); a null narrow string gives u"".
	// Named by behavior (0x7B7ED0). The old buffer is leaked, as in the
	// original (FIX WideWstringFromNarrowLeak frees it).
	void OPENYR_FASTCALL FromNarrow(Wstring const & narrow);

	// The wide twins of Wstring's members of the same names (wave 22u):
	// Replace keeps the first `size` characters of `text` (none for null)
	// in a block of size + 1; ToLower / ToUpper fold 'A' to 'Z' / 'a' to
	// 'z' in place (the length measured every step); UpperCopy leaves this
	// alone (a null string gives a null result); Resize keeps the first
	// `length` characters (a null string becomes u""); ResizeToChar keeps
	// what precedes the first `ch` (false for a null string or no `ch`);
	// GetToken as Wstring's; ToInteger is wcstol base 10 (0 for a null
	// string); FromInteger pads to `leadingZeros` digits ("%0Nd"), leaking
	// the old buffer like FromInteger(int).
	bool Replace(unsigned size, WideChar const * text);
	void ToLower();
	void ToUpper();
	WideWstring UpperCopy() const;
	bool Resize(unsigned length);
	bool ResizeToChar(WideChar ch);
	int GetToken(int start, WideChar const * delimiters, WideWstring & token) const;
	int ToInteger() const;
	void OPENYR_FASTCALL FromInteger(int value, int leadingZeros);

	// (?) Character `index` set to `ch`: false (nothing done) at or past
	// the end (wcslen; a null string is not tested and fails in the
	// original). Named by behavior (0x7B7660).
	bool SetChar(WideChar ch, unsigned index);

	// (?) `ch` inserted at `position` (clamped to the length); a null
	// string takes the one-character string. `ch` 0 inserts nothing (it is
	// appended with wcscat), but the buffer is made again. Answers true.
	// Named by behavior (0x7B72F0).
	bool InsertChar(WideChar ch, unsigned position);

	// Wave 25b, the code no caller in the executable reaches (each named
	// by behavior, the wide twins of Wstring's members of the same names):
	// 0x7B6800 / 0x7B6840: false when both are null, true when one is,
	// else whether wcscmp differs.
	bool operator!=(WideChar const * text) const;
	bool operator!=(WideWstring const & other) const;
	// (?) 0x7B69F0: up to `count` characters of `text` appended (wcsncat;
	// the block asks for four bytes a character, twice what it needs);
	// the block is made even for a null text. True.
	bool Concat(unsigned count, WideChar const * text);
	// (?) 0x7B6A60: `other` appended (u"" for a null one). True.
	bool Concat(WideWstring const & other);
	// (?) 0x7B6EE0: the leading characters found in `other` (u"" for a
	// null one) cut off (TrimRange).
	void TrimToFirstDifference(WideWstring const & other);
	// (?) 0x7B70B0: `size` characters into `out` (wcsncpy), the part past
	// the string's end filled with spaces, a terminator at out[size]. A
	// null string faults in the original (FIX WideWstringPaddedNull).
	void Copy_Padded(WideChar * out, unsigned size) const;
	// (?) 0x7B7C00: GetLine as Wstring's. Quirk kept: each character is
	// looked for in the narrow "\r\n" with strchr, which takes its low
	// byte only, so a character whose low byte is 0x0D, 0x0A or 0 ends the
	// line too (the CR LF pair is compared whole).
	int GetLine(int start, WideWstring & line) const;
	// (?) 0x7B8250: whether a character of `characters` is in the string
	// (wcscspn below wcslen); false for a null string or null characters.
	bool Contains(WideChar const * characters) const;
	// (?) 0x7B8290: the same with `other`'s text (u"" for a null one).
	bool Contains(WideWstring const & other) const;

	WideChar * Buffer;  // +0x00
};

#include "runtime/vectorclass.h"

// The vectors of Wstring (MultiMission's game modes): the executable's
// VectorClass<Wstring> and DynamicVectorClass<Wstring> (vtables 0x7F1294,
// 0x7F12B4) hold their items in an array new block (the count in the word
// before the first item, each item built by Wstring::Wstring 0x7B4620 and
// destroyed by ~Wstring 0x7B46F0), not in the raw block of the template
// bodies, so their storage functions are their own (ledger/vectors.tsv:
// "differs"), defined in wstring.cpp. Nothing in the game copies these
// vectors: the copy constructors and assignments are deleted here, since
// the template bodies' raw blocks would not pair with these frees.
template<> VectorClass<Wstring>::VectorClass(VectorClass<Wstring> const & other) = delete;
template<> VectorClass<Wstring> & VectorClass<Wstring>::operator=(VectorClass<Wstring> const & other) = delete;
template<> DynamicVectorClass<Wstring>::DynamicVectorClass(DynamicVectorClass<Wstring> const & other) = delete;
template<> DynamicVectorClass<Wstring> & DynamicVectorClass<Wstring>::operator=(DynamicVectorClass<Wstring> const & other) = delete;
template<> VectorClass<Wstring>::VectorClass(int capacity, Wstring * items);
template<> VectorClass<Wstring>::~VectorClass();
template<> bool VectorClass<Wstring>::SetCapacity(int capacity, Wstring * items);
template<> void VectorClass<Wstring>::Clear();
template<> bool DynamicVectorClass<Wstring>::SetCapacity(int capacity, Wstring * items);
template<> void DynamicVectorClass<Wstring>::Clear();
