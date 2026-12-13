#pragma once
#include <cstdint>
#include "Move.h"

class GameState;
class Board;
struct DeriveOptions
{
	bool makeLegalMoveList = true;
	bool skipPinChecks = false;
};
struct TeamInfo
{
	uint64_t allies, enemies, kingAttackers = 0, kingIndex, attackedSquares = 0, kingBit, checkers = 0,
		kings, queens, rooks, bishops, knights, pawns;
	const uint64_t *pawnMoves, *pawnCaptures;
};
struct DerivedData
{
	//std::array<uint64_t, 64> motionMatrix; //can piece at square i move into square j?
	TeamInfo white, black;
	MoveList legalMoves;

	DerivedData() {};
	//derives various useful data from game state provided, such as:
	//legal moves on this position
	//squares attacked by black/white
	//pieces checking white/black king, etc
	DerivedData(GameState& gs, DeriveOptions opts = {});

	//Returns a bit mask of squares a rook at square ind attacks. This only checks obstructions, not legality of moves.
	//rookAllies are used to filter out allies and paths blocked by them and must be a mask of pieces same team as the rook in question
	static uint64_t getSquaresAttackedByRookAt(uint64_t ind, uint64_t rookAllies, const Board& board);

	//Returns a bit mask of squares a bishop at square ind attacks. This only checks obstructions, not legality of moves.
	//bishopAllies are used to filter out allies and paths blocked by them and must be a mask of pieces same team as the bishop in question
	static uint64_t getSquaresAttackedByBishopAt(uint64_t ind, uint64_t bishopAllies, const Board& board);

	//Returns true if square is attacked for: white if forWhite == true, else for black
	static bool isSquareAttacked(uint64_t sqInd, bool forWhite, const Board& board);
};