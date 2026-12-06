#include "Search.h"
#include "UCI_Codec.h"
#include "globals.h"
#include "GameState.h"
#include <bit>
#include <tbprobe.h>
#include <algorithm>
#include <iostream>

constexpr std::array<float, 64> knightMult = {
	0.3, 0.4, 0.5, 0.6, 0.6, 0.5, 0.4, 0.3,
	0.5, 0.6, 0.6, 0.7, 0.7, 0.6, 0.5, 0.4,
	0.6, 0.7, 0.75, 0.75, 0.75, 0.7, 0.65, 0.5,
	0.6, 0.7, 0.9, 0.9, 0.9, 0.9, 0.8, 0.7,
	0.6, 0.7, 0.9, 0.9, 0.9, 0.9, 0.8, 0.7,
	0.6, 0.7, 0.75, 0.75, 0.75, 0.7, 0.65, 0.5,
	0.5, 0.6, 0.6, 0.7, 0.7, 0.6, 0.5, 0.4,
};
constexpr std::array<float, 64> bishopMult = {
	1, 1, 1, 1, 1, 1, 1, 1,
	0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95,
	0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9,
	0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85,
	0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85,
	0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9,
	0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95,
	1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<float, 64> pawnMultWhite = {
	1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, //8
	1.4, 1.4, 1.4, 1.4, 1.4, 1.4, 1.4, 1.4, //7
	1.3, 1.3, 1.3, 1.35, 1.35, 1.32, 1.31, 1.3, //6
	1.2, 1.2, 1.2, 1.25, 1.25, 1.22, 1.21, 1.2, //5
	1.1, 1.1, 1.1, 1.15, 1.15, 1.12, 1.11, 1.1, //4
	1.0, 1.0, 1.03, 1.05, 1.05, 1.03, 1.0, 1.0, //3
	1, 1, 1, 1, 1, 1, 1, 1, //2 
	1, 1, 1, 1, 1, 1, 1, 1, //1
};

const std::array<float, 64> pawnMultBlack = []()
	{
		std::array<float, 64> ret = { 1 };
		for (auto sq : Square::all_inBounds())
		{
			Square mirror(sq.x, 7 - sq.y);
			ret[mirror.toIndex()] = pawnMultWhite[sq.toIndex()];
		}
		return ret;
	}();

std::string SearchReturn::toUCI(bool showBestMove) const
{
	UCI_Codec c;
	UCI_InfoLine line;

	line.depth = depth;
	line.nps = nodesPerSecond;
	line.nodes = nodesSearched;
	if (mateIn) line.mate = *mateIn;
	else line.cp = evaluation * 100;
	line.time = uint64_t(searchSeconds * 1000);
	Globals::transpositionTable.appendStatsToUCI(c, &line);
	Globals::transpositionTable.resetStats();

	if (showBestMove) c.bestmove = bestMove;
	c.infoLines.push_back(line);
	return c.toString();
}

SearchReturn Search::findBestMove(const SearchParams& inpParams)
{
	nodesSearched = 0;
	shouldTerminate = false;
	this->params = inpParams;
	if (!params.maxDepth && !params.timeDeadline && !params.nodeBudget) //safeguard to prevent infinite search
	{
		std::cerr << "Search termination conditions are not specified, falling back to 10 sec time budget.\n";
		params.timeDeadline = SDL_GetTicksNS() + 10e9; //10 sec time budget
	}
	assert(params.maxDepth >= 1);
	SearchReturn ret;
	uint64_t searchStartNs = SDL_GetTicksNS();
	bool shouldReturn = false;

	bool endgameTablebaseHit = probeEndgameTablebases(ret);
	if (!endgameTablebaseHit)
	{
		int i = 0;
		while (true)
		{
			++i;
			if (i >= 200) break; //non-sensical search anyway. TODO: refactor all of this garbage
			//Yes, maxDepth shouldn't be decremented, since we didn't perform any search in findBestMove yet. 
			//This function only checks endgame tables, sets up initial search and manages the feedback to UCI/GUI
			SearchReturn search = findBestMoveInner(1, i, -INFINITY, INFINITY);

			uint64_t searchEndNs = SDL_GetTicksNS();
			ret.nodesSearched = nodesSearched;
			ret.searchSeconds = (searchEndNs - searchStartNs) / 1e9;
			ret.nodesPerSecond = ret.nodesSearched / ret.searchSeconds;
			ret.endgameTablebaseHit = endgameTablebaseHit;
			if (!search.interrupted && !shouldTerminate)
			{
				ret.depth = i;
				ret.bestMove = search.bestMove;
				ret.evaluation = search.evaluation;
				if (abs(ret.evaluation) >= 1000)
				{
					int matePlies = 10000 - abs(ret.evaluation);
					int mateMoves = (matePlies + 1) / 2;
					ret.mateIn = ret.evaluation > 0 ? mateMoves : -mateMoves;
				}
			}			

			if (params.maxDepth && i >= params.maxDepth) break;
			/*if (params.timeDeadline)
			{
				uint64_t currTicks = SDL_GetTicksNS();
				if (currTicks >= params.timeDeadline) break;
			}
			if (params.nodeBudget && nodesSearched >= params.nodeBudget) break;*/
			if (shouldTerminate) break;
			if (!search.interrupted) std::cout << ret.toUCI(false) << "\n";
			else break; //deadlines broken, abort
		}
	}

	

	return ret;
}

float Search::evalForWhite(const DerivedData& dd)
{
	float whiteScore =
		std::popcount(gs.st.board.white & gs.st.board.queens) * 9 +
		std::popcount(gs.st.board.white & gs.st.board.rooks) * 5 +
		std::popcount(gs.st.board.white & gs.st.board.bishops) * 3.1 +
		std::popcount(gs.st.board.white & gs.st.board.knights) * 3;
	float blackScore =
		std::popcount(gs.st.board.black & gs.st.board.queens) * 9 +
		std::popcount(gs.st.board.black & gs.st.board.rooks) * 5 +
		std::popcount(gs.st.board.black & gs.st.board.bishops) * 3.1 +
		std::popcount(gs.st.board.black & gs.st.board.knights) * 3;

	uint64_t whitePawns = gs.st.board.white & gs.st.board.pawns;
	uint64_t blackPawns = gs.st.board.black & gs.st.board.pawns;
	while (whitePawns)
	{
		uint64_t ind = _tzcnt_u64(whitePawns);
		whitePawns &= ~(1ull << ind);
		whiteScore += pawnMultWhite[ind];
	}
	while (blackPawns)
	{
		uint64_t ind = _tzcnt_u64(blackPawns);
		blackPawns &= ~(1ull << ind);
		blackScore += pawnMultBlack[ind];
	}

	bool whiteBishopPair = (gs.st.board.white & gs.st.board.bishops & Globals::lightSquares) && (gs.st.board.white & gs.st.board.bishops & Globals::darkSquares);
	bool blackBishopPair = (gs.st.board.black & gs.st.board.bishops & Globals::lightSquares) && (gs.st.board.black & gs.st.board.bishops & Globals::darkSquares);
	whiteScore += 0.15 * whiteBishopPair;
	blackScore += 0.15 * blackBishopPair;
	float mobilityBonus = dd.legalMoveList.size() * 0.02;

	if (gs.st.whitesTurn) whiteScore += mobilityBonus;
	else blackScore += mobilityBonus;

	return whiteScore - blackScore;
}


SearchReturn Search::findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta)
{
	SearchReturn ret;
	nodesSearched++;

	uint64_t stateHash = gs.hash();
	TranspositionTableEntry* ttHit = nullptr;
	if (remainingDepth > 0)
	{
		ttHit = Globals::transpositionTable.get(stateHash);
		if (ttHit)
		{
			if (ttHit->depth >= remainingDepth)
			{
				switch (ttHit->bound)
				{
				case TTBound::EXACT:
					ret.bestMove = ttHit->bestMove.value();
					ret.evaluation = ttHit->evalForSideToMove;
					return ret;

				case TTBound::LOWER:
					alpha = std::max(alpha, ttHit->evalForSideToMove);
					break;

				case TTBound::UPPER:
					beta = std::min(beta, ttHit->evalForSideToMove);
					break;
				}

				if (alpha >= beta)
				{
					ret.bestMove = ttHit->bestMove.value();
					ret.evaluation = ttHit->evalForSideToMove;
					return ret;
				}
			}
		}
	}

	if (shouldTerminate)
	{
		ret.interrupted = true;
		return ret;
	}
	shouldTerminate |= (params.nodeBudget && nodesSearched >= params.nodeBudget) || (params.timeDeadline && SDL_GetTicksNS() >= params.timeDeadline);

	std::optional<float> terminalNodeEvalFromWhitesPerspective; //this will be used for game-ended and search out of depth nodes
	DerivedData dd = gs.deriveStateData();
	gs.updateStatus(&dd);

	bool addToTT = true;
	TTBound ttBoundType = TTBound::EXACT;
	//First, see if we're already done before any search
	if (*gs.gameStatus != GameStatus::ONGOING)
	{
		//if (remainingDepth > 0) __debugbreak();
		float mateScore = 10000 - currentDepth; //TODO: can change it to fullmove clock?
		switch (*gs.gameStatus)
		{
		case GameStatus::WHITE_WON_BY_CHECKMATE:
			terminalNodeEvalFromWhitesPerspective = mateScore; break;
		case GameStatus::BLACK_WON_BY_CHECKMATE:
			terminalNodeEvalFromWhitesPerspective = -mateScore; break;
		case GameStatus::DRAW_STALEMATE:
		case GameStatus::DRAW_THREEFOLD_REPETITION:
		case GameStatus::DRAW_FIFTY_MOVE_RULE:
		case GameStatus::DRAW_INSUFFICIENT_MATERIAL:
			terminalNodeEvalFromWhitesPerspective = 0.f; break;
		default: break;
		}
	}
	else if (remainingDepth > 0) //else if there's depth remaining, search recursively
	{
		const float originalAlpha = alpha, originalBeta = beta;
		ret.evaluation = -INFINITY;

		if (ttHit)
		{
			const auto& entry = *ttHit;
			if (entry.depth >= remainingDepth)
			{
				switch (entry.bound)
				{
				case TTBound::EXACT:
					ret.evaluation = entry.evalForSideToMove;
					ret.bestMove = *entry.bestMove;
					return ret;
				case TTBound::LOWER:
					alpha = std::max(alpha, entry.evalForSideToMove);
					break;
				case TTBound::UPPER:
					beta = std::min(beta, entry.evalForSideToMove);
					break;
				}

				if (alpha >= beta)
				{
					ret.evaluation = entry.evalForSideToMove;
					ret.bestMove = entry.bestMove.value();
					return ret;
				}
			}
		}

		PreallocatedArray<std::pair<Move, float>, 280> sortedByImmediateEvaluation;
		for (auto& move : dd.legalMoveList)
		{
			gs.makeMove(move);
			float eval = evalForWhite(dd);
			gs.rollbackMove();
			if (!gs.st.whitesTurn) eval = -eval;
			sortedByImmediateEvaluation.push_back(std::make_pair(move, eval)); //TODO: game end states
		}
		std::sort(sortedByImmediateEvaluation.begin(), sortedByImmediateEvaluation.end(), [&](const std::pair<Move, float>& a, const std::pair<Move, float>& b) {
			float eval1 = a.second;
			float eval2 = b.second;
			if (ttHit)
			{
				if (a.first == ttHit->bestMove.value()) eval1 += 20000; //HACK: to force transposition table move to be considered first without breaking comparator assumptions
				if (b.first == ttHit->bestMove.value()) eval2 += 20000;
			}
			return eval1 > eval2;
			});

		for (auto& pair : sortedByImmediateEvaluation)
		{
			auto move = pair.first;
			//if (move.from == Square("f3") && move.to == Square("g2")) __debugbreak();
			gs.makeMove(move);

			const float childAlpha = -beta;
			const float childBeta = -alpha;
			SearchReturn subsearch = findBestMoveInner(currentDepth + 1, remainingDepth - 1, childAlpha, childBeta);

			ret.nodesSearched += subsearch.nodesSearched;
			//in main search (not game-ended), the algorithm immediately returns current player's advantage, so no need to change it
			if (-subsearch.evaluation > ret.evaluation)
			{
				ret.bestMove = move;
				ret.evaluation = -subsearch.evaluation;
			}
			alpha = std::max(-subsearch.evaluation, alpha);

			gs.rollbackMove();
			if (alpha >= beta) break;
		}

		if (remainingDepth < 1) addToTT = false;
		else
		{
			if (ret.evaluation <= originalAlpha) ttBoundType = TTBound::UPPER;
			else if (ret.evaluation >= originalBeta) ttBoundType = TTBound::LOWER;
			else ttBoundType = TTBound::EXACT;
		}
	}
	else //out of depth AND not game-ended, evaluate position
	{
		//negative for black advantage, positive for white advantage. Negamax expects it to be positive for current side advantaged, so it'll be adjusted later
		terminalNodeEvalFromWhitesPerspective = evalForWhite(dd);
	}

	//override whatever lies in ret.evaluation if we have override for that (terminal nodes)
	if (terminalNodeEvalFromWhitesPerspective) ret.evaluation = gs.st.whitesTurn ? *terminalNodeEvalFromWhitesPerspective : -*terminalNodeEvalFromWhitesPerspective;
	if (addToTT && remainingDepth >= 1)
	{
		TranspositionTableEntry entry;
		entry.hash = stateHash;
		entry.depth = remainingDepth;
		entry.evalForSideToMove = ret.evaluation;
		entry.bestMove = ret.bestMove;
		entry.pawnCount = std::popcount(gs.st.board.pawns);
		entry.pieceCount = std::popcount(gs.st.board.white | gs.st.board.black);
		entry.castlingRights = gs.st.castlingRights.toUint();
		entry.bound = ttBoundType;
		Globals::transpositionTable.tryInsert(entry);
	}
	return ret;
}

