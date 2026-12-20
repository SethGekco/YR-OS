#include "mix/mixfileclass.h"

#include "cddrive/cd.h"
#include "file/ccfileclass.h"
#include "file/filestraw.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "library/library.h"
#include "library/performanceram.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/pkstraw.h"
#include "runtime/randomstraw.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <new>

// gamemd 0x5B3AC0 MixFileClass::MIXes initializer (?)
// gamemd 0x5B3B10 MixFileClass::MIXes exit routine (?)
// The exit routine runs List<MixFileClass>'s destructor in line, once: a
// guard bit (0xABF008, bit 0) is tested and set first. Modelling: the
// C++ runtime runs a static's destructor once anyway.
List<MixFileClass> MixFileClass::MIXes;
MixFileClass::CacheNode * MixFileClass::CacheRoot = nullptr;
MixFileClass * MixFileClass::NeutralMD = nullptr; // 0x884E58
DynamicVectorClass<MixFileClass *> & MixFileClass::Array = InitialValues::MixFileClass_Array; // 0x884D90
MixFileClass * MixFileClass::RA2MD = nullptr;   // 0x884DF8
MixFileClass * MixFileClass::RA2 = nullptr;     // 0x884DFC
MixFileClass * MixFileClass::CACHEMD = nullptr; // 0x884E48
MixFileClass * MixFileClass::CACHE = nullptr;   // 0x884E4C
MixFileClass * MixFileClass::LOCALMD = nullptr; // 0x884E50
MixFileClass * MixFileClass::LOCAL = nullptr;   // 0x884E54
MixFileClass * MixFileClass::LANGUAGE = nullptr;  // 0x884E00
MixFileClass * MixFileClass::LANGMD = nullptr;    // 0x884E04
MixFileClass * MixFileClass::GENERIC = nullptr;   // 0x884E14
MixFileClass * MixFileClass::GENERMD = nullptr;   // 0x884E18
MixFileClass * MixFileClass::ISOGEN = nullptr;    // 0x884E24
MixFileClass * MixFileClass::ISOGENMD = nullptr;  // 0x884E28
MixFileClass * MixFileClass::MOVIES02D = nullptr; // 0x884E2C
MixFileClass * MixFileClass::UNKNOWN_1 = nullptr; // 0x884E30
MixFileClass * MixFileClass::MAIN = nullptr;      // 0x884E34
MixFileClass * MixFileClass::CONQMD = nullptr;    // 0x884E38
MixFileClass * MixFileClass::CONQUER = nullptr;   // 0x884E3C
MixFileClass * MixFileClass::CAMEOMD = nullptr;   // 0x884E40
MixFileClass * MixFileClass::CAMEO = nullptr;     // 0x884E44
MixFileClass * MixFileClass::MAPSMD02D = nullptr; // 0x884E60
MixFileClass * MixFileClass::MAPS02D = nullptr;   // 0x884E64
MixFileClass * MixFileClass::UNKNOWN_3 = nullptr; // 0x884E6C
MixFileClass * MixFileClass::MULTIMD = nullptr;   // 0x884DD8
MixFileClass * MixFileClass::MULTI = nullptr;     // 0x884DDC
DynamicVectorClass<MixFileClass *> & MixFileClass::Array_Alt = InitialValues::MixFileClass_Array_Alt; // 0x884DC0
DynamicVectorClass<MixFileClass *> & MixFileClass::Maps = InitialValues::MixFileClass_Maps; // 0x884DA8
DynamicVectorClass<MixFileClass *> & MixFileClass::Movies = InitialValues::MixFileClass_Movies; // 0x884DE0
MixFileClass * MixFileClass::SideUnused = nullptr; // 0x884E68
MixFileClass * MixFileClass::SideCMD = nullptr;    // 0x884E70
MixFileClass * MixFileClass::SideC = nullptr;      // 0x884E74
MixFileClass * MixFileClass::SideNC = nullptr;     // 0x884E78
MixFileClass * MixFileClass::Neutral = nullptr;   // 0x884E5C
MixFileClass * MixFileClass::THEATER_TEMPERAT = nullptr;   // 0x884E08
MixFileClass * MixFileClass::THEATER_TEMPERATMD = nullptr; // 0x884E0C
MixFileClass * MixFileClass::THEATER_TEM = nullptr;        // 0x884E10
MixFileClass * MixFileClass::THEATER_ISOTEMP = nullptr;    // 0x884E1C
MixFileClass * MixFileClass::THEATER_ISOTEM = nullptr;     // 0x884E20
// gamemd 0x40D9C0 MixFileClass::ArchiveKey initializer (?)
// The PKey constructor in line: both numbers 0 (SetNumber over 0x40 dwords
// each) and BitPrecision 0; no exit routine.
PKey MixFileClass::ArchiveKey; // 0x886980

