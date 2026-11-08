#include "layer/layerclass.h"

#include "object/objectclass.h"

// gamemd 0x551A30 LayerClass::Sort()
void LayerClass::Sort()
{
	// The later object's key is fetched first.
	for (int index = 0; index < Count - 1; ++index) {
		ObjectClass * later = Items[index + 1];
		ObjectClass * earlier = Items[index];
		int const laterKey = later->GetYSort();
		int const earlierKey = earlier->GetYSort();
		if (laterKey < earlierKey) {
			Items[index + 1] = earlier;
			Items[index] = later;
		}
	}
}
