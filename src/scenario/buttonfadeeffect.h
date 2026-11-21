#pragma once

// (?) A cameo button's fade on the dropship loadout screen
// (Dropship_Loadout, 0x4B6C30): the RTTI names the class, which has no
// vtable; 0x14 bytes from operator new. The field names are by behavior.
//
// The fade darkens the button's alpha from 127 down to 63 while Direction
// is negative, then brightens it back to 127 (the loop deletes the effect
// there); one that StayDim marks is deleted at 63 instead, leaving the
// button dim (its type's allowance used up). The alpha goes into the alpha
// buffer under the button (ABuffer::FillRect).
class ButtonFadeEffect
{
public:
	unsigned StartTime = 0;  // +0x00  timeGetTime when the current direction began
	int Index = 0;           // +0x04  the type's index in the screen's type list
	float Alpha = 0.0f;      // +0x08  the alpha last drawn, 63 to 127
	float Direction = 0.0f;  // +0x0C  -1 darkening, 1 brightening
	bool StayDim = false;    // +0x10  deleted at 63 instead of 127
};