// gamemd 0x5B3C20 MixFileClass::MixFileClass(char const *, PKey const *)
MixFileClass::MixFileClass(char const * filename, PKey const * key)
{
	// +0x04..+0x24 are cleared by the members' initializers (the links by
	// GenericNode's constructor).
	CD check; // on the stack, its vtable (0x7E4C30) alone written
	if (!check.ForceAvailable(Game::RequiredCD)) { // 0x81C1D0; slot 0 (0x4790E0) called directly
		Game::ShutDown(); // 0x6BEC60
		Game::Exit(1);    // 0x6BEC50
	}
	CCFileClass file(filename);                  // 0x4739F0
	FileName = strdup(file.RawFileClass::FileName); // +0x18; 0x7D5408 _strdup
	FileStraw fileStraw(&file);                  // vtable 0x7E4D90, inlined
	{
		PKStraw cipher(PKStraw::Decipher, &RandomStraw::CryptRandom); // 0x633050; 0xA8E7B0
		Straw * straw = &fileStraw;
		if (file.Exists(false)) { // 0x473C50
			unsigned char first[4] = {};
			fileStraw.Get(first, 4); // slot 2
			unsigned char header[6] = {};
			if (first[0] == 0 && first[1] == 0) {
				// The new format: a flag word, then the header.
				Blowfish = (first[2] & 1) != 0;        // bit 16
				Encryption = ((first[2] >> 1) & 1) != 0; // bit 17
				if (Encryption) {
					cipher.Key(key); // 0x633110
					cipher.Get_From(&fileStraw);                // 0x6330C0, called directly
					straw = &cipher;
				}
				straw->Get(header, 6); // slot 2
			} else {
				// The old format: the four bytes read were the header's start.
				std::memcpy(header, first, 4); // 0x7CA090
				fileStraw.Get(header + 4, 2);
			}
			short count = 0;
			std::memcpy(&count, header, 2);
			CountFiles = count; // sign-extended
			std::memcpy(&FileSize, header + 2, 4);
			// operator new (0x7C8E17), which answers null when the block
			// cannot be had. A negative count asks for nearly 4 GB (the
			// size is unsigned), which a 32-bit process never gets: null
			// here without asking (a 64-bit host might grant it).
			int const size = CountFiles * 12; // a short's range: no overflow
			Headers = size < 0 ? nullptr
							   : static_cast<MixHeaderData *>(::operator new(static_cast<std::size_t>(size), std::nothrow));
			if (Headers != nullptr) {
				straw->Get(Headers, CountFiles * 12); // slot 2
				FileStartOffset = file.Seek(0, FileSeekMode::Current) + file.FilePointer; // 0x473BA0; +0x0C
				// The tail of the list (0xABEFF0) is read, this archive
				// unlinked (0x5B4590) and linked after it: AddTail.
				MIXes.AddTail(this);
				if constexpr (Library::Points) {
					// LIBRARY Performance (YR OS's own) [Performance]
					// PreloadArchives=: the body read into memory now.
					Library::Performance::Preload_Archive(*this, file);
				}
			}
		}
		// The cipher straw dies here (its Blowfish holder released
		// through 0x5B4610, or 0x437FC0 and operator delete), then the
		// file straw, then the file.
	}
	// Memory-unsafe behavior replaced by its observable result: when the
	// header was enciphered, the dead cipher straw is left as the file
	// straw's reader (its ChainFrom), and the file straw's destructor
	// calls Straw::Get_From(null) on it, which does nothing (the dead
	// straw's ChainTo is already null). The link is cleared instead.
	fileStraw.ChainFrom = nullptr;
}

