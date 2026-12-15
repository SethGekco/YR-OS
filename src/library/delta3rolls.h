// Library Delta 3 (Phobos 0.3): LimboDelivery's rolls, shared with Delta
// 4's SW.Next= (delta3limbo.cpp). Library sources only; gamemd's files do
// not include it.
#pragma once

#include <cstddef>
#include <vector>

class INIClass;

namespace Library {
namespace Delta3 {

struct Rolls
{
	std::vector<double> Chances;           // .RollChances= (fractions)
	std::vector<std::vector<int>> Weights; // .RandomWeightsN= (RandomWeights= for 0)
};

// Reads `prefix`.RollChances= and `prefix`.RandomWeights0, 1, ...; a key
// not given leaves its part as it was.
void Read_Rolls(INIClass * ini, char const * section, char const * prefix, Rolls * rolls);

// The items picked of `count`: every one when neither part is given;
// else each roll that succeeds (one sure roll without chances) one item
// by its row's weights (later rolls the last row; equal without weights).
std::vector<std::size_t> Roll_Picks(Rolls const & rolls, std::size_t count);

} // namespace Delta3
} // namespace Library
