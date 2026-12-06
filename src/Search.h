#pragma once
#include "Move.h"
#include "UCI_Codec.h"
#include "PreallocatedArray.h"

struct SearchParams
{
	uint32_t maxDepth = 0; //in plies
	uint64_t timeDeadline = 0;
	uint64_t nodeBudget = 0;
};

struct SearchReturn
{
	Move bestMove;
	UCI_Codec uci;
};

/*
struct SearchReturn
{
	Move bestMove;
	float evaluation = 0;
	std::optional<int> mateIn;

	uint64_t nodesSearched = 0, depth;
	double searchSeconds, nodesPerSecond;
	bool endgameTablebaseHit, interrupted = false;

	std::string toUCI(bool showBestMove = true) const;
};*/

class GameState;
struct DerivedData;

typedef PreallocatedArray<Move, 64> PV_array;
class Search
{
public:
	Search(GameState& gameState);
	SearchReturn findBestMove(const SearchParams& params);
private:
	struct SearchReturnChild
	{
		float evalForSideToMove;
		Move bestMove;
		PV_array pv;
	};

	float evalForWhite(const DerivedData& dd);
	SearchReturnChild findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta);
	//Attempts to probe endgame tablebases and populate input argument with the probe result. 
	//Returns true on successfull probe. If probe fails (no endgame tablebases or position does not fit their requirements), nothing is modified and function returns false
	//rootNode should only be true for the search's root node
	bool probeEndgameTablebases(SearchReturnChild& out, bool rootNode);
	GameState& gs;
	SearchParams params;

	uint64_t nodesSearched, tbHits;
	//UCI_Codec ucified;
};