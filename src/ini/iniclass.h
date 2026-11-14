#pragma once

#include "core/basicstructures.h"
#include "runtime/indexclass.h"
#include "runtime/list.h"
#include "runtime/structures.h"

#include <cstddef>

class FileClass;
class Pipe;
class PKey;
class Straw;
class Wstring;
class WideWstring;
template<class T>
class DynamicVectorClass;

// The INI file in memory: a list of sections, each a list of key=value
// entries, with a CRC index over the section names and over the keys of each
// section. Names and layout from YRpp CCINIClass.h; the methods are
// converted from gamemd 0x5256F0-0x52B750 and 0x535AA0.
//
// Lookups hash the name with the game's CRC (runtime/crc.h), so names are
// case-sensitive and two names with the same CRC are the same key. The last
// section asked for is cached by the *pointer* of the name string, not its
// text (CurrentSectionName), so the same name passed from a different
// buffer takes the slow path while the same buffer with new text takes the
// cached section.
//
// Section and entry strings are owned copies made with strdup and freed with
// free; comment nodes are new/delete.
class INIClass
{
public:
	struct INIComment
	{
		char * Value;       // +0x00  the comment line, without its "\r\n"
		INIComment * Next;  // +0x04
	};

	// One "key=value" line, 0x28 bytes.
	class INIEntry : public Node<INIEntry>
	{
	public:
		// The executable's argument order: the last three are the comment
		// column, then the two indentation columns.
		INIEntry(char * key, char * value, INIComment * comments, char * commentString,
			int commentCursor, int preIndentCursor, int postIndentCursor);
		~INIEntry() override;

		char * Key;              // +0x0C
		char * Value;            // +0x10
		INIComment * Comments;   // +0x14  comment lines above the entry
		char * CommentString;    // +0x18  the comment after ';' on the line, or null
		int PreIndentCursor;     // +0x1C  column of '=' (spaces are padded before it)
		int PostIndentCursor;    // +0x20  column the value starts at
		int CommentCursor;       // +0x24  column of ';'
	};

	// One "[name]" block, 0x44 bytes.
	class INISection : public Node<INISection>
	{
	public:
		// Takes ownership of `name`. Inlined into 0x528660 and 0x525A60.
		explicit INISection(char * name);
		~INISection() override;

		char * Name;                          // +0x0C
		List<INIEntry> Entries;               // +0x10
		IndexClass<INIEntry *> EntryIndex;    // +0x2C  key CRC -> entry
		INIComment * Comments;                // +0x40  comment lines above "[name]"
	};

	INIClass();
	virtual ~INIClass();

	INIClass(INIClass const &) = delete;
	INIClass & operator=(INIClass const &) = delete;

	// Reads INI text from `file` (through a 4,096-byte CacheStraw) into this
	// object. Lines are read 512 bytes at a time (Read_Line drops the rest
	// of a longer line); a last line without a newline is dropped. Into an
	// empty object: each "[name]" starts a section, "key=value" lines become
	// entries (an empty key or value is skipped), ';' starts a comment;
	// with `withComments` the comment lines are kept on the next entry (or
	// section, or as the line comments at the end) together with the
	// columns of '=', the value and ';', and sections without entries are
	// kept too; without it they are dropped. Into an object that already
	// has sections, every entry goes through WriteString (so a repeated key
	// replaces the earlier one), comments are never kept, the previous line
	// comments are forgotten, and a last line without a newline is used.
	// False when the text has no section (and no comments are kept) or
	// memory runs out (the object is then cleared); true otherwise.
	bool Load(Straw & file, bool withComments);

	// The same through a FileStraw over `file`.
	bool Load(FileClass & file, bool withComments);

	// Save(Pipe &) through a FilePipe over `file`.
	int Save(FileClass & file);

	// Forgets the cached section.
	void Reset();

	// With no section: removes everything, including the line comments.
	// With a section and no entry: removes that section. With both:
	// removes that entry. Always reports true.
	bool Clear(char const * section, char const * entry);

	// The section with that name, or null.
	INISection * GetSection(char const * section);

	// The entry under a section, or null (?). Named by behavior; YRpp's
	// Exists() is built on it.
	INIEntry * GetEntry(char const * section, char const * key);

	// Number of entries in a section (0 when absent).
	int GetKeyCount(char const * section);
	int GetKeyCount(Wstring & section);

	// The key of the entry at `index` in file order, or null.
	char const * GetKeyName(char const * section, int index);
	Wstring GetKeyName(Wstring & section, int index);

