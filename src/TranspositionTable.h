#pragma once
#include "Move.h"
#include <memory>

enum class TTBound : uint8_t
{
	LOWER,
	UPPER,
	EXACT
};

struct TranspositionTableEntry
{
	uint8_t depth = 0;
	TTBound bound;
	uint16_t pieceCount : 6, pawnCount : 5, castlingRights : 4;
	float evalForSideToMove;
	uint64_t hash;
	std::optional<Move> bestMove;
	//uint16_t plyIndex;

	bool isEmpty();
	void clear(); //mark this entry as empty
};

class TranspositionTable
{
public:
	void clear(); //removes all entries from the table. Does not change it's size
	void resizeToCount(uint64_t count); //removes all entries from the table and changes it's element count to input argument
	void resizeToMemoryAllowance(uint64_t memoryAllowanceInBytes); //removes all entries from the table and changes it's element count to occupy no more than input bytes

	TranspositionTableEntry* get(uint64_t hash); //returns a pointer to the element with the specified hash if it exists or nullptr otherwise. 
	TranspositionTableEntry* tryInsert(const TranspositionTableEntry& entry); //returns a pointer to the table entry if insertion was successfull or nullptr otherwise. The insertion can fail if incoming entry fails to evict incumbent entry at that bucket.

	uint64_t getBucketCount();
private:
	std::unique_ptr<TranspositionTableEntry[]> storage;
	uint64_t bucketCount = 0;
};