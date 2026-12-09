#include "GameState.h"
#include <sstream>
#include <assert.h>
#include <unordered_map>
#include <SDL3/SDL.h>
#include <tbprobe.h>
#include "globals.h"
#include "BondcatException.h"
#include <unordered_set>
#include <set>
#include <algorithm>
#include "UCI_Codec.h"

#pragma warning(push)
#pragma warning(disable : 6262) //"This function uses X bytes of stack, consider moving to heap"

GameState::GameState()
{
	this->stateStack.push_back({});
	//this->stateStack.reserve(1024);
}

//accepts only uint64_t values, fails to compile if they aren't uint64 (doesn't convert them automatically)
template<typename... Ts>
	requires (std::same_as<Ts,uint64_t> && ...)
uint64_t MurmurHash64A(Ts... values)
{
	constexpr uint64_t m = 0xc6a4a7935bd1e995ULL;
	uint64_t h = 0x9e3779b97f4a7c15ULL ^ (m * (sizeof...(values) * sizeof(uint64_t)));
	auto add = [&h](uint64_t k) noexcept {
		k *= m;
		k ^= k >> 47;
		k *= m;

		h ^= k;
		h *= m;
	};
	(add(values), ...);

	h ^= h >> 47;
	h *= m;
	h ^= h >> 47;

	return h;
}
uint64_t GameState::hash()
{
	uint64_t extra = st.castlingRights.toUint();
	extra |= uint64_t(st.whitesTurn) << 4;
	extra |= std::min<uint64_t>(getRepetitionCount(), 3) << 5;
	return MurmurHash64A(extra, st.board.white, st.board.black, st.board.kings, st.board.queens, st.board.rooks, st.board.bishops, st.board.knights, st.board.pawns, st.enpassant);
}


//Scans a ray originating at sqaure ind going in direction D
//Checks for obstructions on the way and returns the bit mask of the squares the ray can travel to unimpeded
//Correctly takes into account allies and enemies (stops at first enemy (capture) or right before first ally on the way)
template<Direction D>
uint64_t scanRay(uint64_t ind, uint64_t allies, uint64_t enemies, const Board& board)
{
	uint64_t ray = Globals::directionRaysByOrigin[ind][size_t(D)];
	uint64_t notEmpty = board.white | board.black;
	uint64_t occludersMask = ray & notEmpty;
	if (!occludersMask) return ray;

	//TODO: lzcnt/tzcnt return 64 for all zeroes, and shifting by that is UB (in fact, it breaks on my system by rejecting paths that are correct). 
	//Thus, branches for now. Think about ways of removing branches
	using enum Direction;
	uint64_t firstOccluderInd; //index of first occluder on the path, does not differentiate teams
	uint64_t pathable; //mask indicating pathable squares (1 for steps before first occluder, 0 after)
	//tzcnt and lzcnt basically scan the board in different directions, thus, the order defines first occluder index and what counts as "before first occluder"
	if constexpr (D == LEFT || D == UP || D == LEFT_UP || D == RIGHT_UP)
	{
		firstOccluderInd = 63 - _lzcnt_u64(occludersMask);
		pathable = ray & ~((1ull << firstOccluderInd) - 1);
	}
	else
	{
		firstOccluderInd = _tzcnt_u64(occludersMask);
		uint64_t shiftMsk = 1ull << firstOccluderInd; //since shift by variable 64 is UB, an occluder at 63 (h1) would break naive 1ull<<(firstOccluderInd+1))
		pathable = ray & ((shiftMsk << 1) - 1);
	}

	pathable &= ~allies;
	return pathable;
}
uint64_t GameState::getSquaresAttackedByRookAt(uint64_t ind, uint64_t rookAllies)
{
	using enum Direction;
	uint64_t empty = ~(st.board.white | st.board.black);
	uint64_t paths = scanRay<LEFT>(ind, rookAllies, ~rookAllies & ~empty, st.board);
	paths |= scanRay<RIGHT>(ind, rookAllies, ~rookAllies & ~empty, st.board);
	paths |= scanRay<UP>(ind, rookAllies, ~rookAllies & ~empty, st.board);
	paths |= scanRay<DOWN>(ind, rookAllies, ~rookAllies & ~empty, st.board);
	return paths;
}

