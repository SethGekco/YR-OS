#pragma once

#include "runtime/pipe.h"

class FileClass;

// A pipe that writes to a FileClass, opening the file for writing on the
// first Put when it is not open and closing it at End or when the pipe
// dies. Names from YRpp's Pipes.h; converted from gamemd 0x7BA420 /
// 0x7BA450 / 0x7BA480 (vtable at 0x7E4DA0). The constructor is inlined
// everywhere in the executable and carries no marker.
class FilePipe : public Pipe
{
public:
	explicit FilePipe(FileClass * file = nullptr)
		: File(file)
		, HasOpened(false)
	{
	}

	// Closes the file when this pipe opened it, then unchains.
	~FilePipe() override;

	// Flushes the chain, then closes the file when this pipe opened it;
	// answers what Flush did.
	int End() override;

	// Writes `length` bytes, opening the file for writing first when it is
	// not open (the open's result is not checked); 0 without a file, source
	// or positive length.
	int Put(void const * source, int length) override;

	FileClass * File;  // +0x0C
	bool HasOpened;    // +0x10 this pipe opened the file
};