// The executable holds the body twice: the destructor proper (0x5B3F50,
// which nothing calls) and the deleting one of the vtable (0x5B4630).
// gamemd 0x5B3F50 MixFileClass::~MixFileClass()
// gamemd 0x5B4630 MixFileClass::~MixFileClass() (deleting)
MixFileClass::~MixFileClass()
{
	if (FileName != nullptr) {
		std::free(const_cast<char *>(FileName)); // 0x7C93E8; the _strdup copy
	}
	if (Buffer != nullptr && BufferAllocated) { // +0x24, +0x12
		::operator delete(Buffer); // 0x7C8B3D
		BufferAllocated = false;
	}
	Buffer = nullptr;
	if (Headers != nullptr) { // +0x20
		::operator delete(Headers);
		Headers = nullptr;
	}
	// Node<MixFileClass>::Unlink (0x5B4590), inlined; GenericNode's part
	// (vtable 0x7E1B0C) unlinks again, which finds nothing to do.
	Unlink();
}

// gamemd 0x5B4400 MixFileClass::FreeBody() (?)
void MixFileClass::FreeBody()
{
	if (Buffer != nullptr && BufferAllocated) { // +0x24, +0x12
		::operator delete(Buffer); // 0x7C8B3D
	}
	Buffer = nullptr;
	BufferAllocated = false;
}

// gamemd 0x5B4590 Node<MixFileClass>::Unlink()
template void Node<MixFileClass>::Unlink();

namespace {

// One neutral archive closed (the log line, 0x4068E0 with "     Releasing
// %s\n" and the name, is compiled out).
void Release(MixFileClass *& archive)
{
	if (archive != nullptr) {
		delete archive; // slot 0 with 1
	}
	archive = nullptr;
}

} // namespace

// gamemd 0x534DE0 MixFileClass::ReleaseNeutral() (?)
bool MixFileClass::ReleaseNeutral()
{
	if (Neutral != nullptr) { // 0x884E5C
		Release(Neutral);
	}
	if (NeutralMD != nullptr) { // 0x884E58
		Release(NeutralMD);
	}
	return true;
}

// gamemd 0x534E50 MixFileClass::LoadNeutral() (?)
bool MixFileClass::LoadNeutral()
{
	// The release of ReleaseNeutral, inlined.
	if (Neutral != nullptr) {
		Release(Neutral);
	}
	if (NeutralMD != nullptr) {
		Release(NeutralMD);
	}
	// 0x28 bytes each (0x7C8E17); a failed allocation leaves the pointer
	// null and answers false. ("LOADED ..." goes to 0x4A4AC0, an empty
	// function.)
	NeutralMD = new (std::nothrow) MixFileClass("NTRLMD.MIX", &ArchiveKey); // 0x827DA0
	if (NeutralMD == nullptr) {
		return false;
	}
	Neutral = new (std::nothrow) MixFileClass("NEUTRAL.MIX", &ArchiveKey); // 0x827D80
	if (Neutral == nullptr) {
		return false;
	}
	return true;
}

