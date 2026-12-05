#pragma once

#include "runtime/shapipe.h"
#include "runtime/straw.h"

// (?) A straw that runs what it draws through SHA-1 (SHAPipe's engine at
// +0x10, after a flag at +0x0C). Only two of its functions are in the
// executable (0x69E9F0, 0x69EA30), with no caller and no vtable naming
// them, so the class and its names are chosen by behavior.
class SHAStraw : public Straw
{
public:
	// The bytes from the straw before it (Straw::Get, 0x6C98E0, not
	// through the vtable), hashed (SHAPipe::Engine::Hash, 0x69D960) unless
	// IsDisabled; their number. 0 at once without a buffer or for a
	// length under 1.
	int Get(void * buffer, int length) override;

	// The 20-byte digest so far into `result` (SHAPipe::Engine::Result,
	// 0x69D9E0); answers what it answers (20).
	int Result(void * result);

	bool IsDisabled = false; // +0x0C  (?) the bytes pass unhashed
	SHAPipe::Engine SHA;     // +0x10
};
