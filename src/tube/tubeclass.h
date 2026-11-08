#pragma once

// Tunnel tubes. Only the array's words are declared: Items and Count of
// the DynamicVectorClass<TubeClass*> TubeClass::Array at 0x8B4138 (MERGE
// when the array itself exists).
class TubeClass
{
public:
	static TubeClass ** ArrayItems; // 0x8B413C
	static int ArrayCount;          // 0x8B4148
};
