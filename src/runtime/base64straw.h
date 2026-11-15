#pragma once

#include "runtime/straw.h"

// (?) The straw that codes what it reads from its source as base64
// (runtime/base64.h) or decodes it, a block at a time: three bytes to four
// characters, or four characters to up to three bytes. The mirror image of
// Base64Pipe (runtime/base64pipe.h). The vtable is at 0x7EB764 (Get_From is
// Straw's); the constructor is inlined (INIClass::WriteUUBlock 0x526E80).
// YRpp does not declare the class: the class and field names are chosen by
// behavior.
class Base64Straw : public Straw
{
public:
	// `mode` 0 codes (Encode), anything else decodes.
	explicit Base64Straw(int mode) : Mode(mode) {}

	~Base64Straw() override;

	// Up to `length` bytes: what is left of the coded block first, then
	// block after block, each read from the source (Straw::Get, a direct
	// call: three bytes to code or four characters to decode) and coded
	// with the count the source gave. Ends when `length` is met or a block
	// codes to nothing (the source ran dry); answers the bytes given. 0 for
	// a length below 1.
	//
	// Quirk kept: what is left of a block is taken from its end (the
	// block's size less the count left), so a decoded block shorter than
	// three bytes (a group cut by '=') hands out the wrong bytes: the last
	// ones of the three instead of the first.
	int Get(void * buffer, int length) override;

	enum : int {
		Encode = 0,
		Decode = 1,
	};

	int Mode;                    // +0x0C (?) 0 codes, else decodes
	int Counter = 0;             // +0x10 (?) the coded bytes not yet handed out
	char Coded[4] = {};          // +0x14 (?) a block of four characters
	unsigned char Plain[3] = {}; // +0x18 (?) a block of three bytes
};
