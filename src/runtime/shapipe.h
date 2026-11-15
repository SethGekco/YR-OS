#pragma once

#include "runtime/pipe.h"

// A pipe that hashes what passes through it with SHA-1 and hands it on
// unchanged (RTTI: SHAPipe; vtable 0x7E4D78, 0x78 bytes). YRpp has no
// declaration; the engine's fields are named by behavior (?). The
// constructor is inlined (CCINIClass::WriteCCFile 0x474430): no chain, the
// engine at its start state. The vtable keeps Pipe's Flush, End and
// Put_To. The hashing (0x69D8C0 to 0x69DB30) and the pipe's Put and Result
// are converted in wave 18a (foundation pass): plain SHA-1 (the bit count's
// low 32 bits only in the padding; the high word is 0).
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
		// (?) `length` bytes of `data` hashed (a __thiscall): the cached
		// digest forgotten, the waiting bytes topped up first, then whole
		// blocks straight from `data` (length / 64 toward zero of them),
		// the rest kept waiting. Named by behavior.
		void Hash(void const * data, int length);

		// (?) The digest of everything hashed (big-endian words, 20
		// bytes) into `result` and kept in FinalResult (IsCached set);
		// the running state is not changed (the padding is hashed on
		// copies). A cached digest is copied out first and then computed
		// again all the same. Answers 20. Named by behavior.
		int Result(void * result);

		// (?) Moves up to what fills Partial from `*data` (not when there
		// is no data, nor when nothing waits and a whole block is left):
		// `*data`, `*length` and PartialCount follow; a full Partial is
		// hashed (Process_Block), emptied and counted into Length. Named
		// by behavior.
		void Process_Partial(unsigned char const ** data, int * length);

		// (?) One 64-byte block (big-endian words) folded into `acc` (a
		// __thiscall whose object is not read): SHA-1's 80 rounds. Named
		// by behavior.
		static void Process_Block(void const * block, unsigned * acc);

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
