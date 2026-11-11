#include "ui/wwmouseclass.h"

// gamemd 0x7BA320 WWMouseClass::IsRefCountNegative()
bool WWMouseClass::IsRefCountNegative() const
{
	return RefCount < 0;
}

// gamemd 0x7BA330 WWMouseClass::IsCaptured()
bool WWMouseClass::IsCaptured() const
{
	return Captured;
}

// gamemd 0x7B89F0 WWMouseClass::GetRefCount()
int WWMouseClass::GetRefCount() const
{
	return RefCount;
}

// gamemd 0x7BA340 WWMouseClass::GetX()
int WWMouseClass::GetX() const
{
	return XY1.X;
}

// gamemd 0x7BA350 WWMouseClass::GetY()
int WWMouseClass::GetY() const
{
	return XY1.Y;
}

// gamemd 0x7BA360 WWMouseClass::GetCoords(Point2D*)
void WWMouseClass::GetCoords(Point2D * buffer) const
{
	buffer->X = XY1.X;
	buffer->Y = XY1.Y;
}

// gamemd 0x7BA380 WWMouseClass::SetCoords(Point2D)
void WWMouseClass::SetCoords(Point2D coords)
{
	XY1.X = coords.X;
	XY1.Y = coords.Y;
}

WWMouseClass * WWMouseClass::Instance = nullptr; // 0x887640
