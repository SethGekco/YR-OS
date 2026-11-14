#pragma once

#include "ini/iniclass.h"
#include "runtime/vectorclass.h"

#include <string>

// INIClass::WriteTypeList, declared in ini/iniclass.h: a template here
// because every list of type pointers in the executable goes through the
// one function (each element's ID at +0x24).

// The original joins the IDs in a 512-byte buffer with strcat and no
// bound; a longer list runs past it. Here the text is kept whole. A
// separator goes in only after a non-empty text (an empty first ID adds
// none).
// gamemd 0x4766F0 INIClass::WriteTypeList(const char*, const char*, DynamicVectorClass<T> const &) (?)
template<class T>
void INIClass::WriteTypeList(char const * section, char const * key, DynamicVectorClass<T> const & list)
{
	std::string text;
	for (int i = 0; i < list.Count; ++i) { // +0x10
		if (!text.empty()) {
			text += ","; // 0x817F70
		}
		text += list.Items[i]->ID; // +0x04; +0x24
	}
	WriteString(section, key, text.c_str()); // 0x528660
}
