#include "ini/cciniclass.h"

#include "file/filepipe.h"
#include "file/filestraw.h"
#include "runtime/crc.h"
#include "runtime/shapipe.h"

#include <cstring>

// gamemd 0x4741F0 CCINIClass::ReadCCFile(FileClass *, bool, bool)
int CCINIClass::ReadCCFile(FileClass * file, bool digest, bool loadComments)
{
	// The executable inlines 0x474320's body here over its FileStraw: the
	// same instructions, the straw's destructor on every way out.
	FileStraw straw(file); // vtable 0x7E4D90, inlined
	return ReadCCData(straw, digest, loadComments);
	// ~FileStraw 0x7BA590
}

// gamemd 0x474320 CCINIClass::ReadCCData(Straw&, bool, bool) (?)
int CCINIClass::ReadCCData(Straw & straw, bool digest, bool loadComments)
{
	int const loaded = Load(straw, loadComments) ? 1 : 0; // 0x525A60
	Digested = false; // +0x40
	if (loaded == 0 || !digest) {
		return loaded;
	}
	// The executable's 20-byte stack buffer is not cleared: a shorter
	// stored block leaves stale stack bytes in the comparison below. Zeros
	// here (deterministic; the comparison still fails for any block that is
	// not the full digest, unless its missing bytes happen to be zero).
	unsigned char stored[20] = {};
	int const length = ReadUUBlock("Digest", stored, 20); // 0x526FB0; 0x81BFE0
	if (length == 0) {
		return 2;
	}
	if (length < 0) {
		return loaded;
	}
	Clear("Digest", nullptr); // 0x5257C0
	{
		SHAPipe sha; // vtable 0x7E4D78, inlined
		Save(sha);   // 0x526470, its answer dropped
		sha.Result(Digest); // 0x69E9E0 into +0x41
		Digested = true;
		// ~Pipe 0x631C80
	}
	// repe cmpsd over five words
	return std::memcmp(stored, Digest, 20) == 0 ? loaded : 2;
}

// gamemd 0x474430 CCINIClass::WriteCCFile(FileClass *, bool)
int CCINIClass::WriteCCFile(FileClass * file, bool digest)
{
	FilePipe pipe(file); // vtable 0x7E4DA0, inlined
	if (!digest) {
		return Save(pipe); // 0x526470
		// ~FilePipe 0x7BA420
	}
	Clear("Digest", nullptr); // 0x5257C0; 0x81BFE0
	{
		SHAPipe sha; // vtable 0x7E4D78, inlined: no chain, the engine's start state
		Save(sha);   // its answer dropped
		sha.Result(Digest); // 0x69E9E0 into +0x41
		Digested = true;    // +0x40
		// ~Pipe 0x631C80
	}
	WriteUUBlock("Digest", Digest, 20); // 0x526E80
	int const result = Save(pipe);
	Clear("Digest", nullptr);
	return result;
}

// gamemd 0x476D80 CCINIClass::GetCRC()
unsigned CCINIClass::GetCRC()
{
	if (!Digested) { // +0x40
		SHAPipe sha; // vtable 0x7E4D78, inlined
		Save(sha);   // 0x526470, its answer dropped
		sha.Result(Digest); // 0x69E9E0 into +0x41
		Digested = true;
		// ~Pipe 0x631C80
	}
	CRCEngine crc; // three zero words on the stack
	return crc(Digest, 20); // 0x4A1DE0
}

// gamemd 0x476EA0 CCINIClass::ForgetDigest() (?)
void CCINIClass::ForgetDigest()
{
	Digested = false; // +0x40
}

// gamemd 0x474540 CCINIClass::WriteCCData(Pipe &, bool) (?)
int CCINIClass::WriteCCData(Pipe & pipe, bool digest)
{
	if (!digest) {
		return Save(pipe); // 0x526470
	}
	Clear("Digest", nullptr); // 0x5257C0; 0x81BFE0
	{
		SHAPipe sha; // vtable 0x7E4D78, inlined: no chain, the engine's start state
		Save(sha);   // its answer dropped
		sha.Result(Digest); // 0x69E9E0 into +0x41
		Digested = true;    // +0x40
		// ~Pipe 0x631C80
	}
	WriteUUBlock("Digest", Digest, 20); // 0x526E80
	int const result = Save(pipe);
	Clear("Digest", nullptr);
	return result;
}

// gamemd 0x476E20 CCINIClass::CalculateDigest() (?)
void CCINIClass::CalculateDigest()
{
	SHAPipe sha; // vtable 0x7E4D78, inlined
	Save(sha);   // 0x526470, its answer dropped
	sha.Result(Digest); // 0x69E9E0 into +0x41
	Digested = true;    // +0x40
	// ~Pipe 0x631C80
}
