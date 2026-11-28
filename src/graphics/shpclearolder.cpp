#include "graphics/shpclearolder.h"

#include "graphics/shpstruct.h"

#include <new>

// gamemd 0x69E320 SHP_Clear_Older(unsigned) (?)
void SHP_Clear_Older(unsigned stamp)
{
	for (SHPReference * reference = SHPReference::First; reference != nullptr; reference = reference->Next) { // 0xB077B0
		if (reference->unknown_20 <= stamp && reference->Type == -1 && reference->Loaded) {
			// The steps of Unload (0x69E100), inline: the loaded shape
			// destroyed (a reference inside it unloaded by a call to
			// Unload, unlinked, its name freed) and freed.
			reference->Unload();
		}
	}
	if (SHPStruct::ScratchData != nullptr) { // 0xB077B4
		SHPStruct * const scratch = SHPStruct::ScratchData;
		scratch->~SHPStruct(); // inline
		::operator delete(scratch); // 0x7C8B3D
		SHPStruct::ScratchData = nullptr;
		SHPStruct::ScratchSize = 0;  // 0xB077B8
		SHPStruct::ScratchIndex = 0; // 0xB077BC
	}
}
