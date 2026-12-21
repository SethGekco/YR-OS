#pragma once

// Library Delta 6 (Phobos 0.5) randomized animations, for the library's
// own files (delta6anims.cpp): where 0.5 lets an animation key list more
// than one, one of them is played at random.

#include <vector>

class AnimTypeClass;
class INIClass;

namespace Library {
namespace Delta6 {

// Reads `key` as a list of AnimTypes ("none" left out) into `list` when it
// is given; false when it is not (an empty value counts as not given, as
// for the one-name keys).
bool Read_Anim_List(INIClass * ini, char const * section, char const * key, std::vector<AnimTypeClass *> & list);

// Reads `key` into `list` from Delta 6 (the first of it into `one`), else
// one name into `one` as before ("none" or empty: null); unchanged when the
// key is not given.
void Read_Anim_Or_List(INIClass * ini, char const * section, char const * key, AnimTypeClass *& one,
	std::vector<AnimTypeClass *> & list);

// One of `list` at random from the scenario's numbers (modelled); a list
// of one takes no number; null when empty.
AnimTypeClass * Pick_Anim(std::vector<AnimTypeClass *> const & list);

// `one` unless `list` holds more than one: then one of them at random.
AnimTypeClass * One_Of(AnimTypeClass * one, std::vector<AnimTypeClass *> const & list);

} // namespace Delta6
} // namespace Library
