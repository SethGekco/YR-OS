#include "runtime/color.h"

// gamemd 0x517440 HsvColor::ToRgb(ColorStruct *) const (?)
ColorStruct * HsvColor::ToRgb(ColorStruct * result) const
{
	unsigned const h = Hue;
	unsigned const s = Saturation;
	unsigned const v = Value;

	// The hue circle is cut into sextants of 255/6, not 256/6, so hue 255
	// falls into a seventh sextant that the index wrap below folds back
	// onto the first.
	unsigned const sextant = (h * 6) / 0xFF;
	unsigned const fraction = (h * 6) % 0xFF;

	// Candidate channel values in the original's stack order; slot 0 is
	// never read (the wrapped indices stay within 1..6).
	unsigned values[7];
	values[0] = 0;
	values[1] = v;
	values[2] = v;
	values[3] = ((0xFF - (fraction * s) / 0xFF) * v) / 0xFF;          // falling edge
	values[5] = ((0xFF - s) * v) / 0xFF;                               // floor (the original divides this one signed; same result)
	values[4] = values[5];
	values[6] = ((0xFF - ((0xFF - fraction) * s) / 0xFF) * v) / 0xFF; // rising edge

	// Three slots two apart around the ring 1..6, starting two past the
	// sextant: red, then blue, then green.
	auto Wrap = [](unsigned index) { return (index > 4 ? index - 6 : index) + 2; };
	unsigned const red = Wrap(sextant);
	unsigned const blue = Wrap(red);
	unsigned const green = Wrap(blue);

	result->R = static_cast<unsigned char>(values[red]);
	result->G = static_cast<unsigned char>(values[green]);
	result->B = static_cast<unsigned char>(values[blue]);
	return result;
}
