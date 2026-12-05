#pragma once

#include "runtime/list.h"
#include "runtime/pkey.h"
#include "runtime/vectorclass.h"

// One entry of an archive's directory: the CRC of the upper-cased member
// name, and where the member lies in the archive body (YRpp
// MixFileClass.h).
struct MixHeaderData
{
	int ID;      // +0x00  compared as a signed number
	int Offset;  // +0x04  from the start of the body
	int Size;    // +0x08
};

// A .MIX archive that has been opened: its directory, and the file data when
// the whole archive was read into memory. All open archives form one list
// (MIXes) searched front to back. Names and offsets from YRpp; only what the
// converted methods touch is declared.
class MixFileClass : public Node<MixFileClass>
{
public:
	// A node of the binary tree Retrieve (0x5B40B0) caches loaded members
	// in, keyed by the name's CRC (?). The tree lives at 0xABF00C.
	struct CacheNode
	{
		CacheNode * Left;   // +0x00  ids <= this one
		CacheNode * Right;  // +0x04
		int ID;             // +0x08
		void * Data;        // +0x0C  the member's bytes; never freed with the node
	};

	MixFileClass() = default;

	// Opens the archive `filename` (asking for the required CD first; the
	// program ends when it cannot be had): keeps a copy of the name, then,
	// when the file exists, reads its header and directory and joins MIXes
	// at the end. An old archive starts with the file count; a new one with
	// a flag word (0 in its low half): bit 16 sets Blowfish, bit 17
	// Encryption, and an enciphered archive's header and directory come
	// through a PKStraw, the Blowfish key deciphered with `key` (the game
	// passes ArchiveKey). An archive that does not exist, or whose
	// directory cannot be allocated, keeps its name and stays out of
	// MIXes.
	MixFileClass(char const * filename, PKey const * key);

	// Slot 0 (+0x00): frees the name (a _strdup copy, free), the body when
	// the archive allocated it (BufferAllocated), and the directory
	// (operator delete), then leaves MIXes; GenericNode's part unlinks
	// again (nothing left to do).
	~MixFileClass() override;

	// (?) The body let go: deleted when the archive allocated it
	// (BufferAllocated), then Buffer null and BufferAllocated cleared
	// either way (unlike the destructor, which clears the flag only when
	// it deletes). Nothing calls it. Named by behavior. Wave 23b.
	void FreeBody();

	// (?) The two archives of the neutral (movie-time) art: NTRLMD.MIX
	// (0x884E58) and NEUTRAL.MIX (0x884E5C); null when not open.
	static MixFileClass * NeutralMD; // 0x884E58
	static MixFileClass * Neutral;   // 0x884E5C

	// (?) The archives of the player's side that Game::Prepare_Side_Mixfiles
	// opens: SIDEC%02dMD.MIX (0x884E70), SIDEC%02d.MIX (0x884E74) and
	// SIDENC%02d.MIX (0x884E78), the number the side plus one; null when
	// not open. SideUnused (0x884E68) is released with them but nothing
	// in the executable opens it. Named by behavior.
	static MixFileClass * SideUnused; // 0x884E68
	static MixFileClass * SideCMD;    // 0x884E70
	static MixFileClass * SideC;      // 0x884E74
	static MixFileClass * SideNC;     // 0x884E78

	// The theater archives Theater::Init opens (YRpp GenericMixFiles's
	// names): <ControlFileName>.MIX, <ControlFileName>MD.MIX (snow only),
	// <Extension>.MIX, <ArtFileName>.MIX and <PaletteFileName>MD.MIX; null
	// when not open.
	static MixFileClass * THEATER_TEMPERAT;   // 0x884E08
	static MixFileClass * THEATER_TEMPERATMD; // 0x884E0C
	static MixFileClass * THEATER_TEM;        // 0x884E10
	static MixFileClass * THEATER_ISOTEMP;    // 0x884E1C
	static MixFileClass * THEATER_ISOTEM;     // 0x884E20

	// (?) The public key the archives' Blowfish keys are deciphered with
	// (0x886980). Its static initializer (0x40D9C0) is the PKey
	// constructor (both numbers 0); WinMain fills it from the key text
	// built into the game (Game::InitEncryptionKeys, game/game.h).
	static PKey ArchiveKey; // 0x886980