	// Copies the value (or `defaultValue`) into `buffer`, trimmed, and
	// returns its length. 0 with an empty buffer when there is nothing.
	int ReadString(char const * section, char const * key, char const * defaultValue, char * buffer, std::size_t size);

	// The Wstring form (?): the value (or the default) truncated to 1,022
	// characters and trimmed goes into `result` (the executable's hidden
	// fourth argument); returns its length. Named after the char form.
	int ReadString(Wstring & section, Wstring & key, Wstring & defaultValue, Wstring & result);

	// (?) The sound list `key` of `section` (the executable's
	// TypeList<int> reader, a __fastcall with `result` in ECX and the INI
	// in EDX, `defaults` by value): the value (up to 127 characters) split
	// at commas, each name looked up (VocClass::Find) and the index of each
	// sound found (VocClass::IndexOf) appended in order (growth 10); an
	// empty name ends the list, an unknown one is passed over. Without a
	// value, a copy of `defaults` (its Count and CapacityIncrement too).
	// The list is made in `result`, which must be empty; answers `result`.
	// Named by behavior. Not modelled: the TypeList's word at +0x18, which
	// the original leaves unset in `result`; and `defaults`, a copy the
	// callee frees in the original, stays the caller's here.
	DynamicVectorClass<int> * ReadSoundList(DynamicVectorClass<int> * result, char const * section, char const * key,
		DynamicVectorClass<int> const & defaults);

	// Replaces the entry (keeping its comments), creating the section when
	// needed; an empty or null value only deletes the entry. False when a
	// name is null or memory runs out.
	bool WriteString(char const * section, char const * key, char const * value);
	bool WriteString(Wstring & section, Wstring & key, Wstring & value);

	// "$1F" and "1Fh" are hexadecimal, anything else decimal.
	int ReadInteger(char const * section, char const * key, int defaultValue);
	int ReadInteger(Wstring & section, Wstring & key, int defaultValue);

	// `format` 1 writes "%Xh", 2 writes "$%X", anything else "%d".
	bool WriteInteger(char const * section, char const * key, int value, int format);
	bool WriteInteger(Wstring & section, Wstring & key, int value, int format);

	// The first letter decides: 0/F/N false, 1/T/Y true, else the default.
	bool ReadBool(char const * section, char const * key, bool defaultValue);
	bool WriteBool(char const * section, char const * key, bool value);
	bool WriteBool(Wstring & section, Wstring & key, bool value);

	// Parsed with "%f" (single precision); a '%' anywhere divides by 100.
	double ReadDouble(char const * section, char const * key, double defaultValue);
	bool WriteDouble(char const * section, char const * key, double value);

	// "x,y" (YRpp also calls this Read2Integers).
	Point2D & ReadPoint2D(Point2D & result, char const * section, char const * key, Point2D & defaultValue);
	Point2D & ReadPoint2D(Point2D & result, Wstring & section, Wstring & key, Point2D & defaultValue);
	bool Write2Integers(char const * section, char const * key, int const * values);
	bool Write2Integers(Wstring & section, Wstring & key, int const * values);

	// "x,y,z" (YRpp also calls this Read3Integers).
	CoordStruct & ReadPoint3D(CoordStruct & result, char const * section, char const * key, CoordStruct & defaultValue);

	// "a,b,c,d" (?). Named after Write2Integers; the default string is
	// "0,0,0,0" and the default values fill what the text leaves out.
	int * Read4Integers(int * result, char const * section, char const * key, int const * defaultValue);
	int * Read4Integers(int * result, Wstring & section, Wstring & key, int const * defaultValue);
	bool Write4Integers(char const * section, char const * key, int const * values);

	// "hh:mm:ss" in sixtieths of a second.
	int ReadTime(char const * section, char const * key, int defaultValue);
	bool WriteTime(char const * section, char const * key, int value);

	// The value as comma-separated hexadecimal code units ("48,69,").
	int ReadUnicodeString(char const * section, char const * key, WideChar const * defaultValue, WideChar * buffer, std::size_t size);
	bool WriteUnicodeString(char const * section, char const * key, WideChar const * text);
	bool WriteUnicodeString(Wstring & section, Wstring & key, WideWstring & text);

	// (?) A distance given in cells, answered in leptons: the value read as
	// a double (ReadDouble, -1 by default) times 256, truncated;
	// `defaultValue` (already leptons) when the value is exactly -1 or
	// missing. Named by behavior; the rules read AISuperDefenseDistance
	// with it.
	int ReadLeptons(char const * section, char const * key, int defaultValue);

