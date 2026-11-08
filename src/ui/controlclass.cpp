#include "ui/controlclass.h"

// gamemd 0x48E520 ControlClass::ControlClass(unsigned int, int, int, int, int, GadgetFlag, bool)
ControlClass::ControlClass(unsigned id, int x, int y, int width, int height, unsigned flags, bool sticky)
	: GadgetClass(x, y, width, height, flags, sticky)
	, ID(id)
	, SendTo(nullptr)
{
}