	// (?) Closes NEUTRAL.MIX, then NTRLMD.MIX (each deleted through its
	// slot 0, the pointer cleared; the release log line is compiled out).
	// Answers true. Named by behavior (TActionClass's movie code calls it
	// before a movie, 0x72DDB0).
	static bool ReleaseNeutral();

	// (?) Closes both neutral archives as ReleaseNeutral does, then opens
	// NTRLMD.MIX and NEUTRAL.MIX again (new archives with the public key);
	// false as soon as one cannot be allocated (its pointer null), true
	// when both are open. Named by behavior (the movie code calls it
	// after a movie, 0x72DEF0).
	static bool LoadNeutral();

	static List<MixFileClass> MIXes;  // 0xABEFD8

	// The expansion archives Bootstrap opened (YRpp Array; its static
	// constructor is generated, src/game/initialvalues.*).
	static DynamicVectorClass<MixFileClass *> & Array; // 0x884D90
	// The startup archives Bootstrap opens (YRpp GenericMixFiles's
	// names); null when not open.
	static MixFileClass * RA2MD;   // 0x884DF8
	static MixFileClass * RA2;     // 0x884DFC
	static MixFileClass * CACHEMD; // 0x884E48
	static MixFileClass * CACHE;   // 0x884E4C
	static MixFileClass * LOCALMD; // 0x884E50
	static MixFileClass * LOCAL;   // 0x884E54

	// The other archives of YRpp's GenericMixFiles (0x884DF8), opened by
	// start-up code that is not converted; null until then. Game::
	// FreeGameData deletes each (slot 0 with 1) and clears it.
	static MixFileClass * LANGUAGE;  // 0x884E00
	static MixFileClass * LANGMD;    // 0x884E04
	static MixFileClass * GENERIC;   // 0x884E14
	static MixFileClass * GENERMD;   // 0x884E18
	static MixFileClass * ISOGEN;    // 0x884E24
	static MixFileClass * ISOGENMD;  // 0x884E28
	static MixFileClass * MOVIES02D; // 0x884E2C
	static MixFileClass * UNKNOWN_1; // 0x884E30
	static MixFileClass * MAIN;      // 0x884E34
	static MixFileClass * CONQMD;    // 0x884E38
	static MixFileClass * CONQUER;   // 0x884E3C
	static MixFileClass * CAMEOMD;   // 0x884E40
	static MixFileClass * CAMEO;     // 0x884E44
	static MixFileClass * MAPSMD02D; // 0x884E60
	static MixFileClass * MAPS02D;   // 0x884E64
	static MixFileClass * UNKNOWN_3; // 0x884E6C

	// The multiplayer archives (YRpp MULTIMD and MULTI; YRpp types them as
	// objects, the executable keeps pointers there: Game::FreeGameData
	// deletes them through slot 0). Null until opened.
	static MixFileClass * MULTIMD; // 0x884DD8
	static MixFileClass * MULTI;   // 0x884DDC

	// YRpp's second archive vector (Array_Alt; its static constructor is
	// generated, src/game/initialvalues.*). SessionClass::
	// ReadScenarioDescriptions appends each *.YRO archive it opens;
	// Game::FreeGameData empties it from the front.
	static DynamicVectorClass<MixFileClass *> & Array_Alt; // 0x884DC0

	// (?) The map and movie archives after the first (YRpp's names for
	// the two vectors; their static constructors are generated,
	// src/game/initialvalues.*): without CDs Game::Init_Secondary_Mixfiles
	// appends every further MAPSMD*.MIX (or MAPS*.MIX) and movie archive
	// its searches find. Named by behavior.
	static DynamicVectorClass<MixFileClass *> & Maps;   // 0x884DA8
	static DynamicVectorClass<MixFileClass *> & Movies; // 0x884DE0

	// The archives the game starts with (YRpp's name), with the required
	// CD set to -2 meanwhile (CDDriveManagerClass::SetRequiredCD, the old
	// value set again at the end): every EXPANDMD<nn>.MIX from 99 down to
	// 0 that exists as a plain file (RawFileClass::Exists) is opened and
	// appended to Array; then RA2MD.MIX, RA2.MIX, CACHEMD.MIX, CACHE.MIX,
	// LOCALMD.MIX and LOCAL.MIX are opened in turn (each with the public
	// key ArchiveKey). False as soon as one cannot be allocated (its
	// pointer left null; the required CD is not set back then); true.
	static bool Bootstrap();
	static CacheNode * CacheRoot;     // 0xABF00C (?)

