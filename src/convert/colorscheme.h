#pragma once

#include "color/colorstruct.h"
#include "convert/bytepalette.h"
#include "runtime/hashiterator.h"
#include "runtime/hashstring.h"
#include "runtime/hashtable.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class ConvertClass;
class LightConvertClass;
class Surface;

// A house colour (YRpp ColorScheme.h, the [Colors] of the rules; 0x33C
// bytes): a palette whose entries 16 to 31 are sixteen shades of the base
// colour, and the LightConvertClass that draws through it. Most schemes
// exist twice, once per shade count (YRpp: 1 and 53); the pair of name and
// shade count identifies one. Every scheme the game makes lists itself in
// Array.
//
// The base colour's three bytes are hue, saturation and value, not red,
// green and blue (YRpp declares a ColorStruct; the shade code hands the
// bytes to HsvColor::ToRgb).
//
// (color/colorscheme.h holds PlayerColorToColorScheme, the table that maps
// a player colour slot to an index into Array.)
// (?) The theater's unit palette as read (UNIT<theater>.PAL, loaded and
// widened to eight bits by Theater::Init, not converted): the palette the
// [Colors] schemes are built over (RulesClass::Read_Colors). Named by
// behavior; it lives here until the file system's palettes have a header
// (MERGE, beside FileSystem::TEMPERAT_PAL).
namespace FileSystem {
extern BytePalette UnitPalette; // 0x886380
} // namespace FileSystem

class ColorScheme
{
public:
	// (?) A scheme with a black palette, no name, no LightConvert and a
	// shade count of 1; the index fields from +0x314 on are left as the
	// block held them (zero here). It appends itself to Array (when the
	// vector takes it) and ArrayIndex becomes Array's count afterwards.
	ColorScheme();

	// The scheme `id` (a copy of the name is kept): Colors becomes `pal1`
	// with the sixteen shades of `baseColor` at 16 to 31, and LightConvert
	// a new LightConvertClass of `shadeCount` rows over Colors and `pal2`
	// on ScreenSurface::Primary, lit (1000, 1000, 1000), where the light
	// applies to every colour but 240 to 254 (RemapTinted). With
	// `addToArray` the scheme appends itself to Array (when the vector
	// takes it) and ArrayIndex becomes Array's count afterwards: one more
	// than its index (YRpp notes the same); without, ArrayIndex is left as
	// the block held it (zero here).
	ColorScheme(char const * id, ColorStruct const & baseColor, BytePalette const & pal1, BytePalette const & pal2,
		int shadeCount, bool addToArray);

	// Frees the name and the LightConvert and leaves Array.
	~ColorScheme();

	ColorScheme(ColorScheme const &) = delete;
	ColorScheme & operator=(ColorScheme const &) = delete;

	// (?) Two schemes compared by ID without regard to case (_stricmp,
	// 0x7C8D20): equal (1) or not. Nothing calls either. Named by
	// behavior.
	bool operator==(ColorScheme const & other) const;
	bool operator!=(ColorScheme const & other) const;

	// (?) Throws the LightConvert away and makes it again, over `pal1`
	// and `pal2` as the constructor does, lit (`red`, `green`, `blue`).
	// Named by behavior.
	void RemakeLightConvert(BytePalette const * pal1, BytePalette const * pal2, int red, int green, int blue);

	// (?) What the constructor makes its LightConvert with: `colors`
	// becomes a copy of `source` whose entries 16 to 31 are the shades of
	// `baseColor` (see Shade), then a new LightConvertClass over `colors`
	// and `pal2` on `surface` with `shadeCount` rows, lit (`red`, `green`,
	// `blue`), blitters made, `indexesToIgnore` as given. Null when the
	// block cannot be had. A __fastcall in the executable (`baseColor` in
	// ECX, `source` in EDX). Named by behavior.
	static LightConvertClass * MakeLightConvert(ColorStruct const * baseColor, BytePalette const * source,
		BytePalette const * pal2, BytePalette * colors, Surface * surface, int shadeCount, int red, int green,
		int blue, unsigned char const * indexesToIgnore);

	// (?) The same shades in a copy of `source` kept on the stack, which
	// is also stored in `colorsOut` when that is given; answers a new
	// ConvertClass of one row over the copy and `eightBitPalette` on
	// `surface`, blitters made. Null when the block cannot be had. A
	// __fastcall in the executable; nothing in the pseudocode calls it.
	// Named by behavior.
	static ConvertClass * MakeConvert(ColorStruct const * baseColor, BytePalette const * source,
		BytePalette const * eightBitPalette, Surface * surface, BytePalette * colorsOut);

