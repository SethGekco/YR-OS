#include "runtime/pkey.h"

#include "runtime/pending.h"

// pending 0x632740 PKey::Encrypt(void const *, int, void *) const (?)
int PKey::Encrypt(void const * source, int length, void * dest) const
{
	return Pending::Call<int>(0x632740, this, source, length, dest);
}

// pending 0x632870 PKey::Decrypt(void const *, int, void *) const (?)
int PKey::Decrypt(void const * source, int length, void * dest) const
{
	return Pending::Call<int>(0x632870, this, source, length, dest);
}
