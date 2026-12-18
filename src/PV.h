#pragma once
#include "PreallocatedArray.h"
#include "Move.h"

static constexpr size_t MAX_PV_LENGTH = 64;
typedef PreallocatedArray<Move, MAX_PV_LENGTH> PV_Array;
class PV
{
public:
	void append(const Move& m);
	void append(const PV& what); //appends another PV to this one
	void prepend(const Move& m);
	void prepend(const PV& what); //prepends other PV to this one
	PV_Array getMoves() const;

	static PV concat(const PV& lhs, const Move& rhs);
	static PV concat(const Move& lhs, const PV& rhs);
	static PV concat(const PV& lhs, const PV& rhs);
private:
	PV_Array storage;
};