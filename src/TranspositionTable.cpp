#include "TranspositionTable.h"
#include <bit>
#include "GameState.h"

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
	assert(entry.depth > 0);
	uint64_t bucket = entry.hash % bucketCount;
	TranspositionTableEntry& incumbent = storage[bucket];
	//Since empty is depth 0 and 0 is invalid depth, this already includes occupancy check.
	//Empty entries (depth == 0) can be safely overwritten.
	//Positions unreachable from committed game state without starting a new game can be safely evicted. These positions are:
	//where pawn or piece count is greater than committed ones 
	//that have castling rights that are not present in committed ones
	//Otherwise, priority system decides whether or not incoming entry should overwrite the incumbent one.
	 //TODO: other criteria to lose: smaller UPPER bound, bigger LOWER bound
	TTEvictionReason evictReason = TTEvictionReason::EVICTION_FAILED;
	if (incumbent.isEmpty()) evictReason = TTEvictionReason::OVERWROTE_EMPTY;
	else if (incumbent.depth < entry.depth) evictReason = TTEvictionReason::INCUMBENT_DEPTH_LESS_THAN_INCOMING;
	else if (isUnreachableEntry(incumbent)) evictReason = TTEvictionReason::EVICTED_UNREACHABLE_ENTRY;
	else if (incumbent.bound != TTBound::EXACT && entry.bound == TTBound::EXACT) evictReason = TTEvictionReason::EXACT_EVICTED_NOT_EXACT;

	if (evictReason != TTEvictionReason::EVICTION_FAILED)
	{
		evictionStats[size_t(evictReason)]++;
		incumbent = entry;
		return &incumbent;
	}
	return nullptr;
}

uint64_t TranspositionTable::getBucketCount() const
{
	return bucketCount;
}

std::unordered_map<TTEntryStatus, uint64_t> TranspositionTable::getEntryStats() const
{
	std::unordered_map<TTEntryStatus, uint64_t> stats;
	for (uint64_t i = 0; i < bucketCount; ++i)
	{
		const TranspositionTableEntry& entry = storage[i];
		if (entry.isEmpty()) stats[TTEntryStatus::EMPTY]++;
		else if (isUnreachableEntry(entry)) stats[TTEntryStatus::UNREACHABLE]++;
		else stats[TTEntryStatus::OCCUPIED]++;
	}
	return stats;
}

TTEvictionStats TranspositionTable::getAndResetEvictionStats()
{
	auto x = evictionStats;
	for (auto& it : evictionStats) it = 0;
	return x;
}

void TranspositionTable::commitGameState(GameState& gs)
{
	committedPieceCount = std::popcount(gs.st.board.white | gs.st.board.black);
	committedPawnCount = std::popcount(gs.st.board.pawns);
	committedCastlingRights = gs.st.castlingRights.toUint();
}

bool TranspositionTable::isUnreachableEntry(const TranspositionTableEntry& entry) const
{
	return entry.pieceCount > committedPieceCount || entry.pawnCount > committedPawnCount
		|| (entry.castlingRights & ~committedCastlingRights); //this bitwise expression is nonzero only for case where entry's castling rights are less restrictive than committed ones;
}

bool TranspositionTableEntry::isEmpty() const
{
	return depth == 0;
}

void TranspositionTableEntry::clear()
{
	depth = 0;
}

std::string StringifyEnum(TTEvictionReason reason)
{
	switch (reason)
	{
	case TTEvictionReason::OVERWROTE_EMPTY:
		return "Overwrote empty entry";
	case TTEvictionReason::INCUMBENT_DEPTH_LESS_THAN_INCOMING:
		return "Incumbent depth less than incoming";
	case TTEvictionReason::EVICTED_UNREACHABLE_ENTRY:
		return "Evicted unreachable entry";
	case TTEvictionReason::EXACT_EVICTED_NOT_EXACT:
		return "Exact evaluation evicted not exact";
	case TTEvictionReason::EVICTION_FAILED:
		return "Eviction failed";
	case TTEvictionReason::COUNT:
		return "TTEvictionReason::Count";
	default:
		return "Unknown TTEvictionReason: " + std::to_string(size_t(reason));
	}
}