	// The index in Array of the scheme `id` with `shadeCount` rows; when
	// there is none it is made (with the arguments given, listed) and its
	// index answered. YRpp declares the result a pointer; the executable
	// answers the index. A __fastcall in the executable (`id` in ECX,
	// `baseColor` in EDX).
	static int FindByName(char const * id, ColorStruct const & baseColor, BytePalette const & pal1,
		BytePalette const & pal2, int shadeCount);

	// The scheme `id` with `shadeCount` rows, or null. A __fastcall in the
	// executable (YRpp spells it inline).
	static ColorScheme * Find(char const * id, int shadeCount);

	// Its index in Array, or -1.
	static int FindIndex(char const * id, int shadeCount);

	// (?) The colours a scheme's light applies to (the executable's bytes
	// at 0x83E1AC): every one but 240 to 254. Named by behavior.
	static unsigned char const RemapTinted[256];

	static DynamicVectorClass<ColorScheme *> Array; // 0xB054D0 (items 0xB054D4, count 0xB054E0)

	// The schemes of the extra palettes (see PaletteSchemeTable below).

	// The schemes of the extra palette `name` (without the theater's
	// extension): those the table holds for it when it holds any, else
	// they are made (PaletteSchemeTable::MakeSchemes) and kept under the
	// name, upper-cased. Quirk kept: when the name is already there with
	// no schemes (the palette was missing at the last theater change) the
	// new ones are not kept and the answer is still null. Null when the
	// palette cannot be had or before a theater is set. A __fastcall in
	// the executable (`name` in ECX).
	static DynamicVectorClass<ColorScheme *> * GeneratePalette(char const * name);

	// The next palette's schemes in a walk of the table with `it` (start
	// with all zero); null at the end of the table, and also at the first
	// palette that has no schemes. A __fastcall (`it` in ECX).
	static DynamicVectorClass<ColorScheme *> * GetPaletteSchemesFromIterator(HashIterator * it);

	// The number of colours in the table (the [Colors] list), which is
	// also how many of each palette's schemes ScenarioClass::RecalcLighting
	// relights. Makes the table on first use.
	static int GetNumberOfSchemes();

	// (?) Remakes every palette's schemes for `theater` when the table's
	// theater is another (Theater::Init). Named by behavior.
	static void SetPaletteTheater(int theater);

	// (?) Forgets the colour list: the names are freed and both lists
	// emptied (RulesClass::Init). The palettes' schemes are kept. Named by
	// behavior.
	static void ClearPaletteColors();

	// (?) Appends a colour to the list (RulesClass::Read_Colors): a copy of
	// `name` and the hue, saturation and value at `color`. A __fastcall
	// (`name` in ECX, `color` in EDX). Named by behavior.
	static void AddPaletteColor(char const * name, HSVColor const * color);

	// (?) How many palettes GetPaletteSchemesFromIterator gives before its
	// first null. Named by behavior.
	static int CountPaletteSchemes();

	int ArrayIndex = 0;                        // +0x000  one more than the index in Array
	BytePalette Colors;                        // +0x004
	char * ID = nullptr;                       // +0x304  a malloc'ed copy
	ColorStruct BaseColor{0, 0, 0};            // +0x308  hue, saturation, value
	LightConvertClass * LightConvert = nullptr; // +0x30C
	int ShadeCount = 0;                        // +0x310
	// Ten palette entries of the shade range, fixed by the constructor
	// (the default constructor leaves them alone); the drawing code picks
	// the pixel of one of them from LightConvert's middle row. Only
	// MainShadeIndex has a name in YRpp.
	int unknown_314 = 0;                       // +0x314  16; CellClass 0x47BDB0 reads the pixel of this entry
	int unknown_318 = 0;                       // +0x318  15
	int unknown_31C = 0;                       // +0x31C  25
	int unknown_320 = 0;                       // +0x320  24
	int unknown_324 = 0;                       // +0x324  22
	int unknown_328 = 0;                       // +0x328  16
	int unknown_32C = 0;                       // +0x32C  19
	int MainShadeIndex = 0;                    // +0x330  16
	int unknown_334 = 0;                       // +0x334  16
	int unknown_338 = 0;                       // +0x338  21
};

// The schemes made for one extra palette, by the palette's name (YRpp
// ColorScheme.h; the executable keeps these in a hash table), 0x104 bytes.
struct SchemeNode
{
	SchemeNode() = default;

	// (?) The node of `name` (copied with strcpy, unbounded: FIX
	// SchemeNodeNameBound) and `schemes` (0x626250). No caller in the
	// executable (the palette table's own adds build the node in line).
	// Named by behavior.
	SchemeNode(char const * name, DynamicVectorClass<ColorScheme *> * schemes);

