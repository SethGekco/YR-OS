#include "runtime/straw.h"

// gamemd 0x6C9850 Straw::~Straw()
// gamemd 0x4AEC10 Straw::~Straw() (deleting)
Straw::~Straw()
{
	if (ChainTo != nullptr) {
		ChainTo->ChainFrom = ChainFrom;
	}
	if (ChainFrom != nullptr) {
		ChainFrom->Get_From(ChainTo);
	}
	ChainFrom = nullptr;
	ChainTo = nullptr;
}

// gamemd 0x6C9890 Straw::Get_From(Straw * source)
void Straw::Get_From(Straw * source)
{
	if (ChainTo != source) {
		if (source != nullptr && source->ChainFrom != nullptr) {
			source->ChainFrom->Get_From(nullptr);
			source->ChainFrom = nullptr;
		}
		if (ChainTo != nullptr) {
			ChainTo->ChainFrom = nullptr;
		}
		ChainTo = source;
		if (source != nullptr) {
			source->ChainFrom = this;
		}
	}
}

// gamemd 0x6C98E0 Straw::Get(void * buffer, int length)
int Straw::Get(void * buffer, int length)
{
	if (ChainTo != nullptr) {
		return ChainTo->Get(buffer, length);
	}
	return 0;
}
