#pragma once

#include "runtime/pipe.h"

// (?) A pipe that codes what passes through it as base64 (runtime/base64.h)
// or decodes it, a block at a time: three bytes to four characters, or four
// characters to up to three bytes. A short block waits in the pipe until
// the next Put fills it or Flush codes it. The vtable is at 0x7EB774 (End
// and Put_To are Pipe's); the constructor is inlined (INIClass::ReadUUBlock
// 0x526FB0). YRpp does not declare the class: the class and field names are
// chosen by behavior.
class Base64Pipe : public Pipe
{
public:
	// `mode` 0 codes (Encode), anything else decodes (the reader passes 1).
	explicit Base64Pipe(int mode) : Mode(mode) {}

	~Base64Pipe() override;

	// Codes the waiting short block (when there is one) down the chain,
	// then flushes the chain; answers both counts added.
	int Flush() override;

	// Tops up the waiting block and codes it when full, codes the whole
	// blocks of `source`, and keeps the rest waiting. Answers what the next
	// pipes report for the coded blocks (Pipe::Put: their length when
	// nothing is chained). A null source or a length below 1 goes straight
	// to Pipe::Put.
	int Put(void const * source, int length) override;

	enum : int {
		Encode = 0,
		Decode = 1,
	};

	int Mode;                  // +0x0C (?) 0 codes, else decodes
	int Counter = 0;           // +0x10 (?) the bytes waiting in the block
	char Coded[4] = {};        // +0x14 (?) a block of four characters
	unsigned char Plain[3] = {}; // +0x18 (?) a block of three bytes
};