	// (?) Destroys and frees every scheme of Schemes (null entries are
	// passed over), then frees the vector itself and clears the pointer.
	// Nothing without a vector. 0x626290 is a second copy of the body (no
	// caller). Named by behavior.
	void DeleteSchemes();

	// (?) DeleteSchemes, then `schemes` in its place (0x6262F0). No caller
	// in the executable. Named by behavior.
	void SetSchemes(DynamicVectorClass<ColorScheme *> * schemes);

	char Name[256] = {};                                  // +0x000
	DynamicVectorClass<ColorScheme *> * Schemes = nullptr; // +0x100
};

// The bucket vector's constructor for the palette table's entries
// (0x628ED0): VectorClass's, with each element's key made empty (the
// HashString constructor 0x4F4C20) in the block it uses, the caller's or a
// new one. Declared here, before any use, so every bucket is made by it.
template<>
VectorClass<HashObject<HashString, SchemeNode *>>::VectorClass(int capacity, HashObject<HashString, SchemeNode *> * items);

// The buckets' resizes (0x6288F0, 0x628BB0; wave 22u): the templates' with
// each element of the new block (the caller's or a new one) made by the
// key's constructor first, as the constructor above makes them. Declared
// here, before any use, for the same reason.
template<>
bool VectorClass<HashObject<HashString, SchemeNode *>>::SetCapacity(int capacity, HashObject<HashString, SchemeNode *> * items);
template<>
bool DynamicVectorClass<HashObject<HashString, SchemeNode *>>::SetCapacity(int capacity, HashObject<HashString, SchemeNode *> * items);

// The buckets' comparisons (0x6288A0, 0x628A70, 0x628D80; wave 24d): the
// templates' with each element compared through the entries' == as the
// executable compiled it (0x4F4D80, and 0x4F4D90 its negation, both in
// schemetable.cpp), whose whole body is `jmp $` (EB FE): it never returns,
// so a comparison of two vectors of the same non-zero capacity and a
// search over any element hang the game. Declared here, before any use,
// for the reason above.
template<>
bool VectorClass<HashObject<HashString, SchemeNode *>>::operator==(VectorClass<HashObject<HashString, SchemeNode *>> const & other) const;
template<>
int VectorClass<HashObject<HashString, SchemeNode *>>::FindItemIndex(HashObject<HashString, SchemeNode *> const & item) const;
template<>
int DynamicVectorClass<HashObject<HashString, SchemeNode *>>::FindItemIndex(HashObject<HashString, SchemeNode *> const & item) const;

// The colour searches (0x628410, 0x6285A0): the templates' with each
// element compared through 0x5175D0, whose whole body is `jmp $` (EB FE),
// so a search over any element hangs the game (see FIX HsvSearchHangs in
// schemetable.cpp). Declared here, before any use, for the reason above.
template<>
int VectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const;
template<>
int DynamicVectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const;

// The colours' resizes (0x6282E0, 0x6284A0; wave 27): the templates' with
// each element of the new block (the caller's or a new one) made zero
// first (HSVClass's constructor in line), as the buckets' resizes above
// make theirs. Declared here, before any use, for the reason above.
template<>
bool VectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items);
template<>
bool DynamicVectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items);

// (?) The table of the extra palettes' schemes, 0x10 bytes, made by the
// first function that needs it (Instance stays null before). For every
// colour of the list and every palette asked for, two schemes are made
// over the palette: index 2 i with one shade row and 2 i + 1 with 53
// (their ArrayIndex fields hold these numbers; they are not in
// ColorScheme::Array). Named by behavior.
struct PaletteSchemeTable
{
	// (?) The table: theater -1, both lists empty (growing by 10), and a
	// hash table of 31 buckets (growing by 10) hashed by SchemeNameHash.
	// A list or the hash table that cannot be had stays null. Named by
	// behavior.
	PaletteSchemeTable();

	// (?) Nothing without the hash table. Else, as ClearPaletteColors does
	// (inlined): the colours' names of Instance - made first when there is
	// none (quirk kept: the one being destroyed is Instance at its only
	// caller) - freed and Instance's two lists emptied; then this table's
	// lists deleted; every node of the hash table (walked as
	// NextSchemeEntry walks it, each found again by its key) has its
	// schemes deleted (SchemeNode::DeleteSchemes) and is freed; every
	// bucket is emptied, the bucket array deleted and the hash table
	// freed. The pointers are not cleared. Named by behavior.
	~PaletteSchemeTable();

	PaletteSchemeTable(PaletteSchemeTable const &) = delete;
	PaletteSchemeTable & operator=(PaletteSchemeTable const &) = delete;

