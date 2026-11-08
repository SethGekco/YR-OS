#pragma once

// Tunnel tubes. Only the array's count is declared: it is the Count of the
// DynamicVectorClass<TubeClass*> TubeClass::Array at 0x8B4138 (MERGE when
// the array itself exists).
class TubeClass
{
public:
	static int ArrayCount; // 0x8B4148
};
