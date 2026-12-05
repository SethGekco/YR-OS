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
class TargetClass;
class TechnoTypeClass;
struct AbilitiesStruct;
enum class AbstractType : int;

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

		// (?) The entry `key` names (its CRC looked up in EntryIndex, the
		// table sorted first when needed and the pair found kept), or null
		// (also for a null key). Named by behavior.
		INIEntry * Find_Entry(char const * key);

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

	// (?) The integer list `key` of `section` (the executable's other
	// TypeList<int> reader, a __thiscall with `result` first and `defaults`
	// by value): the value (up to 511 characters) split at commas, each
	// piece's atoi appended in order (growth 10); an empty piece ends the
	// list. Without a value, a copy of `defaults` (its Count and
	// CapacityIncrement too). The list is made in `result`, which must be
	// empty; answers `result`. Named by behavior. Not modelled, as in
	// ReadSoundList: the TypeList's word at +0x18 and the freeing of the
	// by-value `defaults`.
	DynamicVectorClass<int> * ReadIntegerList(DynamicVectorClass<int> * result, char const * section, char const * key,
		DynamicVectorClass<int> const & defaults);

	// (?) The class id `key` of `section`: the value (up to 127
	// characters, trimmed) as a registry-format class id
	// "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}" (ole32's CLSIDFromString);
	// `defaultValue` without a section, key or value, or when the text does
	// not convert. Named by behavior (the warheads' Locomotor key).
	ClassID ReadClassID(char const * section, char const * key, ClassID defaultValue);

	// (?) Three floats "x,y,z" (up to 511 characters, split at commas, each
	// atof'd and stored as a float) into `result`; with no value a copy of
	// the three of `defaultValue`. Answers `result`. Named by behavior
	// (ParticleSystemTypeClass::LoadFromINI reads SpawnDirection with it).
	float * Read3Floats(float * result, char const * section, char const * key, float const * defaultValue);

	// The powerup a key names (YRpp's name): the value (127 characters at
	// most) looked up by Powerups::FindIndex, which answers 0 (Money) for
	// an unknown name; `defaultValue` without a value.
	int ReadPowerup(char const * section, char const * key, int defaultValue);

	// The movie a key names (the ledger's name): the value (127 characters
	// at most) looked up by Movies::FindIndex; `defaultValue` without a
	// value or for a name not in the list.
	int ReadMovie(char const * section, char const * key, int defaultValue);

	// The houses a key names, as a bit field (the ledger's name): with a
	// value (127 characters at most), the bits 1 << (index & 31) of each
	// comma-separated piece's HouseClass::FindIndexByName (-1, an unknown
	// name, sets bit 31); `defaultValue` without one.
	unsigned int ReadHousesList(char const * section, char const * key, unsigned int defaultValue);

	// (?) The house types a key names (the executable's TypeList<int>
	// reader for [Sides], `defaults` by value): the value (up to 127
	// characters) split at commas; a piece that is a country's name or ID
	// (HouseTypeClass::FindIndexOfName) appends its index, else a side's
	// (SideClass::FindIndex) appends all of that side's house types, else
	// nothing; an empty piece ends the list (growth 10). Without a value, a
	// copy of `defaults`. The list is made in `result`, which must be
	// empty; answers `result`. Named by behavior. Not modelled, as in
	// ReadSoundList: the TypeList's word at +0x18 and the freeing of the
	// by-value `defaults`.
	DynamicVectorClass<int> * ReadHouseTypeList(DynamicVectorClass<int> * result, char const * section,
		char const * key, DynamicVectorClass<int> const & defaults);

	// (?) The techno types a key names (the executable's
	// TypeList<TechnoTypeClass*> reader, `defaults` by value): the value
	// (up to 511 characters) split at commas, each piece's first type of
	// TechnoTypeClass::Array with that ID (compared without case) appended,
	// an unknown name passed over; an empty piece ends the list (growth
	// 10). Without a value, a copy of `defaults`. Made in `result`, which
	// must be empty; answers `result`. Named by behavior. Not modelled, as
	// in ReadHouseTypeList: the freeing of the by-value `defaults`.
	DynamicVectorClass<TechnoTypeClass *> * ReadTechnoTypeList(DynamicVectorClass<TechnoTypeClass *> * result,
		char const * section, char const * key, DynamicVectorClass<TechnoTypeClass *> const & defaults);

	// (?) The colours a key names (the executable's TypeList<RGBClass>
	// reader; ParticleTypeClass's ColorList, `defaults` by value):
	// "(r,g,b),(r,g,b)..." (up to 511 characters) cut at every comma and
	// read three pieces at a time: the first after its first character,
	// the third with its last character cut, each through atoi and kept
	// as its low byte; a colour whose second or third piece is missing or
	// empty is not appended. An empty piece where a colour starts ends the
	// list (growth 10). Without a value, a copy of `defaults`. Made in
	// `result`, which must be empty; answers `result`. Named by behavior.
	// Not modelled, as in ReadHouseTypeList: the freeing of the by-value
	// `defaults`. The colour vectors' functions are in
	// particle/particletypeclass.h, which callers include.
	DynamicVectorClass<ColorStruct> * ReadColorList(DynamicVectorClass<ColorStruct> * result,
		char const * section, char const * key, DynamicVectorClass<ColorStruct> const & defaults);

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

	// (?) A percentage kept in 256ths: the integer (-1 by default) held to
	// 0 .. 100, times 256, divided by 100 (truncated), at most 255;
	// `defaultValue` (already in 256ths) when the value is -1 or missing.
	// Named by behavior; the rules read [CombatDamage] Incoming with it.
	int ReadPercent256(char const * section, char const * key, int defaultValue);

	// Wave 26 (w26a03): writers and readers no caller in the executable
	// reaches, each paired with a reader or writer above. Each answers
	// WriteString's (or WriteInteger's, WriteDouble's, WriteHex's) answer.
	// Named by behavior.

	// (?) Leptons written as cells: the value times 1/256 (WriteDouble).
	bool WriteLeptons(char const * section, char const * key, int value);

	// (?) A turn in 256ths written in degrees: value * 360 / 256 (toward
	// zero) as "%d".
	bool WriteFacingDegrees(char const * section, char const * key, int value);

	// (?) Degrees (atoi of up to 31 characters) read as 256ths of a turn:
	// times 256, divided by 360 toward zero; `defaultValue` without a
	// value.
	int ReadFacingDegrees(char const * section, char const * key, int defaultValue);

	// (?) A cell "x,y" (up to 63 characters, "%d,%d"); the default without
	// a value. Quirk kept: the numbers are scanned into the argument slots
	// of `key` and `section`, so a number the text does not give is the
	// low half of that pointer.
	CellStruct * ReadCell(CellStruct * result, char const * section, char const * key, CellStruct const * defaultValue);

	// (?) A cell written as "%d,%d".
	bool WriteCell(char const * section, char const * key, CellStruct const * value);

	// (?) 256ths written as a percentage: value * 100 / 256 (toward zero)
	// through WriteInteger (format 0).
	bool WritePercent256(char const * section, char const * key, int value);

	// (?) ReadHex's answer stored in `result` (a four-byte value returned
	// through the caller's storage); answers `result`.
	int * ReadHexInto(int * result, char const * section, char const * key, int defaultValue);

	// (?) WriteHex of `value` (a forwarder).
	bool WriteHexValue(char const * section, char const * key, int value);

	// (?) The IDs of the countries whose bit (their ArrayIndex, +0xB8,
	// masked to five bits) is set in `countries`, joined with "," in
	// HouseTypeClass's array order (its Items and Count read once);
	// nothing written (true) when no name was added. The pair of
	// ReadHouseTypesList.
	bool WriteHouseTypesList(char const * section, char const * key, unsigned countries);

	// (?) The armor name of armor type `value` (the table at 0x7E5210),
	// unchecked: 11 and on read the powerup names after it (0x7E523C).
	bool WriteArmorType(char const * section, char const * key, int value);

	// (?) The ID of side `value` (unchecked), "<none>" for -1.
	bool WriteSide(char const * section, char const * key, int value);

	// (?) The name of powerup `value` (Powerups::Effects, unchecked).
	bool WritePowerup(char const * section, char const * key, int value);

	// (?) The building types a value names (up to 127 characters), as bits
	// of every comma-separated piece (an empty piece ends the list):
	// POWER 0x80000000, FACTORY 0x40000000, BARRACKS 0x20000000, RADAR
	// 0x10000000 (case ignored), and 1 << the index (masked to five bits)
	// of a building type of that ID; `defaultValue` without a value.
	unsigned ReadBuildingsList(char const * section, char const * key, unsigned defaultValue);

	// (?) The IDs of the first 32 building types whose bit (their index) is
	// set in `buildings`, joined with ","; written even when empty. Quirk
	// kept: the reader's POWER, FACTORY, BARRACKS and RADAR bits come back
	// as the building types 31, 30, 29 and 28.
	bool WriteBuildingsList(char const * section, char const * key, unsigned buildings);

	// (?) The names of the list's sounds (VocClass::GetName), joined with
	// ",". The executable takes the list by value (its Count read once)
	// and frees it; it stays the caller's here.
	bool WriteSoundList(char const * section, char const * key, DynamicVectorClass<int> const & list);

	// (?) The infantry or vehicle types a value names (up to 511
	// characters, searched in that order; an empty piece ends the list,
	// an unknown name is passed over), each kept as a packed target: the
	// TargetClass of the type, its kind in the top byte and its id in the
	// low 24 bits; a target of kind 0 is passed over. Without a value, a
	// copy of `defaults`. As ReadSoundList otherwise.
	DynamicVectorClass<int> * ReadTargetList(DynamicVectorClass<int> * result, char const * section, char const * key,
		DynamicVectorClass<int> const & defaults);

	// (?) The IDs of the techno types the list's packed targets name
	// (TargetClass::As_TechnoType, unchecked), joined with ","; the list's
	// Items and Count are read again on every pass.
	bool WriteTargetList(char const * section, char const * key, DynamicVectorClass<int> const & list);

	// (?) The IDs of the countries the list's indices name (unchecked),
	// joined with ","; the by-value list as in WriteSoundList. The pair of
	// ReadHouseTypeList.
	bool WriteHouseTypeList(char const * section, char const * key, DynamicVectorClass<int> const & list);

	// The prerequisites `key` names (YRpp's name; a __fastcall static with
	// the answer's storage in ECX, the INI in EDX and `defaults` by
	// value): with a value (127 characters at most), the pieces split at
	// commas (an empty piece ends the list), each POWER, FACTORY, BARRACKS,
	// RADAR, TECH or PROC (any case) as -1 .. -6 and any other a building
	// type's index (BuildingTypeClass::FindIndex; an unknown name is passed
	// over), growth 10; without one, a copy of `defaults`. The list is made
	// in `result`, which must be empty; answers `result`. Not modelled, as
	// in ReadIntegerList: the TypeList's word at +0x18.
	static DynamicVectorClass<int> * GetPrerequisites(DynamicVectorClass<int> * result, INIClass * ini,
		char const * section, char const * key, DynamicVectorClass<int> const & defaults);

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

	// The kind of object a key names (YRpp: ReadFactory): the value (31
	// characters at most; the default is the name of `defaultValue`,
	// AbstractClass::GetRTTIName) looked up among the kind names
	// (AbstractClass::GetRTTIType, without case); a name not in the table
	// gives AbstractType::None.
	AbstractType ReadRTTIName(char const * section, char const * key, AbstractType defaultValue);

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

	// The writers and readers below are converted in ini/iniwriters.cpp
	// (wave 15a). The "(?)" names are chosen by behavior.

	// (?) Writes the ID of colour scheme `index` (ColorScheme::Array,
	// unchecked in the original; an index outside the array writes the
	// empty text here, which removes the key).
	void WriteColorString(char const * section, char const * key, int index);

	// The announcement a key names (YRpp's name): the value (99 characters
	// at most, empty by default) looked up with VoxClass::FindIndex, whose
	// answer (-1 for an unknown name) is returned; `defaultValue` for an
	// empty value.
	int ReadVoxName(char const * section, char const * key, int defaultValue);

	// (?) Writes the PlainName of every house whose bit (its ArrayIndex,
	// masked to five bits) is set in `houses`, joined with ",", in
	// HouseClass's array order. Nothing is written (true) when no name was
	// added; otherwise WriteString's answer.
	bool WriteHousesList(char const * section, char const * key, unsigned houses);

	// (?) Writes movie `index`'s name (MovieInfo::Array), "<none>" for an
	// index the array does not hold (compared unsigned).
	void WriteMovie(char const * section, char const * key, unsigned index);

	// (?) Writes theater `index`'s ID ("TEMPERATE" ...; Theater::Array).
	void WriteTheater(char const * section, char const * key, int index);

	// The theme a key names (YRpp's name): the value (127 characters at
	// most) looked up with ThemeClass::FindIndex (-1 for an unknown name);
	// `defaultValue` without a value.
	int ReadTheme(char const * section, char const * key, int defaultValue);

	// (?) Writes theme `index`'s name (ThemeClass::GetName).
	void WriteTheme(char const * section, char const * key, int index);

	// (?) Writes edge `index`'s name: North, East, South, West, Air.
	void WriteEdge(char const * section, char const * key, int index);

	// (?) Writes the list's Count numbers ("%d"), joined with ",".
	void WriteIntegerList(char const * section, char const * key, DynamicVectorClass<int> const & list);

	// (?) Writes the IDs of the list's Count types, joined with ",". A
	// template here (each list of type pointers in the executable is passed
	// to the one function); defined in ini/initypelist.h.
	template<class T>
	void WriteTypeList(char const * section, char const * key, DynamicVectorClass<T> const & list);

	// The infantry, vehicle, aircraft or building type (searched in that
	// order) the value names (127 characters at most, "<none>" by
	// default); null for none (YRpp's name).
	TechnoTypeClass * GetTechnoType(char const * section, char const * key);

	// (?) Three comma-separated numbers (511 characters at most), each
	// stored only when its piece is there (atoi).
	void Read3Integers(char const * section, char const * key, int * first, int * second, int * third);

	// (?) Writes three numbers as "%d,%d,%d".
	void Write3Integers(char const * section, char const * key, int first, int second, int third);

	// Whether the section exists (a null key) or has the key (YRpp's name).
	bool Exists(char const * section, char const * key);

	// (?) Writes the name of an abstract type ("Unit", "Building", ...;
	// AbstractClass::GetRTTIName).
	void WriteRTTIName(char const * section, char const * key, AbstractType type);

	// (?) Writes sound `index`'s name (VocClass::GetName); "<none>" when
	// the index's low byte is 0xFF.
	void WriteSound(char const * section, char const * key, int index);

	// (?) Writes the ID of the techno type `target` names
	// (TargetClass::As_TechnoType), "<none>" when it names none.
	void WriteTechnoType(char const * section, char const * key, TargetClass const & target);

	// (?) "x,y,z" (511 characters at most) through strtok and atoi into
	// `result`; a copy of `defaultValue` without a value. Kept: a value
	// with fewer than three pieces faults (atoi of null; FIX
	// ReadCoordinatesMissingPiece: a missing piece reads as 0).
	CoordStruct * ReadCoordinates(CoordStruct * result, char const * section, char const * key, CoordStruct const * defaultValue);

	// The readers and writers of the kinds in rules/nametables.h (wave
	// 15a; ini/iniwriters.cpp). Each reader's text is at most 31 or 127
	// characters as noted.

	// The category the value names (31 characters; the default is the
	// short name of category `defaultValue`), by short or long name; -1
	// for an unknown name (YRpp's name).
	int ReadCategory(char const * section, char const * key, int defaultValue);

	// (?) Writes category `value`'s short name; category 0 (Soldier) is
	// not written at all (false). Otherwise WriteString's answer.
	bool WriteCategory(char const * section, char const * key, int value);

	// The superweapon type the value names (31 characters; the default
	// text is type `defaultValue`'s ID, empty for -1), its index in
	// SuperWeaponTypeClass::Array or -1 (YRpp's name). The original reads
	// the default type unchecked; an index outside the array gives the
	// empty default here.
	int ReadSWType(char const * section, char const * key, int defaultValue);

	// The build category the value names (31 characters; the default text
	// is the name of value `defaultValue`), its value or 0 (YRpp's name).
	int ReadBuildCat(char const * section, char const * key, int defaultValue);

	// (?) Writes the name of build category value `value`.
	void WriteBuildCat(char const * section, char const * key, int value);

	// The countries the value names (127 characters), as bits (1 << the
	// country's index) of every comma-separated piece; `defaultValue`
	// without a value (YRpp's name).
	unsigned ReadHouseTypesList(char const * section, char const * key, unsigned defaultValue);

	// The ground kind the value names (127 characters; the default text is
	// ground kind `defaultValue`'s name), GroundType::GetLandTypeFromName's
	// answer; `defaultValue` when the value (or default text) is empty
	// (YRpp's name).
	int ReadLandType(char const * section, char const * key, int defaultValue);

	// (?) Writes ground kind `value`'s name ("<none>" outside the twelve).
	void WriteLandType(char const * section, char const * key, int value);

	// The edge the value names (127 characters), -1 for an unknown name;
	// `defaultValue` without a value (YRpp's name).
	int ReadEdge(char const * section, char const * key, int defaultValue);

	// The movement kind the value names (127 characters; the default text
	// is kind `defaultValue`'s name), -1 for an unknown name;
	// `defaultValue` when the text is empty (YRpp's name).
	int ReadSpeedType(char const * section, char const * key, int defaultValue);

	// (?) Writes movement kind `value`'s name ("<none>" outside the eight).
	void WriteSpeedType(char const * section, char const * key, int value);

	// The layer the value names (127 characters; the default text is layer
	// `defaultValue`'s name), -1 for an unknown name; `defaultValue` when
	// the text is empty (YRpp's name).
	int ReadLayer(char const * section, char const * key, int defaultValue);

	// (?) Writes layer `value`'s name ("<none>" outside the five).
	void WriteLayer(char const * section, char const * key, int value);

	// The abilities the value names (127 characters, comma-separated; an
	// empty piece ends the list; unknown names are passed over): a flag
	// set for each, the others clear; a copy of `defaults` without a value
	// (YRpp's name).
	AbilitiesStruct * ReadAbilities(AbilitiesStruct * result, char const * section, char const * key, AbilitiesStruct const * defaults);

	// (?) The values of a section joined with one space between them into
	// `buffer` (its size `size`): each key in file order read as
	// ReadString does (with "" by default) into what is left of the
	// buffer, while more than one character is left. 0 with a size under
	// 2 (the buffer emptied when the size is 1). Answers the characters
	// written. The reverse of WriteTextBlock. Named by behavior.
	int ReadTextBlock(char const * section, char * buffer, std::size_t size);

	// (?) The number of sections (the section index's count). Named by
	// behavior.
	int Section_Count() const;

	// (?) The class id `id` written as registry text
	// "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}" (ole32's StringFromCLSID,
	// narrowed into 128 characters). Named after ReadClassID.
	bool WriteClassID(char const * section, char const * key, ClassID const * id);

	// (?) The Wstring forms of Write4Integers, WriteDouble and the "%X"
	// writer below.
	bool Write4Integers(Wstring & section, Wstring & key, int const * values);
	bool WriteDouble(Wstring & section, Wstring & key, double value);

	// (?) "%X" (upper-case hexadecimal, no prefix or suffix) and its
	// reader: the value scanned with "%x" over the default (a value that
	// does not scan answers the default). Named by behavior.
	bool WriteHex(char const * section, char const * key, int value);
	bool WriteHex(Wstring & section, Wstring & key, int value);
	int ReadHex(char const * section, char const * key, int defaultValue);

	// (?) A string table entry: the label `key` of `section` names (up to
	// 1,023 characters, trimmed), or `defaultLabel` when there is none,
	// looked up (StringTable::LoadString) and copied into `buffer` (`size`
	// units, the last one forced to 0). Answers the units copied. The
	// CCINIClass form without a default is 0x529160. Named after it.
	int ReadStringtableEntry(char const * section, char const * key, WideChar * buffer, char const * defaultLabel,
		std::size_t size);

	// (?) "x,y,z" written ("%d,%d,%d"), and the Wstring form of the reader
	// and the writer.
	bool WritePoint3D(char const * section, char const * key, CoordStruct const * value);
	bool WritePoint3D(Wstring & section, Wstring & key, CoordStruct const * value);
	CoordStruct & ReadPoint3D(CoordStruct & result, Wstring & section, Wstring & key, CoordStruct & defaultValue);

	// (?) Three floats "x,y,z" scanned with "%f,%f,%f" from the value (63
	// characters, trimmed) into `result`, the default's three without a
	// value; written with the same format. The Wstring forms too. Named by
	// behavior (Read3Floats is the other reader, 0x476340).
	float * ReadFloatPoint3D(float * result, char const * section, char const * key, float const * defaultValue);
	float * ReadFloatPoint3D(float * result, Wstring & section, Wstring & key, float const * defaultValue);
	bool WriteFloatPoint3D(char const * section, char const * key, float const * value);
	bool WriteFloatPoint3D(Wstring & section, Wstring & key, float const * value);

	// (?) The key's two numbers written as [PublicKey] (the modulus) and
	// [PrivateKey] (the exponent) blocks (WriteUUBlock of their DER
	// INTEGERs). Answers true. The reverse of GetPKey. Named by behavior.
	bool PutPKey(PKey const & key);

	// (?) Whether `line` is a section line: past its leading characters up
	// to the space, a '[' with a ']' after it. Named by behavior.
	static bool Is_Section_Line(char const * line);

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

	// The other way (YRpp's name): the section is cleared (Clear), then
	// `length` bytes of `buffer` go through a BufferStraw and a coding
	// Base64Straw, 70 characters at a time, into the entries "1", "2", ...
	// (WriteString). False, with nothing done, for a null section or
	// buffer or a length below 1; true otherwise.
	bool WriteUUBlock(char const * section, void * buffer, int length);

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