	// Looks a member up by name (upper-cased, then hashed) in every open
	// archive in order. On success fills whatever pointers are given:
	// the archive, the member's size, its offset in the archive file, and
	// its address in memory when the archive is held there (else null;
	// the offset then counts from the start of the file rather than of
	// the body). False when no archive has it.
	static bool Offset(char const * filename, void ** data, MixFileClass ** mixfile, int * offset, int * length);

	// The contents of the file `filename` (a loose file or an archive
	// member, through CCFileClass), loaded once and remembered by the CRC
	// of the upper-cased name: a later call with the same name answers the
	// same block. A name with ".SHP" in it (upper-cased), or any name with
	// `asShape`, is not read: the answer is a new SHPReference of that
	// name, which loads the picture when it is first used. Any other file
	// is read whole (FileClass::ReadWholeFile). Null when the file does
	// not exist; nothing is remembered then. A __fastcall free function in
	// the executable (name in ECX, flag in DL).
	// Quirks kept: a file that exists but could not be read is remembered
	// with null data, and since a node without data never matches, every
	// later call adds another node for it; the member data is never freed.
	static void * Retrieve(char const * filename, bool asShape);

	// Frees the Retrieve cache tree (the nodes, not the member data).
	static void DestroyCache();

	// Hangs `node` below the tree at `root` by its ID (left for an equal
	// or smaller id) and clears its branches (?). Named by behavior.
	static void CacheInsert(CacheNode * node, CacheNode ** root);

	// Frees a node and everything below it (?). Named by behavior.
	static void CacheFree(CacheNode * node);

	// (?) The cached member `filename` forgotten (a __fastcall, the name
	// in ECX): the name upper-cased and hashed as Retrieve does, the tree
	// walked as Retrieve walks it, and the first node of that id with data
	// keeps its place but loses the data (not freed: whoever holds the
	// block keeps it). Nothing when no such node. The side art's release
	// (OwnerDraw::FreeSidePalettes) calls it for each palette name. Named
	// by behavior.
	static void Forget_Cached(char const * filename);

	// No caller in the executable reaches these (w26a11); named by
	// behavior.
	// (?) The qsort / bsearch order of the directory (0x5B3C00, __cdecl):
	// the two entries' IDs compared as signed numbers, -1, 0 or 1.
	static int CompareIDs(void const * left, void const * right);
	// (?) The archive whose file name (without drive and folder: _splitpath
	// then _makepath of the name and extension) is `filename` (_stricmp),
	// the first of MIXes; null when none (0x5B4350, a __fastcall).
	static MixFileClass * Finder(char const * filename);
	// (?) The body of the archive Finder would answer freed (FreeBody in
	// line); false when no archive has that name (0x5B3E90, a __fastcall).
	static bool Free(char const * filename);
	// (?) The node of `root`'s tree with the id `id` and data, walked as
	// Forget_Cached walks it; null when none (0x5B4020, a __fastcall: the
	// id in ECX, the root in EDX).
	static CacheNode * CacheFind(int id, CacheNode * root);
	// (?) The same walk; the node found loses its data (not freed)
	// (0x5B4050, a __fastcall).
	static void CacheForget(int id, CacheNode * root);

	// Two stubs of this build that report success (?). The first takes no
	// argument, the second one dword.
	static bool Stub_5B43E0();
	static bool Stub_5B43F0(int);

	char const * FileName = nullptr;      // +0x0C
	bool Blowfish = false;                // +0x10
	bool Encryption = false;              // +0x11
	bool BufferAllocated = false;         // +0x12 (?) the body in Buffer was allocated by the archive (the destructor frees it)
	int CountFiles = 0;                   // +0x14
	int FileSize = 0;                     // +0x18
	int FileStartOffset = 0;              // +0x1C  where the body starts in the file
	MixHeaderData * Headers = nullptr;    // +0x20  CountFiles entries sorted by ID
	void * Buffer = nullptr;              // +0x24  the body in memory, or null (YRpp field_24)
};