uint64_t GameState::getSquaresAttackedByBishopAt(uint64_t ind, uint64_t bishopAllies)
{
	using enum Direction;
	uint64_t empty = ~(st.board.white | st.board.black);
	uint64_t paths = scanRay<LEFT_UP>(ind, bishopAllies, ~bishopAllies & ~empty, st.board);
	paths |= scanRay<RIGHT_UP>(ind, bishopAllies, ~bishopAllies & ~empty, st.board);
	paths |= scanRay<LEFT_DOWN>(ind, bishopAllies, ~bishopAllies & ~empty, st.board);
	paths |= scanRay<RIGHT_DOWN>(ind, bishopAllies, ~bishopAllies & ~empty, st.board);
	return paths;
}

bool GameState::isSquareAttacked(uint64_t sqInd, bool forWhite)
{
	//abusing the symmetry of attacks:
	//If a square is attacked by knight/king, then knight/king at this square can also attack the attacker
	uint64_t enemies = forWhite ? st.board.black : st.board.white;
	uint64_t allies = forWhite ? st.board.white: st.board.black;
	if (st.board.knights & enemies & Globals::knightMoves[sqInd]) return true;
	if (st.board.kings & enemies & Globals::kingMoves[sqInd]) return true;

	//Same for sliders. If enemy slider is attacked by us, then we are also attacked
	uint64_t sqBit = 1ull << sqInd;
	if (getSquaresAttackedByBishopAt(sqInd, allies) & enemies & (st.board.bishops | st.board.queens)) return true;
	if (getSquaresAttackedByRookAt(sqInd, allies) & enemies & (st.board.rooks | st.board.queens)) return true;

	if (forWhite) return Globals::whitePawnCaptures[sqInd] & enemies & st.board.pawns;
	else return Globals::blackPawnCaptures[sqInd] & enemies & st.board.pawns;
	return false;
}

uint32_t GameState::getRepetitionCount()
{
	uint32_t repetitions = 0;
	if (st.halfmoves > 0)
	{
		for (int i = this->stateStack.size() - 1; i >= 0; i -= 2)
		{
			//if (this->stateStack[i].halfmoves == 0) break;
			if (this->stateStack[i] == st) ++repetitions;
			if (repetitions >= 3) return repetitions;
		}
	}
	return repetitions;
}

uint32_t GameState::getRollbackIndex() const
{
	return stateStack.size();
}

