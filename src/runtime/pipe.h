#pragma once

// A push-style data chain: Put() hands bytes to the next link (ChainTo).
// The mirror image of Straw. Names from YRpp's Pipes.h; converted from
// the functions at 0x631C80 / 0x631CC0 / 0x631D10 / 0x631D30 / 0x477740.
// The vtable is at 0x7E6218.
class Pipe
{
public:
	Pipe() = default;
	virtual ~Pipe();                            // vtable slot 0

	// Default: forwards to ChainTo, 0 when there is none.
	virtual int Flush();                        // slot 1

	// Flush() through the vtable (FilePipe also closes its file).
	virtual int End();                          // slot 2

	// Chains this pipe before `sink`; flushes and detaches the old sink.
	virtual void Put_To(Pipe * sink);           // slot 3

	// Default: forwards to ChainTo and reports `length` either way.
	virtual int Put(void const * source, int length);  // slot 4

	Pipe(Pipe const &) = delete;
	Pipe & operator=(Pipe const &) = delete;

	Pipe * ChainTo = nullptr;    // +0x04 the pipe we write to
	Pipe * ChainFrom = nullptr;  // +0x08 the pipe writing to us
};
