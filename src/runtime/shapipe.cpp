#include "runtime/shapipe.h"

#include "runtime/pending.h"

// gamemd 0x477750 SHAPipe::~SHAPipe() (deleting)
SHAPipe::~SHAPipe()
{
	// Pipe's destructor (0x631C80) runs after this; the engine needs none.
}

// pending 0x69E9B0 SHAPipe::Put(void const *, int)
int SHAPipe::Put(void const * source, int length)
{
	return Pending::Call<int>(0x69E9B0, this, source, length);
}

// pending 0x69E9E0 SHAPipe::Result(void *)
int SHAPipe::Result(void * result)
{
	return Pending::Call<int>(0x69E9E0, this, result);
}