GameState GameState::newGame()
{
	return fromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

Team GameState::getCurrentTurnTeam()
{
	if (st.whitesTurn) return Team::WHITE;
	return Team::BLACK;
}

StateStackEntry& GameState::getTopStateStackEntry()
{
	return stateStack.back();
}

Piece GameState::getPieceAt(Square s) const
{
	using enum TeamedPieceType;
	assert(s.inBounds());
	uint64_t bit = 1ull << s.toIndex();
	const StateStackEntry& top = this->stateStack.back();
	if (bit & top.board.white & top.board.kings) return WHITE_KING;
	if (bit & top.board.white & top.board.queens) return WHITE_QUEEN;
	if (bit & top.board.white & top.board.rooks) return WHITE_ROOK;
	if (bit & top.board.white & top.board.bishops) return WHITE_BISHOP;
	if (bit & top.board.white & top.board.knights) return WHITE_KNIGHT;
	if (bit & top.board.white & top.board.pawns) return WHITE_PAWN;
	if (bit & top.board.black & top.board.kings) return BLACK_KING;
	if (bit & top.board.black & top.board.queens) return BLACK_QUEEN;
	if (bit & top.board.black & top.board.rooks) return BLACK_ROOK;
	if (bit & top.board.black & top.board.bishops) return BLACK_BISHOP;
	if (bit & top.board.black & top.board.knights) return BLACK_KNIGHT;
	if (bit & top.board.black & top.board.pawns) return BLACK_PAWN;
	return EMPTY;
}

void GameState::updateStatus(const DerivedData* useDD)
{
	//Team nextTeamToMove = st.whitesTurn ? Team::WHITE : Team::BLACK;
	const DerivedData* dd = useDD;
	if (!useDD)
	{
		DerivedData* generated = (DerivedData*)alloca(sizeof(DerivedData));
		*generated = deriveStateData();
		dd = generated;
	}
	bool kingChecked = st.whitesTurn ? dd->whiteChecked : dd->blackChecked;
	if (dd->legalMoveList.size() == 0)
	{
		if (kingChecked) this->gameStatus = st.whitesTurn ? GameStatus::BLACK_WON_BY_CHECKMATE : GameStatus::WHITE_WON_BY_CHECKMATE;
		else this->gameStatus = GameStatus::DRAW_STALEMATE;
		return;
	}
	this->gameStatus = GameStatus::ONGOING;

	if (st.halfmoves >= 100) { this->gameStatus = GameStatus::DRAW_FIFTY_MOVE_RULE; return; };
	//TODO: insufficient material
	//don't bother counting insufficient material if we have endgame tablebases describing all of them
	/*
	* https://www.reddit.com/r/chess/comments/se89db/a_writeup_on_definitions_of_insufficient_material/
	The Lichess implementation is as follows:
	A king + any(pawn, rook, queen) is sufficient.
	A king and more than one other type of piece is sufficient (e.g. knight + bishop).
	A king and two (or more) knights is sufficient.
	King + knight against king + any(rook, bishop, knight, pawn) is sufficient.
	King + bishop against king + any(knight, pawn) is sufficient.
	King + bishop(s) is also sufficient if there's bishops on opposite colours (even king + bishop against king + bishop).
	Otherwise, it's insufficient mating material.
	This approach can give timeout wins (deem the material sufficient) even if there's no series of legal moves leading to mate (example).
	*/
	/*
	if (TB_LARGEST < 4)
	{
		bool insufficient = [&]() {
			if (st.board.queens | st.board.rooks | st.board.pawns) return false;
			if (!(st.board.bishops | st.board.knights)) return true; //king vs king

			//2+ knights are sufficient
			if (std::popcount(st.board.white & st.board.knights) > 1) return false;
			if (std::popcount(st.board.black & st.board.knights) > 1) return false;
			//knight+bishop also sufficient
			if ((st.board.white & st.board.knights) && (st.board.white & st.board.bishops)) return false;
			if ((st.board.black & st.board.knights) && (st.board.black & st.board.bishops)) return false;

			bool bishopPairB = (st.board.black & st.board.bishops & Globals::lightSquares) && (st.board.black & st.board.bishops & Globals::darkSquares);
			bool bishopPairB = (st.board.white & st.board.bishops & Globals::lightSquares) && (st.board.white & st.board.bishops & Globals::darkSquares);

			bool loneKingW = std::popcount(st.board.white) == 1;
			bool loneKingB = std::popcount(st.board.black) == 1;
			if (loneKingW)
			{
				bool lessThan2N = std::popcount(st.board.black & st.board.knights) < 2;
				bool hasBishopPair = (st.board.black & st.board.bishops & Globals::lightSquares) && (st.board.black & st.board.bishops & Globals::darkSquares);
				if (lessThan2N && !hasBishopPair) return true;
			}
			if (loneKingB)
			{
				bool lessThan2N = std::popcount(st.board.white & st.board.knights) < 2;
				bool hasBishopPair = (st.board.white & st.board.bishops & Globals::lightSquares) && (st.board.white & st.board.bishops & Globals::darkSquares);
				if (lessThan2N && !hasBishopPair) return true;
			}
			return false;
		}();
		if (insufficient)
		{
			this->gameStatus = GameStatus::DRAW_INSUFFICIENT_MATERIAL;
			return;
		}
	}*/

	if (getRepetitionCount() >= 3)
	{
		this->gameStatus = GameStatus::DRAW_THREEFOLD_REPETITION;
		return;
	}
}

void GameState::reset()
{
	*this = newGame();
}

MoveResult GameState::tryCommitMove(const Move& move)
{
	DerivedData dd = deriveStateData();
	MoveResult ret;
	ret.applied = false;
	ret.checkStatus = MoveCheckStatus::ILLEGAL_REASON_NOT_SPECIFIED;
	if (dd.legalMoveList.find(move))
	{
		ret.applied = true;
		ret.plyIndex = this->commitMove(move);
		ret.checkStatus = MoveCheckStatus::LEGAL;
	}
	return ret;
}

uint32_t GameState::makeMove(const Move& move, bool rememberPosition)
{
	assert(std::popcount(st.board.kings) == 2);
	this->stateStack.push_back(st);
	this->st.halfmoves++;
	this->st.whitesTurn = !this->st.whitesTurn;
	this->st.fullmoves += this->st.whitesTurn;

	using enum MoveType;
	bool eraseEnpassant = true;
	if (move.isCastlingMove())
	{
		CastlingSquares cs(move.type);
		st.board.movePiece(cs.kingStart.toIndex(), cs.kingEnd.toIndex());
		st.board.movePiece(cs.rookStart.toIndex(), cs.rookEnd.toIndex());
		if (move.type == MoveType::WHITE_KINGSIDE_CASTLE) {st.castlingRights.whiteKingside = false; st.castlingRights.whiteQueenside = false; }
		else if (move.type == MoveType::BLACK_KINGSIDE_CASTLE) { st.castlingRights.blackKingside = false; st.castlingRights.blackQueenside = false; }
		else if (move.type == MoveType::WHITE_QUEENSIDE_CASTLE) { st.castlingRights.whiteKingside = false; st.castlingRights.whiteQueenside = false; }
		else if (move.type == MoveType::BLACK_QUEENSIDE_CASTLE) { st.castlingRights.blackKingside = false; st.castlingRights.blackQueenside = false; }
	}
	else
	{
		uint64_t srcBit = 1ull << move.from.toIndex();
		uint64_t dstBit = 1ull << move.to.toIndex();
		//a piece was captured or pawn was moved, reset halfmove clock
		if ((dstBit & (st.board.black | st.board.white)) || (srcBit & st.board.pawns)) st.halfmoves = 0;

		if (st.board.rooks & (srcBit | dstBit)) //if rook moves or captured, remove corresponding castling rights 
		{
			if (move.from == Square(0, 0) || move.to == Square(0, 0)) st.castlingRights.blackQueenside = false;
			if (move.from == Square(7, 0) || move.to == Square(7, 0)) st.castlingRights.blackKingside = false;
			if (move.from == Square(0, 7) || move.to == Square(0, 7)) st.castlingRights.whiteQueenside = false;
			if (move.from == Square(7, 7) || move.to == Square(7, 7)) st.castlingRights.whiteKingside = false;
		}
		if (srcBit & st.board.kings & st.board.white) st.castlingRights.whiteKingside = st.castlingRights.whiteQueenside = false;
		if (srcBit & st.board.kings & st.board.black) st.castlingRights.blackKingside = st.castlingRights.blackQueenside = false;

		auto promotionTarget = move.getPromotionTarget();
		if (!promotionTarget)
		{
			if (st.board.pawns & srcBit)
			{
				int forwardForMovingPawn = move.to.y > move.from.y ? 1 : -1;
				if (abs(move.to.y - move.from.y) == 2)
				{
					st.enpassant = 1ull << Square(move.from.x, move.from.y + forwardForMovingPawn).toIndex();
					eraseEnpassant = false;
				}
				else if (st.enpassant && dstBit == st.enpassant)
				{
					Square enpassantCapturedSq = Square(move.to.x, move.to.y - forwardForMovingPawn);
					st.board.removePiece(enpassantCapturedSq.toIndex());
				}
			}
			st.board.movePiece(move.from.toIndex(), move.to.toIndex());	
		}
		else
		{
			st.board.movePiece(move.from.toIndex(), move.to.toIndex());
			st.board.pawns &= ~dstBit;

			if (*promotionTarget == PieceType::QUEEN) st.board.queens |= dstBit;
			else if (*promotionTarget == PieceType::ROOK) st.board.rooks |= dstBit;
			else if (*promotionTarget == PieceType::BISHOP) st.board.bishops |= dstBit;
			else if (*promotionTarget == PieceType::KNIGHT) st.board.knights |= dstBit;
		}
	}

	if (eraseEnpassant) st.enpassant = 0;
	//sadly, we can't put the check of game status here, since it creates infinite recursion of getting legal moves. 
	//Thus, gameStatus is made optional that will explode on unwrapping, forcing callers to update game status
	this->gameStatus = std::nullopt;
	
	//if (rememberPosition) this->seenPositions[st.board]++;
	return this->stateStack.size() - 1;
}

uint32_t GameState::commitMove(const Move& move)
{
	auto r = this->makeMove(move);
	Globals::transpositionTable.commitGameState(*this);
	return r;
}

std::string GameState::moveToAlgebraicNotation(Move move)
{
	using enum MoveType;
	using enum PieceType;
	using enum GameStatus;
	if (move.type == WHITE_KINGSIDE_CASTLE || move.type == BLACK_KINGSIDE_CASTLE) return "O-O";
	if (move.type == WHITE_QUEENSIDE_CASTLE || move.type == BLACK_QUEENSIDE_CASTLE) return "O-O-O";

	std::string s;
	Piece movingPiece = getPieceAt(move.from);
	switch (movingPiece.type)
	{
	case PAWN: break;
	case KNIGHT: s = "N"; break;
	case BISHOP: s = "B"; break;
	case ROOK: s = "R"; break;
	case QUEEN: s = "Q"; break;
	case KING: s = "K"; break;
	default: s = "(empty)"; break;
	}

	DerivedData dd = deriveStateData();
	std::map<char, int> fittingRankCounts, fittingFileCounts;
	int fittingSquaresCount = 0;

	if (movingPiece.type != PAWN)
	{
		for (auto& sq : Square::all_inBounds())
		{
			Move m = { sq,move.to,MOVE_TO_SQUARE };
			if (getPieceAt(sq).teamedType == movingPiece.teamedType && dd.legalMoveList.find(m))
			{
				std::string a = sq.toAlgebraic();
				fittingFileCounts[a[0]]++;
				fittingRankCounts[a[1]]++;
				fittingSquaresCount++;
			}
		}

		if (fittingSquaresCount > 1)
		{
			std::string a = move.from.toAlgebraic();
			for (auto& it : fittingFileCounts) if (it.first == a[0] && it.second == 1) { s.push_back(it.first); goto disambiguated; };
			for (auto& it : fittingRankCounts) if (it.first == a[1] && it.second == 1) { s.push_back(it.first); goto disambiguated; };
			s += a;
		}
	}

disambiguated:
	Piece dstPiece = getPieceAt(move.to);
	bool capture = dstPiece.type != EMPTY;
	if (capture)
	{
		if (movingPiece.type == PAWN) s.push_back(move.from.toAlgebraic()[0]); //file of the capturing pawn
		s.push_back('x');
	}

	s += move.to.toAlgebraic();
	auto promotion = move.getPromotionTarget();
	if (promotion)
	{
		switch (promotion.value())
		{
		case QUEEN: s += "=Q"; break;
		case ROOK: s += "=R"; break;
		case BISHOP: s += "=B"; break;
		case KNIGHT: s += "=N"; break;
		default: break;
		}
	}

	this->makeMove(move, false);
	dd = deriveStateData();
	this->updateStatus();
	bool check = st.whitesTurn ? dd.whiteChecked : dd.blackChecked;
	bool checkmate = *this->gameStatus == BLACK_WON_BY_CHECKMATE || *this->gameStatus == WHITE_WON_BY_CHECKMATE;
	this->rollback();
	this->gameStatus = std::nullopt;

	if (checkmate) s.push_back('#');
	else if (check) s.push_back('+');
	return s;
}

void GameState::rollback(int param)
{
	assert(this->stateStack.size() > 0);
	assert(param != 0);
	assert((param > 0 && this->stateStack.size() >= param) || (param < 0 && this->stateStack.size() > -param));
	this->gameStatus = std::nullopt;

	if (param == 0) throw BondcatException("GameState: Zero rollback attempt");
	if (param > 0) this->stateStack.resize(param);
	else this->stateStack.resize(this->stateStack.size() + param);
}

DerivedData GameState::deriveStateData(DeriveOptions opts)
{
	assert(std::popcount(st.board.kings) == 2);
	DerivedData ret;
	//ret.motionMatrix = { 0 };
	uint64_t allies = st.whitesTurn ? st.board.white : st.board.black;
	uint64_t enemies = st.whitesTurn ? st.board.black : st.board.white;
	uint64_t notEmpty = st.board.black | st.board.white;
	uint64_t empty = ~notEmpty;

	uint64_t squaresAttackedByWhite = 0, squaresAttackedByBlack = 0;
	using enum Direction;
	using enum MoveType;

	//unpacks the moves bitmask and pushes it's moves into the move list. 
	//if promotions == false (default), only pushes movements to destination squares
	//otherwise, pushes only movements to destination squares WITH promotion (all 4 possible promotions pushed)
	auto commit_moves = [&](uint64_t moves, uint64_t pieceInd, bool promotions = false) {
		while (moves)
		{
			uint64_t pathDstInd = _tzcnt_u64(moves);
			if (!promotions) ret.legalMoveList.push_back({ Square(pieceInd),Square(pathDstInd), MoveType::MOVE_TO_SQUARE });
			else
			{
				for (auto it : { MOVE_AND_PROMOTE_TO_QUEEN, MOVE_AND_PROMOTE_TO_ROOK, MOVE_AND_PROMOTE_TO_BISHOP, MOVE_AND_PROMOTE_TO_KNIGHT })
					ret.legalMoveList.push_back({ Square(pieceInd),Square(pathDstInd), it });
			}
			moves &= ~(1ull << pathDstInd);
		}
		};
	//on our board, tzcnt basically scans from from top-left to bottom right, lzcnt - from bottom-right to top-left (inverse of lzcnt)
	//Thus, one such instruction can do entire loop's worth of scanning

	uint64_t whiteKnights = st.board.white & st.board.knights;
	uint64_t blackKnights = st.board.black & st.board.knights;
	while (whiteKnights)
	{
		uint64_t ind = _tzcnt_u64(whiteKnights);
		uint64_t moves = Globals::knightMoves[ind];
		whiteKnights &= ~(1ull << ind);
		squaresAttackedByWhite |= moves;
		if (opts.makeLegalMoveList && st.whitesTurn) commit_moves(moves & ~st.board.white & ~st.board.kings, ind);
	}
	while (blackKnights)
	{
		uint64_t ind = _tzcnt_u64(blackKnights);
		uint64_t moves = Globals::knightMoves[ind];
		blackKnights &= ~(1ull << ind);
		squaresAttackedByBlack |= moves;
		if (opts.makeLegalMoveList && !st.whitesTurn) commit_moves(moves & ~st.board.black & ~st.board.kings, ind);
	}

	uint64_t whiteRookLike = st.board.white & (st.board.rooks | st.board.queens);
	uint64_t blackRookLike = st.board.black & (st.board.rooks | st.board.queens);
	while (whiteRookLike)
	{
		uint64_t ind = _tzcnt_u64(whiteRookLike);
		uint64_t paths = this->getSquaresAttackedByRookAt(ind, st.board.white);
		squaresAttackedByWhite |= paths;
		whiteRookLike &= ~(1ull << ind);
		if (opts.makeLegalMoveList && st.whitesTurn) commit_moves(paths & ~st.board.kings, ind);
	}
	while (blackRookLike)
	{
		uint64_t ind = _tzcnt_u64(blackRookLike);
		uint64_t paths = this->getSquaresAttackedByRookAt(ind, st.board.black);
		squaresAttackedByBlack |= paths;
		blackRookLike &= ~(1ull << ind);
		if (opts.makeLegalMoveList && !st.whitesTurn) commit_moves(paths & ~st.board.kings, ind);
	}

	uint64_t whiteBishopLike = st.board.white & (st.board.bishops | st.board.queens);
	uint64_t blackBishopLike = st.board.black & (st.board.bishops | st.board.queens);
	while (whiteBishopLike)
	{
		uint64_t ind = _tzcnt_u64(whiteBishopLike);
		uint64_t paths = this->getSquaresAttackedByBishopAt(ind, st.board.white);
		squaresAttackedByWhite |= paths;
		whiteBishopLike &= ~(1ull << ind);
		if (opts.makeLegalMoveList && st.whitesTurn) commit_moves(paths & ~st.board.kings, ind);
	}
	while (blackBishopLike)
	{
		uint64_t ind = _tzcnt_u64(blackBishopLike);
		uint64_t paths = this->getSquaresAttackedByBishopAt(ind, st.board.black);
		squaresAttackedByBlack |= paths;
		blackBishopLike &= ~(1ull << ind);
		if (opts.makeLegalMoveList && !st.whitesTurn) commit_moves(paths & ~st.board.kings, ind);
	}

	uint64_t whitePawns = st.board.pawns & st.board.white, blackPawns = st.board.pawns & st.board.black;
	while (whitePawns)
	{
		uint64_t ind = _tzcnt_u64(whitePawns);
		uint64_t paths = this->getSquaresAttackedByRookAt(ind, st.board.white) & Globals::whitePawnMoves[ind] & empty;
		whitePawns &= ~(1ull << ind);
		squaresAttackedByWhite |= Globals::whitePawnCaptures[ind];
		if (opts.makeLegalMoveList && st.whitesTurn)
		{
			commit_moves(paths & ~st.board.kings, ind, ind >= 8 && ind < 16); //moves+promotions
			commit_moves(Globals::whitePawnCaptures[ind] & ~st.board.kings & st.board.black, ind, ind >= 8 && ind < 16);
			commit_moves(Globals::whitePawnCaptures[ind] & st.enpassant, ind);
		}
	}
	while (blackPawns)
	{
		uint64_t ind = _tzcnt_u64(blackPawns);
		uint64_t paths = this->getSquaresAttackedByRookAt(ind, st.board.black) & Globals::blackPawnMoves[ind] & empty;
		blackPawns &= ~(1ull << ind);
		squaresAttackedByBlack |= Globals::blackPawnCaptures[ind];
		if (opts.makeLegalMoveList && !st.whitesTurn)
		{
			commit_moves(paths & ~st.board.kings, ind, ind >= 48 && ind < 56); //moves+promotions
			commit_moves(Globals::blackPawnCaptures[ind] & ~st.board.kings & st.board.white, ind, ind >= 48 && ind < 56);
			commit_moves(Globals::blackPawnCaptures[ind] & st.enpassant, ind);
		}
	}
	
	int kingIndex = _tzcnt_u64(allies & st.board.kings);
	ret.whiteKingIndex = _tzcnt_u64(st.board.kings & st.board.white);
	ret.blackKingIndex = _tzcnt_u64(st.board.kings & st.board.black);
	{
		uint64_t wkingMoves = Globals::kingMoves[ret.whiteKingIndex] & ~st.board.white;
		uint64_t bkingMoves = Globals::kingMoves[ret.blackKingIndex] & ~st.board.black;
		squaresAttackedByWhite |= wkingMoves;
		squaresAttackedByBlack |= bkingMoves;
		if (opts.makeLegalMoveList) commit_moves((st.whitesTurn ? wkingMoves : bkingMoves) & ~st.board.kings, st.whitesTurn ? ret.whiteKingIndex : ret.blackKingIndex);
	}
	
	uint64_t squaresAttackedByEnemy = st.whitesTurn ? squaresAttackedByBlack : squaresAttackedByWhite;
	
	//ret.motionMatrix[kingIndex] &= ~squaresAttackedByEnemy;
	ret.squaresAttackedByBlack = squaresAttackedByBlack;
	ret.squaresAttackedByWhite = squaresAttackedByWhite;

	ret.whiteChecked = st.board.kings & st.board.white & squaresAttackedByBlack;
	ret.blackChecked = st.board.kings & st.board.black & squaresAttackedByWhite;

	if (opts.makeLegalMoveList)
	{
		if (st.whitesTurn)
		{
			if (st.castlingRights.whiteKingside)
			{
				uint64_t emptyCheck = (1ull << 61) | (1ull << 62);
				uint64_t checkCheck = (1ull << 60) | (1ull << 61) | (1ull << 62);
				if (!(notEmpty & emptyCheck) && !(squaresAttackedByEnemy & checkCheck)) ret.legalMoveList.push_back(Move({}, {}, MoveType::WHITE_KINGSIDE_CASTLE));
			}
			if (st.castlingRights.whiteQueenside)
			{
				uint64_t emptyCheck = (1ull << 57) | (1ull << 58) | (1ull << 59);
				uint64_t checkCheck = (1ull << 58) | (1ull << 59) | (1ull << 60);
				if (!(notEmpty & emptyCheck) && !(squaresAttackedByEnemy & checkCheck)) ret.legalMoveList.push_back(Move({}, {}, MoveType::WHITE_QUEENSIDE_CASTLE));
			}
		}
		else
		{
			if (st.castlingRights.blackKingside)
			{
				uint64_t emptyCheck = (1ull << 5) | (1ull << 6);
				uint64_t checkCheck = (1ull << 4) | (1ull << 5) | (1ull << 6);
				if (!(notEmpty & emptyCheck) && !(squaresAttackedByEnemy & checkCheck)) ret.legalMoveList.push_back(Move({}, {}, MoveType::BLACK_KINGSIDE_CASTLE));
			}
			if (st.castlingRights.blackQueenside)
			{
				uint64_t emptyCheck = (1ull << 1) | (1ull << 2) | (1ull << 3);
				uint64_t checkCheck = (1ull << 2) | (1ull << 3) | (1ull << 4);
				if (!(notEmpty & emptyCheck) && !(squaresAttackedByEnemy & checkCheck)) ret.legalMoveList.push_back(Move({}, {}, MoveType::BLACK_QUEENSIDE_CASTLE));
			}
		}

		//now all pseudo legal moves are in the list, the list needs to be filtered to remove moves that put/leave the moving team's king in check
		//final filter: disallow moves that put or leave our king in check
		DeriveOptions opts2;
		opts2.makeLegalMoveList = false;
		opts2.skipPinChecks = true;
		bool savedWhitesTurn = st.whitesTurn;
		for (int i = 0; i < ret.legalMoveList.size(); ++i)
		{
			this->makeMove(ret.legalMoveList[i], false);
			uint64_t kingIndex = _tzcnt_u64(st.board.kings & (savedWhitesTurn ? st.board.white : st.board.black));
			if (this->isSquareAttacked(kingIndex, savedWhitesTurn))
			{
				ret.legalMoveList[i--] = ret.legalMoveList.back();
				ret.legalMoveList.pop_back();
			}
			this->rollback();
		}
	}

	//TODO: maybe can put game status update here too?
	//TODO: add attackers and defender matrices and check king check avoidance with them instead of emulating move?
	return ret;
}

GameState GameState::fromFEN(const std::string& s)
{
	GameState ret;
	FEN_Codec codec(s);
	ret.st.whitesTurn = codec.whitesTurn;
	ret.st.castlingRights = codec.castlingRights;
	ret.st.halfmoves = codec.halfmoves;
	ret.st.fullmoves = codec.fullmoves;
	ret.st.enpassant = codec.enpassant ? (1ull << codec.enpassant->toIndex()) : 0;

	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		switch (codec.board[i].teamedType)
		{
		case TeamedPieceType::WHITE_KING: ret.st.board.white |= bit; ret.st.board.kings |= bit; break;
		case TeamedPieceType::WHITE_QUEEN: ret.st.board.white |= bit; ret.st.board.queens |= bit; break;
		case TeamedPieceType::WHITE_ROOK: ret.st.board.white |= bit; ret.st.board.rooks |= bit; break;
		case TeamedPieceType::WHITE_BISHOP: ret.st.board.white |= bit; ret.st.board.bishops |= bit; break;
		case TeamedPieceType::WHITE_KNIGHT: ret.st.board.white |= bit; ret.st.board.knights |= bit; break;
		case TeamedPieceType::WHITE_PAWN: ret.st.board.white |= bit; ret.st.board.pawns |= bit; break;
		case TeamedPieceType::BLACK_KING: ret.st.board.black |= bit; ret.st.board.kings |= bit; break;
		case TeamedPieceType::BLACK_QUEEN: ret.st.board.black |= bit; ret.st.board.queens |= bit; break;
		case TeamedPieceType::BLACK_ROOK: ret.st.board.black |= bit; ret.st.board.rooks |= bit; break;
		case TeamedPieceType::BLACK_BISHOP: ret.st.board.black |= bit; ret.st.board.bishops |= bit; break;
		case TeamedPieceType::BLACK_KNIGHT: ret.st.board.black |= bit; ret.st.board.knights |= bit; break;
		case TeamedPieceType::BLACK_PAWN: ret.st.board.black |= bit; ret.st.board.pawns |= bit; break;
		case TeamedPieceType::EMPTY: break;
		default: throw BondcatException((std::stringstream() << "Unknown teamed piece type: " << int(codec.board[i].teamedType) << " at index " << i).str());
		}
	}
	ret.updateStatus();
	return ret;
}