bool Search::probeEndgameTablebases(SearchReturn& out)
{
	//The root node sets up the search start time and checks for tablebase hits, if any.
		//DO NOT pass gs.st.board stuff here without change, since Fathom uses different convention!!!!
		//Ours: a8=0, h8=7, ..., a1=56,h1=63
		//Fathom: a1=0 (!), h1 = 7, a8 = 56, h8 = 63
	if (!gs.st.castlingRights.nonePresent() || std::popcount(gs.st.board.black | gs.st.board.white) > TB_LARGEST) return false;
	uint64_t whitePieces = 0, blackPieces = 0, kings = 0, queens = 0, rooks = 0, bishops = 0, knights = 0, pawns = 0;
	int i = 0;
	for (char rank = '1'; rank <= '8'; ++rank)
	{
		for (char file = 'a'; file <= 'h'; ++file, ++i)
		{
			std::string s;
			s.push_back(file);
			s.push_back(rank);
			Piece p = gs.getPieceAt(Square(s));

			if (p.type == PieceType::EMPTY) continue;
			bool black = (p.team == Team::BLACK);
			bool white = (p.team == Team::WHITE);

			uint64_t pieceMask = 1ull << i;
			switch (p.type)
			{
			case PieceType::KING: kings |= pieceMask; break;
			case PieceType::QUEEN: queens |= pieceMask; break;
			case PieceType::ROOK: rooks |= pieceMask; break;
			case PieceType::BISHOP: bishops |= pieceMask; break;
			case PieceType::KNIGHT: knights |= pieceMask; break;
			case PieceType::PAWN: pawns |= pieceMask; break;
			default:
				break;
			}
			if (black) blackPieces |= pieceMask;
			if (white) whitePieces |= pieceMask;
		}
	}

	unsigned int tb_ret;
	{
		int enpassantIndex = 0;
		if (gs.st.enpassant) enpassantIndex = Square(_tzcnt_u64(gs.st.enpassant)).toFathomIndex();
		std::lock_guard lck(Globals::tablebase_mutex);
		tb_ret = tb_probe_root(whitePieces, blackPieces, kings, queens, rooks, bishops, knights, pawns, gs.st.halfmoves, false, enpassantIndex, gs.st.whitesTurn, nullptr);
	}

	if (tb_ret == TB_RESULT_FAILED) return false;
	if (tb_ret == TB_RESULT_CHECKMATE)
	{
		out.evaluation = gs.st.whitesTurn ? 10000 : -10000;
		return true;
	}
	else if (tb_ret == TB_RESULT_STALEMATE)
	{
		out.evaluation = 0;
		return true;
	}
	else out.evaluation = TB_GET_WDL(tb_ret);
	//TB_GET_FROM, TB_GET_TO, TB_GET_PROMOTES, TB_GET_EP
	int sqFrom = TB_GET_FROM(tb_ret);
	int sqTo = TB_GET_TO(tb_ret);


	Square from(sqFrom % 8, 7 - sqFrom / 8);
	Square to(sqTo % 8, 7 - sqTo / 8);
	out.bestMove.from = from;
	out.bestMove.to = to;
	out.bestMove.type = MoveType::MOVE_TO_SQUARE;
	if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_QUEEN) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_QUEEN;
	if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_ROOK) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_ROOK;
	if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_BISHOP) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_BISHOP;
	if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_KNIGHT) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_KNIGHT;
	return true;
}

Search::Search(GameState& gameState) : gs(gameState)
{
}
