#pragma once

// A pull-style data chain: Get() asks the next link (ChainTo) for bytes.
// Links are doubly connected so that destroying one splices it out. Names
// from YRpp's Straws.h; converted from gamemd 0x6C9850 / 0x6C9890 / 0x6C98E0.
class Straw
{
public:
	Straw() = default;
	virtual ~Straw();                        // vtable slot 0

	// Chains this straw after `source`; detaches whatever was there before.
	virtual void Get_From(Straw * source);   // slot 1

	// Default: forwards to ChainTo, 0 when there is none.
	virtual int Get(void * buffer, int length);  // slot 2

	Straw(Straw const &) = delete;
	Straw & operator=(Straw const &) = delete;

	Straw * ChainTo = nullptr;    // +0x04 the straw we read from
	Straw * ChainFrom = nullptr;  // +0x08 the straw reading from us
};
