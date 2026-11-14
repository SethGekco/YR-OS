#include "runtime/pipe.h"

// gamemd 0x631C80 Pipe::~Pipe()
// gamemd 0x4AEC80 Pipe::~Pipe() (deleting)
Pipe::~Pipe()
{
	if (ChainTo != nullptr) {
		ChainTo->ChainFrom = ChainFrom;
	}
	if (ChainFrom != nullptr) {
		ChainFrom->Put_To(ChainTo);
	}
	ChainFrom = nullptr;
	ChainTo = nullptr;
}

// gamemd 0x631D30 Pipe::Flush()
int Pipe::Flush()
{
	if (ChainTo != nullptr) {
		return ChainTo->Flush();
	}
	return 0;
}

// gamemd 0x477740 Pipe::End()
int Pipe::End()
{
	return Flush();
}

// gamemd 0x631CC0 Pipe::Put_To(Pipe * sink)
void Pipe::Put_To(Pipe * sink)
{
	if (ChainTo != sink) {
		if (sink != nullptr && sink->ChainFrom != nullptr) {
			sink->ChainFrom->Put_To(nullptr);
			sink->ChainFrom = nullptr;
		}
		if (ChainTo != nullptr) {
			ChainTo->ChainFrom = nullptr;
			ChainTo->Flush();
		}
		ChainTo = sink;
		if (sink != nullptr) {
			sink->ChainFrom = this;
		}
	}
}

// gamemd 0x631D10 Pipe::Put(void const * source, int length)
int Pipe::Put(void const * source, int length)
{
	if (ChainTo != nullptr) {
		return ChainTo->Put(source, length);
	}
	// Nothing downstream: the bytes are dropped but counted as written.
	return length;
}
