#include "TranspositionTable.h"

void TranspositionTable::clear()
{
	for (uint64_t i = 0; i < bucketCount; ++i) storage[i].clear();
}

void TranspositionTable::resizeToCount(uint64_t count)
{
	this->storage = std::make_unique<TranspositionTableEntry[]>(count);
	bucketCount = count;
	clear();
}

void TranspositionTable::resizeToMemoryAllowance(uint64_t memoryAllowanceInBytes)
{
	resizeToCount(memoryAllowanceInBytes / sizeof(TranspositionTableEntry));
}

TranspositionTableEntry* TranspositionTable::get(uint64_t hash)
{
	uint64_t bucket = hash % bucketCount;
	TranspositionTableEntry* p = &storage[bucket];
	if (p->isEmpty() || p->hash != hash) return nullptr;
	return p;
}

TranspositionTableEntry* TranspositionTable::tryInsert(const TranspositionTableEntry& entry)
{
	uint64_t bucket = entry.hash % bucketCount;
	TranspositionTableEntry& incumbent = storage[bucket];
	//since empty is depth 0 and 0 is invalid depth, this already includes occupancy check
	//Positions with pawn or piece count greater than incoming ones are unreachable without starting a new game
	 //TODO: other criteria to lose: smaller UPPER bound, bigger LOWER bound, castling rights that do not exist in comitted game state
	if (incumbent.depth < entry.depth //|| incumbent.pieceCount > entry.pieceCount || incumbent.pawnCount > incumbent.pawnCount //WRONG, these must use COMMITED game state, else we can remove stuff mid-search! 
		|| (incumbent.bound != TTBound::EXACT && entry.bound == TTBound::EXACT))
	{
		incumbent = entry;
		return &incumbent;
	}
	return nullptr;
}

uint64_t TranspositionTable::getBucketCount()
{
	return bucketCount;
}

bool TranspositionTableEntry::isEmpty()
{
	return depth == 0;
}

void TranspositionTableEntry::clear()
{
	depth = 0;
}