	// (?) The table, made when there is none yet (the constructor, inlined
	// into every function that reads the table: 0x6263D0, 0x6267A0,
	// 0x6269A0, 0x626AB0, 0x626C60, 0x626DA0). Named by behavior.
	static PaletteSchemeTable * Get();

	// (?) Destroys and frees Instance and clears it; nothing without one.
	// Named by behavior.
	static void Destroy();

	// (?) The schemes made over the palette `name` + the theater's
	// extension + ".PAL" (upper-cased; a MIX member of 768 bytes of
	// 6-bit components, each shifted up 2): a new list (room for 20,
	// growing by 10) of two schemes per colour of the list, in the list's
	// order, each over that palette and TEMPERAT_PAL, not added to
	// ColorScheme::Array. Null before a theater is set or when the palette
	// cannot be had. Named by behavior.
	DynamicVectorClass<ColorScheme *> * MakeSchemes(char const * name) const;

	// (?) Makes Instance when there is none (the constructor inlined,
	// null when the block cannot be had); 0x627020. No caller in the
	// executable: Get's inlined copies do the same. Named by behavior.
	static void Make();

	// (?) The schemes of the palette `name` (its key's hash, the bucket
	// searched from its last entry by the keys' ==), null when the name is
	// not in the table; 0x6274F0. No caller in the executable. Named by
	// behavior.
	DynamicVectorClass<ColorScheme *> * Find_Schemes(char const * name) const;

	// (?) MakeSchemes(name) in a new node (the name copied with strcpy,
	// unbounded), added under the name's key unless the name is in the
	// table already (then the node and its schemes are kept nowhere);
	// 0x6278C0. No caller in the executable. Named by behavior.
	void Add_Palette(char const * name);

	// (?) The node of `name` given MakeSchemes(name) in place of its old
	// schemes (deleted as DeleteSchemes does); 0x627A10. A name that is not
	// in the table is read through null (FIX SchemeRemakeMissing). No
	// caller in the executable. Named by behavior.
	void Remake_Schemes(char const * name);

	// (?) Theater set to `theater` (also when it is the same one), then
	// every node of the table (the walk of NextSchemeEntry, in line)
	// remade as Remake_Schemes does; 0x627B20. No caller in the executable
	// (ColorScheme::SetPaletteTheater is the one the game calls). Named by
	// behavior.
	void Set_Theater(int theater);

	int Theater = -1;                                         // +0x00  the theater the schemes were made for
	DynamicVectorClass<char *> * Names = nullptr;              // +0x04  the colours' names, 256-byte copies
	DynamicVectorClass<HSVColor> * Colors = nullptr;           // +0x08  their hue, saturation and value
	HashTable<HashString, SchemeNode *> * Palettes = nullptr; // +0x0C  the schemes by palette name

	static PaletteSchemeTable * Instance; // 0xAC48F0
};

// The palette table's colour list (DynamicVectorClass<HSVColor>'s
// constructor 0x628240 with VectorClass's 0x628DF0 in it, as a function
// that makes the list): `capacity` colours, all zero (the element
// constructor zeroes them, in a caller's block too), in `items` when given
// (not the list's own), else in a new block (owned, also when it could not
// be had); Count 0, growing by 10.
DynamicVectorClass<HSVColor> * NewPaletteColorList(int capacity, HSVColor * items);

// (?) The palette table's hash (0x626660, not a function of its own in the
// ledger): for each character c of the key, as a signed byte, h = (c + 26
// h) % 31, h starting at 0 and the remainder taken as the signed idiv
// gives it (negative for a character above 0x7F). Named by behavior.
unsigned SchemeNameHash(HashString const & key);

// (?) The hash table's constructor (0x628070, a __thiscall): `bucketCount`
// empty buckets, each growing by `growthStep`, and the hash function.
// Named by behavior.
void InitSchemeHashTable(HashTable<HashString, SchemeNode *> * table, int growthStep, int bucketCount,
	unsigned (*hash)(HashString const &));

// (?) The value stored under `key` (the entries of its bucket are looked
// at from the last one), or null (0x628110). Named by behavior.
SchemeNode ** FindSchemeNode(HashTable<HashString, SchemeNode *> const * table, HashString const & key);

// (?) The next entry with a key in a walk of the table with `it`, or null
// when the walk passes the last bucket (then OutOfBuckets is set; an
// iterator already out answers null) (0x628170). Named by behavior.
HashObject<HashString, SchemeNode *> * NextSchemeEntry(HashTable<HashString, SchemeNode *> const * table,
	HashIterator * it);
