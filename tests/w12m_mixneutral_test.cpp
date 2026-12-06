// MixFileClass: the destructor, the unlink and the two neutral archives
// the movie code closes and opens again (wave 12b, middle range).
// VERIFIES 0x5B4630 (MixFileClass::~MixFileClass)
// VERIFIES 0x5B4590 (Node<MixFileClass>::Unlink)
// VERIFIES 0x534DE0 (MixFileClass::ReleaseNeutral (?))
// VERIFIES 0x534E50 (MixFileClass::LoadNeutral (?))
//
// Expected values by hand from the disassembly. The archive constructor
// (0x5B3C20, converted in wave 13a) opens two small enciphered archives
// the test writes into the working directory; the public-key cipher
// (0x632870, converted in wave 13b) runs for real, its exponentiation
// (0x5C8500, converted in wave 14a) too: the archive key is 2^64 + 1 with
// the exponent 1, which hands each 8-byte block back as it is, so the
// zero key block of the archives deciphers to a zero Blowfish key.
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "runtime/pkey.h"
#include "w24l_passcipher.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Listed()
{
	int count = 0;
	for (GenericNode * node = MixFileClass::MIXes.First(); IsLinked(node); node = node->Next()) {
		++count;
	}
	return count;
}

void TestDestructor()
{
	MixFileClass * const archive = new MixFileClass;
	archive->FileName = strdup("OWNED.MIX");
	archive->Headers = static_cast<MixHeaderData *>(::operator new(3 * sizeof(MixHeaderData)));
	archive->Buffer = ::operator new(64);
	archive->BufferAllocated = true;
	MixFileClass * const other = new MixFileClass;
	MixFileClass::MIXes.AddTail(archive);
	MixFileClass::MIXes.AddTail(other);
	Check("dtor: two listed", Listed() == 2);
	// Everything freed (a sanitizer or the heap would object otherwise);
	// the archive leaves the list.
	delete archive;
	Check("dtor: the archive leaves the list", Listed() == 1 && MixFileClass::MIXes.First() == other);

	// A body the archive did not allocate is not freed.
	char body[16] = {};
	MixFileClass borrowed;
	borrowed.Buffer = body;
	borrowed.BufferAllocated = false;
	MixFileClass::MIXes.AddTail(&borrowed);
	{
		// 0x5B4590: the unlink, twice is harmless.
		borrowed.Unlink();
		Check("unlink: out of the list, links cleared", Listed() == 1 && borrowed.NextNode == nullptr
			&& borrowed.PrevNode == nullptr);
		borrowed.Unlink();
		Check("unlink: again, nothing", Listed() == 1);
	}
	delete other;
	Check("dtor: the list empty", Listed() == 0);
}

// A new-format archive with no members, its header enciphered: the flag
// word (bit 17), a 64-byte ciphered key (the key below: 64 bits, 7 plain
// bytes a block, 8 blocks of 8), then the 6-byte header and two bytes of
// padding. The registered cipher (tests/w24l_passcipher.h) passes the bytes
// as they are; with no class registered the executable raises the
// creation's failure (0x437F50).
void WriteArchive(char const * name)
{
	unsigned char bytes[4 + 64 + 8] = {};
	bytes[2] = 0x02;
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, sizeof(bytes));
	file.Close();
}

void RemoveArchive(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

char const * NameOf(MixFileClass const * archive)
{
	return archive != nullptr && archive->FileName != nullptr ? archive->FileName : "";
}

void TestNeutral()
{
	// Release: NEUTRAL.MIX first, then NTRLMD.MIX.
	MixFileClass::Neutral = new MixFileClass;
	MixFileClass::NeutralMD = new MixFileClass;
	MixFileClass::MIXes.AddTail(MixFileClass::Neutral);
	MixFileClass::MIXes.AddTail(MixFileClass::NeutralMD);
	Check("release: answers true", MixFileClass::ReleaseNeutral());
	Check("release: both closed", MixFileClass::Neutral == nullptr && MixFileClass::NeutralMD == nullptr && Listed() == 0);
	Check("release: none open, still true", MixFileClass::ReleaseNeutral());

	// The public key's precision: 64 bits.
	MixFileClass::ArchiveKey.BitPrecision = 64;
	WriteArchive("NTRLMD.MIX");
	WriteArchive("NEUTRAL.MIX");
	unsigned int const modulus[3] = {1, 0, 1};
	unsigned int const exponent = 1;
	std::memcpy(MixFileClass::ArchiveKey.Modulus, modulus, sizeof(modulus));
	std::memcpy(MixFileClass::ArchiveKey.Exponent, &exponent, sizeof(exponent));
	// Load: the old ones go, NTRLMD.MIX then NEUTRAL.MIX are opened with
	// the public key.
	MixFileClass::NeutralMD = new MixFileClass;
	MixFileClass::MIXes.AddTail(MixFileClass::NeutralMD);
	Check("load: answers true", MixFileClass::LoadNeutral());
	Check("load: two opened, with the key", MixFileClass::NeutralMD != nullptr && MixFileClass::Neutral != nullptr
		&& MixFileClass::NeutralMD->Encryption && MixFileClass::Neutral->Encryption);
	Check("load: the names", std::strcmp(NameOf(MixFileClass::NeutralMD), "NTRLMD.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::Neutral), "NEUTRAL.MIX") == 0);
	// The old archive closed (its block may be the new one's): two listed.
	Check("load: the old archive closed, NTRLMD.MIX first", Listed() == 2
		&& MixFileClass::MIXes.First() == MixFileClass::NeutralMD && MixFileClass::MIXes.Last() == MixFileClass::Neutral);
	// Loaded again: both closed first, two new ones.
	Check("load again", MixFileClass::LoadNeutral() && Listed() == 2
		&& MixFileClass::MIXes.First() == MixFileClass::NeutralMD);
	MixFileClass::ReleaseNeutral();
	Check("released at the end", Listed() == 0);

	// Without the files the archives are made but stay out of MIXes.
	RemoveArchive("NTRLMD.MIX");
	RemoveArchive("NEUTRAL.MIX");
	Check("load without the files: still true", MixFileClass::LoadNeutral() && MixFileClass::NeutralMD != nullptr
		&& MixFileClass::Neutral != nullptr && Listed() == 0);
	MixFileClass::ReleaseNeutral();
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	W24lPassCipher::Register();
	TestDestructor();
	TestNeutral();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
