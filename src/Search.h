#pragma once
#include "Move.h"

struct SearchParams
{
	uint32_t maxDepth = 0; //in plies
	uint64_t timeDeadline = 0;
	uint64_t nodeBudget = 0;
};

struct SearchReturn
{
	Move bestMove;
	float evaluation = 0;
	std::optional<int> mateIn;

	uint64_t nodesSearched = 0, depth;
	double searchSeconds, nodesPerSecond;
	bool endgameTablebaseHit, interrupted = false;

	std::string toUCI(bool showBestMove = true) const;
};

class GameState;
struct DerivedData;

class Search
{
public:
	Search(GameState& gameState);
	SearchReturn findBestMove(const SearchParams& params);
private:
	float evalForWhite(const DerivedData& dd);
	SearchReturn findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta);
	//Attempts to probe endgame tablebases and populate `out` with the probe result. Returns true on successfull probe. If probe fails (no endgame tablebases or position does not fit their requirements), `out` is unmodified and function returns false
	bool probeEndgameTablebases(SearchReturn& out);
	GameState& gs;
	SearchParams params;

	uint64_t nodesSearched = 0;
	bool shouldTerminate;
};