// gamemd 0x5B4430 MixFileClass::Offset(const char *, void *&, MixFileClass *&, int &, int &)
bool MixFileClass::Offset(char const * filename, void ** data, MixFileClass ** mixfile, int * offset, int * length)
{
	if (filename == nullptr) {
		return false;
	}

	// The name is copied into a 260-byte buffer (strcpy, no bound in the
	// original; a longer name overran it) and upper-cased: member names
	// are matched without regard to case, by the hash of the upper-case
	// form. _strupr is the ASCII fold here.
	char name[260];
	std::strncpy(name, filename, sizeof(name) - 1);
	name[sizeof(name) - 1] = '\0';
	for (char * p = name; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	int const id = static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));

	// Front to back; the end sentinel (null Next) stops the walk.
	for (GenericNode * node = MIXes.FirstLink(); node != nullptr; node = node->Next()) {
		if (!IsLinked(node)) {
			return false;
		}
		MixFileClass * mix = static_cast<MixFileClass *>(node);
		// Binary search of the directory, as IndexClass does it: stops at
		// the first equal id it lands on, compares ids as signed.
		MixHeaderData * base = mix->Headers;
		int n = mix->CountFiles;
		while (n > 0) {
			int const half = n / 2;
			MixHeaderData * entry = base + half;
			if (entry->ID <= id) {
				if (entry->ID == id) {
					if (mixfile != nullptr) {
						*mixfile = mix;
					}
					if (length != nullptr) {
						*length = entry->Size;
					}
					if (data != nullptr) {
						*data = nullptr;
					}
					if (offset != nullptr) {
						*offset = entry->Offset;
					}
					if (data != nullptr && mix->Buffer != nullptr) {
						*data = static_cast<char *>(mix->Buffer) + entry->Offset;
					}
					bool onDisk = mix->Buffer == nullptr;
					if constexpr (Library::Points) {
						// LIBRARY Performance (YR OS's own) PreloadArchives=:
						// a caller that takes no address reads the archive's
						// own file (the movies, binkplayer.cpp and
						// vqaclass.cpp): the place in it, as when the archive
						// is not in memory.
						onDisk = onDisk || data == nullptr;
					}
					if (onDisk && offset != nullptr) {
						// Not in memory: the offset is made absolute in
						// the archive file.
						*offset += mix->FileStartOffset;
					}
					return true;
				}
				base = entry + 1;
				n = n - 1 - half;
			} else {
				n = half;
			}
		}
	}
	return false;
}

// gamemd 0x5B3FF0 MixFileClass::CacheInsert(CacheNode *, CacheNode *&) (?)
void MixFileClass::CacheInsert(CacheNode * node, CacheNode ** root)
{
	CacheNode ** link = root;
	for (CacheNode * at = *link; at != nullptr; at = *link) {
		link = node->ID <= at->ID ? &at->Left : &at->Right;
	}
	*link = node;
	node->Left = nullptr;
	node->Right = nullptr;
}

// gamemd 0x5B4080 MixFileClass::CacheFree(CacheNode *) (?)
void MixFileClass::CacheFree(CacheNode * node)
{
	if (node != nullptr) {
		if (node->Left != nullptr) {
			CacheFree(node->Left);
		}
		if (node->Right != nullptr) {
			CacheFree(node->Right);
		}
		// Data is left alone, as in the original.
		::operator delete(node);
	}
}

// gamemd 0x5B4310 MixFileClass::DestroyCache()
void MixFileClass::DestroyCache()
{
	// CacheFree on the root, inlined one level.
	CacheNode * root = CacheRoot;
	if (root != nullptr) {
		if (root->Left != nullptr) {
			CacheFree(root->Left);
		}
		if (root->Right != nullptr) {
			CacheFree(root->Right);
		}
		::operator delete(root);
	}
	CacheRoot = nullptr;
}