std::string GameState::toFEN()
{
	FEN_Codec codec;
	codec.whitesTurn = st.whitesTurn;
	codec.castlingRights = st.castlingRights;
	codec.halfmoves = st.halfmoves;
	codec.fullmoves = st.fullmoves;
	if (st.enpassant) codec.enpassant = Square(_tzcnt_u64(st.enpassant));
	
	using enum TeamedPieceType;
	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		Piece& dst = codec.board[i];
		if (bit & st.board.white)
		{
			if (bit & st.board.kings) dst = WHITE_KING;
			if (bit & st.board.queens) dst = WHITE_QUEEN;
			if (bit & st.board.rooks) dst = WHITE_ROOK;
			if (bit & st.board.bishops) dst = WHITE_BISHOP;
			if (bit & st.board.knights) dst = WHITE_KNIGHT;
			if (bit & st.board.pawns) dst = WHITE_PAWN;
		}
		if (bit & st.board.black)
		{
			if (bit & st.board.kings) dst = BLACK_KING;
			if (bit & st.board.queens) dst = BLACK_QUEEN;
			if (bit & st.board.rooks) dst = BLACK_ROOK;
			if (bit & st.board.bishops) dst = BLACK_BISHOP;
			if (bit & st.board.knights) dst = BLACK_KNIGHT;
			if (bit & st.board.pawns) dst = BLACK_PAWN;
		}
	}
	return codec.toFEN();
}

CastlingSquares::CastlingSquares(MoveType type)
{
	assert(Move({}, {}, type).isCastlingMove());
	switch (type)
	{
	case MoveType::WHITE_KINGSIDE_CASTLE: 
		kingStart = { 4, 7 }; kingEnd = { 6,7 }; rookStart = { 7,7 }; rookEnd = { 5,7 }; break;
	case MoveType::BLACK_KINGSIDE_CASTLE:
		kingStart = { 4, 0 }; kingEnd = { 6,0 }; rookStart = { 7,0 }; rookEnd = { 5,0 }; break;
	case MoveType::WHITE_QUEENSIDE_CASTLE:
		kingStart = { 4,7 }; kingEnd = { 2, 7 }; rookStart = { 0, 7 }; rookEnd = { 3,7 }; break;
	case MoveType::BLACK_QUEENSIDE_CASTLE:
		kingStart = { 4,0 }; kingEnd = { 2, 0 }; rookStart = { 0, 0 }; rookEnd = { 3,0 }; break;
	default:
		break;
	}
}

#pragma warning(pop) //restore too much stack usage warn