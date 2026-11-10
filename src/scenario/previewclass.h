#pragma once

class Surface;

// The map preview picture of the scenario dialogs. Names from YRpp's
// PreviewClass.h; 4 bytes in the executable. Converted from gamemd 0x6406E0
// and 0x6406F0. MERGE: DrawStartPoints 0x640710, DrawMap 0x640A40,
// GeneratePreviewImage 0x641140, the preview pack readers and writers.
class PreviewClass
{
public:
	PreviewClass();

	// Deletes the picture (its deleting destructor, vtable slot 0) and
	// clears the pointer.
	~PreviewClass();

	Surface * ImageSurface;  // +0x00  a DSurface in the original
};
