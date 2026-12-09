#pragma once
#include "PreallocatedArray.h"
#include "Move.h"

static constexpr size_t MAX_PV_LENGTH = 64;
typedef PreallocatedArray<Move, MAX_PV_LENGTH> PV_Array;
class PV
{
public:
	void append(const Move& m);
	void prepend(const Move& m);
	PV_Array getMoves() const;
private:
	PV_Array storage;
};