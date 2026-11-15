#pragma once

#include "runtime/pipe.h"

// A pipe that hashes what passes through it with SHA-1 and hands it on
// unchanged (RTTI: SHAPipe; vtable 0x7E4D78, 0x78 bytes). YRpp has no
// declaration; the engine's fields are named by behavior (?). The
// constructor is inlined (CCINIClass::WriteCCFile 0x474430): no chain, the
// engine at its start state. The vtable keeps Pipe's Flush, End and
// Put_To. The hashing (0x69D8C0 to 0x69DB30) and the pipe's Put and Result
// are the upper range's, not converted: Put and Result are pending here.
class SHAPipe : public Pipe
{
public:
	SHAPipe() = default;

	// Slot 0: Pipe's destructor (0x631C80); nothing of its own.
	~SHAPipe() override;

	// Slot 4: hashes `length` bytes of `source`, then hands them on
	// (Pipe::Put); answers what Pipe::Put answers.
	int Put(void const * source, int length) override;

	// The 20-byte digest of everything put so far, into `result`; the
	// engine keeps it (FinalResult, IsCached) and answers it again until
	// more is put. Answers 20.
	int Result(void * result);

	// The SHA-1 engine's state (+0x0C, 0x6C bytes). Named by behavior.
	struct Engine
	{
		bool IsCached = false;                 // +0x00 FinalResult holds the digest
		unsigned FinalResult[5] = {};          // +0x04
		unsigned Acc[5] = {                    // +0x18 the running hash
			0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u,
		};
		int Length = 0;                        // +0x2C bytes hashed in whole blocks
		int PartialCount = 0;                  // +0x30 bytes waiting in Partial
		unsigned char Partial[64] = {};        // +0x34
	};
	Engine SHA; // +0x0C
};
