#include "ipx/commbufferclass.h"

// gamemd 0x48BA80 CommBufferClass::AverageResponse() const (?)
unsigned CommBufferClass::AverageResponse() const
{
	return AverageResponseTime; // +0x1C
}

// gamemd 0x48BA90 CommBufferClass::MaxResponse() const (?)
unsigned CommBufferClass::MaxResponse() const
{
	return MaxResponseTime; // +0x20
}
