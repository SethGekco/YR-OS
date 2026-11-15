#pragma once

class BSurface;
class FileClass;

// The base of the Deluxe Paint animation reader (AnimFile, movie/animfile.h;
// both names from the executable's type information): a vtable of 8 slots
// at 0x7E35A8 and nothing else. Its own slots 1 to 7 all hold 0x4C9150
// (xor eax, eax; ret: the stub AbstractClass::Size shares), so each answers
// 0. That stub pops no arguments, so the slots that take one (1 and 3)
// would leave it on the caller's stack; nothing makes a bare Animate, so
// they are never reached. The slot names are AnimFile's (?).
class Animate
{
public:
	Animate() = default;
	Animate(Animate const &) = delete;
	Animate & operator=(Animate const &) = delete;

	// Slot 0 (+0x00): restores the vtable (0x7E35A8) and, on flag 1, frees
	// the object.
	// gamemd 0x427270 Animate::~Animate() (deleting)
	virtual ~Animate() = default;

	// Slots 1 to 7 (+0x04 to +0x1C): 0 (see above).
	virtual bool Open(FileClass * file) { (void)file; return false; }  // +0x04
	virtual void Close() {}                                             // +0x08
	virtual BSurface * GetFrame(int frame) { (void)frame; return nullptr; } // +0x0C
	virtual unsigned char * GetPalette() { return nullptr; }            // +0x10
	virtual int FrameCount() const { return 0; }                        // +0x14
	virtual unsigned short Width() const { return 0; }                  // +0x18
	virtual unsigned short Height() const { return 0; }                 // +0x1C
};