// gamemd 0x5B4270 MixFileClass::Forget_Cached(char const *) (?)
void MixFileClass::Forget_Cached(char const * filename)
{
	// strcpy into 260 bytes (unbounded in the original), _strupr (the
	// ASCII fold here), then the CRC of the upper-cased name (0x4A1DE0).
	char name[260];
	std::strncpy(name, filename, sizeof(name) - 1);
	name[sizeof(name) - 1] = '\0';
	for (char * p = name; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	int const id = static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
	// Right for a smaller id, else left (signed); an equal id without data
	// goes left.
	for (CacheNode * node = CacheRoot; node != nullptr; node = node->ID < id ? node->Right : node->Left) { // 0xABF00C
		if (node->ID == id && node->Data != nullptr) {
			node->Data = nullptr; // +0x0C
			return;
		}
	}
}

namespace {

// _splitpath (0x7CB673) of `path` into the name and the extension (each at
// most 255 characters, _MAX_FNAME and _MAX_EXT), then _makepath (0x7C9FF0)
// of the two with no drive or folder: the name, then the extension (which
// keeps its dot). The executable's three buffers are 256 bytes each;
// _makepath does not check the output, so a name and an extension over 255
// characters together run past it (archive names are short).
void Base_Name(char const * path, char * out)
{
	if (path[0] != 0 && path[1] == ':') {
		path += 2;
	}
	char const * start = path;
	char const * dot = nullptr;
	for (char const * p = path; *p != 0; ++p) {
		if (*p == '/' || *p == '\\') {
			start = p + 1;
			dot = nullptr;
		} else if (*p == '.') {
			dot = p;
		}
	}
	char const * const end = start + std::strlen(start);
	char const * const nameEnd = dot != nullptr ? dot : end;
	std::size_t nameLength = static_cast<std::size_t>(nameEnd - start);
	if (nameLength > 255) {
		nameLength = 255;
	}
	std::size_t extLength = static_cast<std::size_t>(end - nameEnd);
	if (extLength > 255) {
		extLength = 255;
	}
	std::memcpy(out, start, nameLength);
	std::memcpy(out + nameLength, nameEnd, extLength);
	out[nameLength + extLength] = 0;
	if constexpr (Fixes::Enabled) {
		// FIX MixBaseNameOverrun: the executable's _makepath writes the
		// name and the extension into 256 bytes unchecked; this cuts the
		// result at 255 characters.
		out[0xFF] = 0;
	}
}

// The first archive of MIXes (linked nodes only) whose base name is `filename`.
MixFileClass * Find_Archive(char const * filename)
{
	for (GenericNode * node = MixFileClass::MIXes.FirstLink(); IsLinked(node); node = node->Next()) { // 0xABEFE0
		MixFileClass * const mix = static_cast<MixFileClass *>(node);
		char joined[0x200]; // the executable's is 0x100 (see Base_Name)
		Base_Name(mix->FileName, joined); // +0x0C
		if (Platform_Stricmp(joined, filename) == 0) { // 0x7C8D20
			return mix;
		}
	}
	return nullptr;
}

} // namespace

// gamemd 0x5B3C00 MixFileClass::CompareIDs(void const *, void const *) (?)
int MixFileClass::CompareIDs(void const * left, void const * right)
{
	int const a = *static_cast<int const *>(left);
	int const b = *static_cast<int const *>(right);
	if (a < b) {
		return -1;
	}
	return b < a ? 1 : 0;
}

// gamemd 0x5B4350 MixFileClass::Finder(char const *) (?)
MixFileClass * MixFileClass::Finder(char const * filename)
{
	return Find_Archive(filename);
}

// gamemd 0x5B3E90 MixFileClass::Free(char const *) (?)
bool MixFileClass::Free(char const * filename)
{
	MixFileClass * const mix = Find_Archive(filename);
	if (mix == nullptr) {
		return false;
	}
	mix->FreeBody(); // in line: Buffer freed when the archive allocated it, both cleared
	return true;
}

// gamemd 0x5B4020 MixFileClass::CacheFind(int, CacheNode *) (?)
MixFileClass::CacheNode * MixFileClass::CacheFind(int id, CacheNode * root)
{
	for (CacheNode * node = root; node != nullptr; node = node->ID < id ? node->Right : node->Left) {
		if (node->ID == id && node->Data != nullptr) {
			return node;
		}
	}
	return nullptr;
}

// gamemd 0x5B4050 MixFileClass::CacheForget(int, CacheNode *) (?)
void MixFileClass::CacheForget(int id, CacheNode * root)
{
	for (CacheNode * node = root; node != nullptr; node = node->ID < id ? node->Right : node->Left) {
		if (node->ID == id && node->Data != nullptr) {
			node->Data = nullptr; // +0x0C
			return;
		}
	}
}

// gamemd 0x5B43E0 FUN_005b43e0
bool MixFileClass::Stub_5B43E0()
{
	return true;
}

// gamemd 0x5B43F0 FUN_005b43f0
bool MixFileClass::Stub_5B43F0(int)
{
	return true;
}

// gamemd 0x5B40B0 MixFileClass::Retrieve(char*, bool)
void * MixFileClass::Retrieve(char const * filename, bool asShape)
{
	// The name is copied into a 260-byte buffer (strcpy, no bound in the
	// original; a longer name overran it) and upper-cased (_strupr: the
	// ASCII fold here), as in Offset.
	char name[260];
	std::strncpy(name, filename, sizeof(name) - 1);
	name[sizeof(name) - 1] = '\0';
	for (char * p = name; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	int const id = static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));

	// The tree: an equal id with data is the answer; otherwise right for
	// a smaller id, left for the rest (an equal id without data goes
	// left). Ids compare as signed numbers.
	for (CacheNode * node = CacheRoot; node != nullptr; node = node->ID < id ? node->Right : node->Left) { // 0xABF00C
		if (node->ID == id && node->Data != nullptr) {
			return node->Data;
		}
	}

	// The file is asked for under the name as given, not the upper-cased
	// copy.
	CCFileClass file(filename);
	if (!file.Exists(false)) {
		return nullptr;
	}

	// The original stores into the new node without a check; without
	// memory the file is loaded for this caller and not remembered.
	CacheNode * const node = static_cast<CacheNode *>(::operator new(sizeof(CacheNode), std::nothrow));
	if (node != nullptr) {
		node->ID = id;
		if (CacheRoot == nullptr) {
			CacheRoot = node;
			node->Left = nullptr;
			node->Right = nullptr;
		} else {
			// The first step is taken here: right of the root for a larger
			// id, else left; CacheInsert walks on from that link.
			CacheInsert(node, CacheRoot->ID < id ? &CacheRoot->Right : &CacheRoot->Left);
		}
	}

	void * data;
	if (!asShape && std::strstr(name, ".SHP") == nullptr) { // 0x81834C
		data = file.ReadWholeFile();
	} else {
		data = new (std::nothrow) SHPReference(filename); // 0x24 bytes; null without memory
	}
	if (node != nullptr) {
		node->Data = data;
	}
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for MixFileClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40D800 VectorClass<MixFileClass *>::~VectorClass() (deleting)
// gamemd 0x40D850 DynamicVectorClass<MixFileClass *>::~DynamicVectorClass() (deleting)
template VectorClass<MixFileClass *>::~VectorClass();
// gamemd 0x40D5A0 VectorClass<MixFileClass *>::operator==(VectorClass<MixFileClass *> const &) const
template bool VectorClass<MixFileClass *>::operator==(VectorClass<MixFileClass *> const &) const;
// gamemd 0x40D5E0 VectorClass<MixFileClass *>::SetCapacity(int, MixFileClass * *)
template bool VectorClass<MixFileClass *>::SetCapacity(int, MixFileClass * *);
// gamemd 0x40D720 DynamicVectorClass<MixFileClass *>::SetCapacity(int, MixFileClass * *)
template bool DynamicVectorClass<MixFileClass *>::SetCapacity(int, MixFileClass * *);
// gamemd 0x40D690 VectorClass<MixFileClass *>::Clear()
template void VectorClass<MixFileClass *>::Clear();
// gamemd 0x40D540 DynamicVectorClass<MixFileClass *>::Clear()
template void DynamicVectorClass<MixFileClass *>::Clear();
// gamemd 0x40D6C0 VectorClass<MixFileClass *>::FindItemIndex(MixFileClass * const &) const
template int VectorClass<MixFileClass *>::FindItemIndex(MixFileClass * const &) const;
// gamemd 0x40D7D0 DynamicVectorClass<MixFileClass *>::FindItemIndex(MixFileClass * const &) const
template int DynamicVectorClass<MixFileClass *>::FindItemIndex(MixFileClass * const &) const;
// gamemd 0x40D700 VectorClass<MixFileClass *>::GetItemIndex(MixFileClass * const *) const
// gamemd 0x40D570 VectorClass<MixFileClass *>::GetItemIndex(MixFileClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MixFileClass *>::GetItemIndex(MixFileClass * const *) const;
// gamemd 0x40D590 VectorClass<MixFileClass *>::GetItem(int) const
template MixFileClass * VectorClass<MixFileClass *>::GetItem(int) const;

#include "cddrive/cddrivemanagerclass.h"
#include "drawing/videomodeset.h"
#include "file/rawfileclass.h"
#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdio>

// gamemd 0x5301A0 MixFileClass::Bootstrap()
bool MixFileClass::Bootstrap()
{
	int const requiredCD = Game::RequiredCD; // 0x81C1D0
	CDDriveManagerClass::SetRequiredCD(-2); // 0x4790B0
	for (int number = 99; number >= 0; --number) {
		char name[64];
		std::snprintf(name, sizeof name, "EXPANDMD%02d.MIX", number); // sprintf 0x7C8EF4; 0x82668C
		bool exists;
		{
			RawFileClass file(name); // 0x65CA80
			exists = file.Exists(false); // slot 5 (+0x14)
		} // 0x65CA00
		if (!exists) {
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): open already (before LANGMD.MIX).
			if (Library::Gamma1::Opened_Early(name)) {
				continue;
			}
		}
		// 0x28 bytes (0x7C8E17); a failed allocation skips the archive.
		MixFileClass * const mix = new (std::nothrow) MixFileClass(name, &ArchiveKey); // 0x5B3C20; 0x886980
		if (mix == nullptr) {
			continue;
		}
		Array.AddItem(mix); // inlined; reported whether it was taken or not
		Report_Video_Check(" %s", name); // 0x4A4AC0; 0x826688
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 ROCKPATCH.MIX (CE): its archive, when there is one.
		Library::Alpha7::Load_Rockpatch_Mix();
	}

	// Each failed allocation leaves its pointer null and ends the start.
	RA2MD = new (std::nothrow) MixFileClass("RA2MD.MIX", &ArchiveKey); // 0x82667C
	if (RA2MD == nullptr) {
		return false;
	}
	RA2 = new (std::nothrow) MixFileClass("RA2.MIX", &ArchiveKey); // 0x826674
	if (RA2 == nullptr) {
		return false;
	}
	Report_Video_Check(" CACHE.MIX"); // 0x826668
	CACHEMD = new (std::nothrow) MixFileClass("CACHEMD.MIX", &ArchiveKey); // 0x82665C
	if (CACHEMD == nullptr || !Stub_5B43E0()) { // 0x5B43E0 (the name in ECX, 0 in EDX; not read)
		return false;
	}
	Report_Video_Check(" CACHE.MIX");
	CACHE = new (std::nothrow) MixFileClass("CACHE.MIX", &ArchiveKey); // 0x826650
	if (CACHE == nullptr || !Stub_5B43E0()) {
		return false;
	}
	Report_Video_Check(" CACHE.MIX");
	LOCALMD = new (std::nothrow) MixFileClass("LOCALMD.MIX", &ArchiveKey); // 0x826644
	if (LOCALMD == nullptr) {
		return false;
	}
	LOCAL = new (std::nothrow) MixFileClass("LOCAL.MIX", &ArchiveKey); // 0x826638
	if (LOCAL == nullptr) {
		return false;
	}
	Report_Video_Check(" LOCAL.MIX"); // 0x82662C
	CDDriveManagerClass::SetRequiredCD(requiredCD);
	return true;
}
