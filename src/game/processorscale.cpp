#include "game/processorscale.h"

#include "game/game.h"
#include "runtime/fpu.h"
#include "runtime/millisecondtimerclass.h"

// gamemd 0x68B8A0 Game::ProcessorScaled(int) (?)
// (?) no caller in the executable.
int Game::ProcessorScaled(int value)
{
	int family;
	bool hasMMX;
	Game::IdentifyProcessor(&family, &hasMMX, nullptr, 0); // 0x4E6150
	if (family > 5) {
		value = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(value), 0.8)); // 0x7F0E50; 0x7C5F00
	}
	int speed = 0;
	long high = 0;
	unsigned const low = MillisecondTimerClass::PerformanceFrequency(&high); // 0x5CAF70
	if (low != 0 || high != 0) {
		// Each half loaded as a 64-bit integer with a zero top (fild qword).
		double const top = static_cast<double>(static_cast<unsigned>(high));
		double const frequency = FPU::Chop_Add(FPU::Chop_Multiply(top, 4294967296.0), static_cast<double>(low)); // 0x7E51F8
		speed = FPU::Ftol(FPU::Chop_Multiply(frequency, 1e-06)); // 0x7EF918
	}
	// fild, fmul 200.0 (0x7F0E58), fidiv the speed.
	return FPU::Ftol(FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(value), 200.0), static_cast<double>(speed)));
}