	// The country a key names (YRpp's name): the value (127 characters at
	// most, empty by default) as a multiplayer slot name ("<Player @ A>"
	// .. "<Player @ H>", answered as 4475 .. 4482), else the index of the
	// country of that name or ID; a name no country has makes a new
	// HouseTypeClass of that ID, whose place in HouseTypeClass::Array is
	// answered (-1 when it did not join). `defaultValue` without a value.
	int ReadHouseType(char const * section, char const * key, int defaultValue);

	// An armor type by name (YRpp's name): the value (127 characters at
	// most) looked up among the eleven armor names (none, flak, plate,
	// light, medium, heavy, wood, steel, concrete, special_1, special_2;
	// compared without case); the default is the index whose name stands
	// in for a missing key. A name not in the list gives 0 (none).
	int ReadArmorType(char const * section, char const * key, int defaultValue);

	// Writes a country under the key: "<random>" for -2 and -3, the
	// multiplayer slot name for 4475 .. 4482 (HouseClass::GetPlayerAtName),
	// the country's ID for a valid index, and "<none>" for anything else
	// (-1 and indices outside the array). YRpp's name.
	void WriteHouseType(char const * section, char const * key, int value);

	// The side a key names: the value (127 characters at most) as a
	// SideClass ID; a name no side has makes a new SideClass, whose place
	// in SideClass::Array is answered (-1 when it did not join).
	// `defaultValue` without a value. YRpp's name.
	int ReadSide(char const * section, char const * key, int defaultValue);

	// The colour scheme a key names: the value (31 characters at most;
	// the default is the name of scheme `defaultValue`) is compared with
	// every scheme's ID (case folded) and the first match whose ShadeCount
	// is not 1 is answered; `defaultValue` when none matches. The
	// original reads the default scheme without a bounds check; here an
	// index outside ColorScheme::Array gives an empty default. YRpp's name.
	int ReadColorString(char const * section, char const * key, int defaultValue);

	// Replaces the section with `text` cut into numbered lines ("1", "2",
	// ...) of at most 75 characters, broken at whitespace (?). Named by
	// behavior.
	bool WriteTextBlock(char const * section, char const * text);

	// Decodes the section's values as one base64 text into `buffer` (at
	// most `length` bytes; YRpp's name). Every entry in file order (the key
	// names do not matter) gives its value, cut to 127 characters and
	// trimmed, to a decoding Base64Pipe chained to a BufferPipe; the pipe
	// cuts the text into blocks of four characters as they come, so a
	// character the decoder skips (a space inside a value) shifts the
	// groups. Answers the bytes written; 0 for a null section.
	int ReadUUBlock(char const * section, void * buffer, int length);

	// (?) The cipher key in this INI: the exponent from the [PrivateKey]
	// block, or with `fast` the number 65537 (no block read), then the
	// modulus from the [PublicKey] block (DER INTEGERs, PKey::DecodeExponent
	// and DecodeModulus). Both go through one 512-byte buffer, so a missing
	// block leaves the previous text to decode. Named by behavior.
	PKey GetPKey(bool fast);

	// Writes the whole file to `pipe` with "\r\n" line ends and returns the
	// number of bytes written (?). Named by behavior.
	int Save(Pipe & pipe);

	// The column of the first '=', of the first non-blank after it, and of
	// the ';' of a line (0 when absent; a tab advances to the next multiple
	// of eight). Returns the text after the ';', or null (?). Named by
	// behavior; feeds the cursors of INIEntry when a file is read.
	static char * ScanLineCursors(char const * line, int & equalsCursor, int & valueCursor, int & commentCursor);

	// Cuts the line at its first ';' and trims it (?). Named by behavior.
	static void StripComments(char * line);

	char * CurrentSectionName;               // +0x04  the pointer last looked up
	INISection * CurrentSection;             // +0x08
	List<INISection> Sections;               // +0x0C
	IndexClass<INISection *> SectionIndex;   // +0x28  name CRC -> section
	INIComment * LineComments;               // +0x3C  comment lines after the last section

private:
	// The section lookup every reader inlines: the cached section when
	// `section` is the cached pointer, else by CRC (caching the result).
	INISection * FindSection(char const * section);

	// The entry lookup every reader inlines.
	static INIEntry * FindEntry(INISection * section, char const * key);
};
