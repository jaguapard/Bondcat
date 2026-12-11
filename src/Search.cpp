#include "Search.h"
#include "UCI_Codec.h"
#include "globals.h"
#include "GameState.h"
#include <bit>
#include <tbprobe.h>
#include <algorithm>
#include <iostream>
#include "BondcatException.h"
#include "UCI_Printer.h"

struct SearchInterruptedException
{
};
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

SearchReturn Search::findBestMove(const SearchParams& inpParams)
{
	nodesSearched = 0;
	tbHits = 0;
	firstChildFlagTaken = false;
	this->params = inpParams;
	UCI_Printer::clear();

	if (!params.maxDepth && !params.softDeadline && !params.hardDeadline && !params.nodeBudget) //safeguard to prevent infinite search
	{
		std::cerr << "Search termination conditions are not specified, falling back to soft 10, hard 30 sec time budget.\n";
		params.softDeadline = SDL_GetTicksNS() + 10e9;
		params.hardDeadline = SDL_GetTicksNS() + 20e9;
	}

	if (params.hardDeadline && params.softDeadline && params.softDeadline >= params.hardDeadline) throw BondcatException("Search: soft deadline should be earlier than hard deadline");

	SearchReturn ret;
	uint64_t searchStartNs = SDL_GetTicksNS();

	SearchReturnChild childRet;
	std::vector<double> timeHistory;
	std::vector<uint64_t> nodeHistory;

	//int infoLinesPrinted = 0;
	auto push_to_uci = [&](const std::optional<SearchReturnChild>& finishedSearch, int depth) {
		uint64_t searchEndNs = SDL_GetTicksNS();

		UCI_InfoLine uciInfoLine;
		Globals::transpositionTable.appendStatsToUCI(ret.uci, &uciInfoLine);
		Globals::transpositionTable.resetStats();
		double searchSeconds = (searchEndNs - searchStartNs) / 1e9;
		uciInfoLine.nodes = nodesSearched;
		uciInfoLine.time = searchSeconds * 1000;
		uciInfoLine.nps = nodesSearched / searchSeconds;
		uciInfoLine.tbhits = tbHits;
		timeHistory.push_back(searchSeconds);
		nodeHistory.push_back(nodesSearched);
		if (finishedSearch)
		{
			//ret.endgameTablebaseHit = endgameTablebaseHit;
			uciInfoLine.depth = depth;
			uciInfoLine.mate = finishedSearch->eval.getMateTurns(gs.st.whitesTurn);
			if (!uciInfoLine.mate) uciInfoLine.cp = finishedSearch->eval.valueFor(gs.st.whitesTurn) * 100;

			for (const auto& it : finishedSearch->pv.getMoves()) uciInfoLine.pv.push_back(it);
			ret.uci.bestmove = finishedSearch->bestMove;
		}

		ret.uci.infoLines.emplace_back(uciInfoLine);
		auto mv = ret.uci.bestmove;
		auto ponder = ret.uci.ponder;
		ret.uci.bestmove = ret.uci.ponder = std::nullopt; //avoid printing these mid-search to not break UCI

		std::cout << UCI_Printer::serializeWithLineDedup(ret.uci) << "\n";
		ret.uci.bestmove = mv;
		ret.uci.ponder = ponder;
		};

	int preSearchPly = gs.getRollbackIndex();
	if (probeEndgameTablebases(childRet, true, 0))
	{
		//assert(childRet.bestMove.has_value()); //successfull root lookup should always return a move
		++tbHits;
		push_to_uci(childRet, 1);
	}
	else
	{
		for (int i = 1; i < 256; ++i)
		{
			if (params.softDeadline && i > 1 && SDL_GetTicksNS() >= params.softDeadline) break;
			//Yes, maxDepth shouldn't be decremented, since we didn't perform any search in findBestMove yet. 
			//This function only checks endgame tables, sets up initial search and manages the feedback to UCI/GUI
			std::optional<SearchReturnChild> finishedSearch;
			try
			{
				finishedSearch = findBestMoveInner(1, i, -INFINITY, INFINITY);
				childRet = finishedSearch.value();
			}
			//diallow interruption exception to propagate further. finishedSearch is nullopt here, so that can be used to see if we can use the result
			catch (const SearchInterruptedException&)
			{
			}

			push_to_uci(finishedSearch, i);
			if (params.softDeadline && timeHistory.size() >= 2)
			{
				double timeDeltaSec = timeHistory.back() - timeHistory[timeHistory.size() - 2];
				uint64_t nodeDelta = nodeHistory.back() - nodeHistory[nodeHistory.size() - 2];
				double lastMult = timeHistory.back() / timeHistory[timeHistory.size() - 2];
				lastMult = std::clamp<double>(lastMult, 2, 11);

				if (timeDeltaSec < 0.1) lastMult = double(nodeHistory.back()) / double(nodeHistory[nodeHistory.size() - 2]);
				double expectedNextSearchFinishTime = timeDeltaSec * lastMult;

				UCI_InfoLine expectLine;
				expectLine.string = (std::stringstream() << "Expected next iteration finish time: " << expectedNextSearchFinishTime << " sec").str();
				ret.uci.infoLines.push_back(expectLine);
				if (searchStartNs + expectedNextSearchFinishTime * 1e9 > params.softDeadline) break;
			}
			
			if (!finishedSearch) break;
			if (params.maxDepth && i >= params.maxDepth) break;
		}
	}
	this->gs.rollback(preSearchPly); //ensure proper game state, since exception may be thrown out of inner searches

	return ret;
}

Evaluation Search::evaluateCurrentPosition(const DerivedData& dd)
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

	return Evaluation(whiteScore - blackScore, true);
}


Search::SearchReturnChild Search::findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta)
{
	//depth 1 search always ignores limitations to not break everything upstream (since search must return a best move, any only valid finished searches can be used)
	if (currentDepth != 1 && nodesSearched % 1024 == 0)
	{
		if ((params.nodeBudget && nodesSearched >= params.nodeBudget) || (params.hardDeadline && SDL_GetTicksNS() >= params.hardDeadline)) throw SearchInterruptedException();
	}
	SearchReturnChild ret;
	nodesSearched++;

	if (probeEndgameTablebases(ret, false, currentDepth))
	{
		++tbHits;
		return ret;
	}
	
	bool iamFirst = !firstChildFlagTaken;
	if (iamFirst) firstChildFlagTaken = true;
	bool searchTeam = gs.st.whitesTurn;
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
					ret.eval = ttHit->eval;
					return ret;

				case TTBound::LOWER:
					alpha = std::max(alpha, ttHit->eval.valueFor(searchTeam));
					break;

				case TTBound::UPPER:
					beta = std::min(beta, ttHit->eval.valueFor(searchTeam));
					break;
				}

				if (alpha >= beta)
				{
					ret.bestMove = ttHit->bestMove.value();
					ret.eval = ttHit->eval;
					return ret;
				}
			}
		}
	}

	std::optional<Evaluation> terminalNodeEval; //this will be used for game-ended and search out of depth nodes
	DerivedData dd = gs.deriveStateData();
	gs.updateStatus(&dd);

	bool addToTT = true;
	TTBound ttBoundType = TTBound::EXACT;
	//First, see if we're already done before any search
	if (*gs.gameStatus != GameStatus::ONGOING)
	{
		switch (*gs.gameStatus)
		{
		case GameStatus::WHITE_WON_BY_CHECKMATE:
			terminalNodeEval = Evaluation::fromMatePlies(currentDepth, true); break;
		case GameStatus::BLACK_WON_BY_CHECKMATE:
			terminalNodeEval = Evaluation::fromMatePlies(currentDepth, false); break;
		case GameStatus::DRAW_STALEMATE:
		case GameStatus::DRAW_THREEFOLD_REPETITION:
		case GameStatus::DRAW_FIFTY_MOVE_RULE:
		case GameStatus::DRAW_INSUFFICIENT_MATERIAL:
			terminalNodeEval = Evaluation(0, true); break;
		default: break;
		}
	}
	else if (remainingDepth > 0) //else if there's depth remaining, search recursively
	{
		const float originalAlpha = alpha, originalBeta = beta;
		ret.eval = Evaluation(-INFINITY, searchTeam);

		if (ttHit)
		{
			const auto& entry = *ttHit;
			if (entry.depth >= remainingDepth)
			{
				switch (entry.bound)
				{
				case TTBound::EXACT:
					ret.eval = entry.eval;
					ret.bestMove = *entry.bestMove;
					return ret;
				case TTBound::LOWER:
					alpha = std::max(alpha, entry.eval.valueFor(searchTeam));
					break;
				case TTBound::UPPER:
					beta = std::min(beta, entry.eval.valueFor(searchTeam));
					break;
				}

				if (alpha >= beta)
				{
					ret.eval = entry.eval;
					ret.bestMove = entry.bestMove.value();
					return ret;
				}
			}
		}

		
		PreallocatedArray<std::pair<Move, float>, 280> orderedMoves, mvvLva, sortedByImmediateEval;
		uint64_t notEmpty = gs.st.board.white | gs.st.board.black;
		for (auto& it : dd.legalMoveList)
		{
			uint64_t dstBit = 1ull << it.to.toIndex();
			Piece attacker = gs.getPieceAt(it.from);
			bool enpassant = gs.st.enpassant == dstBit && attacker.type == PieceType::PAWN;
			bool isCapture = (notEmpty & (1ull << it.to.toIndex())) || enpassant;
			if (it.isMotionMove() && isCapture)
			{
				Piece victim = gs.getPieceAt(it.to);
				float exchangeValue = 0;
				switch (attacker.type)
				{
				case PieceType::PAWN: exchangeValue = -1; break;
				case PieceType::KNIGHT: exchangeValue = -3; break;
				case PieceType::BISHOP: exchangeValue = -3.1; break;
				case PieceType::ROOK: exchangeValue = -5; break;
				case PieceType::QUEEN: exchangeValue = -9; break;
				default: break;
				}
				if (enpassant) exchangeValue += 10;
				else
				{
					switch (victim.type)
					{
					case PieceType::PAWN: exchangeValue += 10; break;
					case PieceType::KNIGHT: exchangeValue += 30; break;
					case PieceType::BISHOP: exchangeValue += 31; break;
					case PieceType::ROOK: exchangeValue += 50; break;
					case PieceType::QUEEN: exchangeValue += 90; break;
					default: break;
					}
				}
				mvvLva.push_back({ it, exchangeValue });
			}
			else
			{
				gs.makeMove(it);
				float eval = evaluateCurrentPosition(dd).valueFor(searchTeam);
				gs.rollback();
				sortedByImmediateEval.push_back(std::make_pair(it, eval)); //TODO: game end states
			}
		}

		auto sort_pred = [&](const auto& a, const auto& b) { return a.second > b.second; };
		std::sort(mvvLva.begin(), mvvLva.end(), sort_pred);
		std::sort(sortedByImmediateEval.begin(), sortedByImmediateEval.end(), sort_pred);
		
		if (ttHit && ttHit->bestMove.has_value()) orderedMoves.push_back({ ttHit->bestMove.value(), 0 });
		for (auto& it : mvvLva) if (!ttHit || !ttHit->bestMove.has_value() || ttHit->bestMove.value() != it.first) orderedMoves.push_back(it);
		for (auto& it : sortedByImmediateEval) if (!ttHit || !ttHit->bestMove.has_value() || ttHit->bestMove.value() != it.first) orderedMoves.push_back(it);
		/*
		for (size_t i = 0; i < orderedMoves.size(); ++i)
		{
			Move currMove = orderedMoves[i].first;
			for (size_t j = i+1; j < orderedMoves.size(); ++j)
				if (currMove == orderedMoves[i].first)
				{
					orderedMoves[i] = orderedMoves.back();
					orderedMoves.pop_back();
				}
		}*/
		//if ()

		
		for (auto& pair : orderedMoves)
		{
			auto move = pair.first;
			//if (move.from == Square("f3") && move.to == Square("g2")) __debugbreak();
			gs.makeMove(move);

			const float childAlpha = -beta;
			const float childBeta = -alpha;
			SearchReturnChild subsearch = findBestMoveInner(currentDepth + 1, remainingDepth - 1, childAlpha, childBeta);

			//in main search (not game-ended), the algorithm immediately returns current player's advantage, so no need to change it
			float valForMe = subsearch.eval.valueFor(searchTeam);
			if (valForMe > ret.eval.valueFor(searchTeam))
			{
				ret.bestMove = move;
				ret.eval = subsearch.eval;
				ret.pv = PV::concat(move, subsearch.pv);
			}
			alpha = std::max(valForMe, alpha);

			gs.rollback();
			if (alpha >= beta) break;
		}

		if (remainingDepth < 1) addToTT = false;
		else
		{
			float evalForMe = ret.eval.valueFor(searchTeam);
			if (evalForMe <= originalAlpha) ttBoundType = TTBound::UPPER;
			else if (evalForMe >= originalBeta) ttBoundType = TTBound::LOWER;
			else ttBoundType = TTBound::EXACT;
		}
	}
	else //out of depth AND not game-ended, evaluate position
	{
		terminalNodeEval = evaluateCurrentPosition(dd);
	}

	//override whatever lies in ret.evaluation if we have override for that (terminal nodes)
	if (terminalNodeEval) ret.eval = *terminalNodeEval;
	if (addToTT && remainingDepth >= 1)
	{
		TranspositionTableEntry entry;
		entry.hash = stateHash;
		entry.depth = remainingDepth;
		entry.eval = ret.eval;
		entry.bestMove = ret.bestMove;
		entry.pawnCount = std::popcount(gs.st.board.pawns);
		entry.pieceCount = std::popcount(gs.st.board.white | gs.st.board.black);
		entry.castlingRights = gs.st.castlingRights.toUint();
		entry.bound = ttBoundType;
		Globals::transpositionTable.tryInsert(entry);
	}
	return ret;
}

bool Search::probeEndgameTablebases(SearchReturnChild& out, bool rootNode, int currDepth)
{
	//assert(rootSearch || childSearch);
	if (std::popcount(gs.st.board.black | gs.st.board.white) > TB_LARGEST || (!rootNode && gs.st.halfmoves != 0) || !gs.st.castlingRights.nonePresent()) return false;

	//DO NOT pass gs.st.board stuff here without change, since Fathom uses different convention!!!!
	//Ours: a8=0, h8=7, ..., a1=56,h1=63
	//Fathom: a1=0 (!), h1 = 7, a8 = 56, h8 = 63
	uint64_t white = 0, black = 0, kings = 0, queens = 0, rooks = 0, bishops = 0, knights = 0, pawns = 0;
	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		int fathomIndex = Square(i).toFathomIndex();
		black |= ((gs.st.board.black >> i) & 1ull) << fathomIndex;
		white |= ((gs.st.board.white >> i) & 1ull) << fathomIndex;

		kings |= ((gs.st.board.kings >> i) & 1ull) << fathomIndex;
		queens |= ((gs.st.board.queens >> i) & 1ull) << fathomIndex;
		rooks |= ((gs.st.board.rooks >> i) & 1ull) << fathomIndex;
		bishops |= ((gs.st.board.bishops >> i) & 1ull) << fathomIndex;
		knights |= ((gs.st.board.knights >> i) & 1ull) << fathomIndex;
		pawns |= ((gs.st.board.pawns >> i) & 1ull) << fathomIndex;
	}

	unsigned int tb_ret;
	int enpassantIndex = 0;
	if (gs.st.enpassant) enpassantIndex = Square(_tzcnt_u64(gs.st.enpassant)).toFathomIndex();
	auto fathom_wdl_to_eval = [&](int wdl)
		{
			switch (wdl)
			{
			case TB_WIN:
				return Evaluation::fromEndgameTablebasePlies(currDepth, gs.st.whitesTurn);
			case TB_CURSED_WIN:
			case TB_DRAW:
			case TB_BLESSED_LOSS:
				return Evaluation::fromEndgameTablebasePlies(0, gs.st.whitesTurn);
			case TB_LOSS:
				return Evaluation::fromEndgameTablebasePlies(currDepth, !gs.st.whitesTurn);
			default: throw BondcatException("Unknown TB_GET_WDL value: " + std::to_string(wdl));
			}
		};

	if (rootNode) //root can use probe_root directly
	{
		{
			std::lock_guard lck(Globals::tablebase_mutex);
			tb_ret = tb_probe_root(white, black, kings, queens, rooks, bishops, knights, pawns, gs.st.halfmoves, false, enpassantIndex, gs.st.whitesTurn, nullptr);
		}

		if (tb_ret == TB_RESULT_FAILED) return false;
		if (tb_ret == TB_RESULT_CHECKMATE)
		{
			out.eval = Evaluation::fromMatePlies(currDepth, !gs.st.whitesTurn);
			return true;
		}
		else if (tb_ret == TB_RESULT_STALEMATE)
		{
			out.eval = Evaluation::fromMatePlies(currDepth, gs.st.whitesTurn);
			return true;
		}
		else
		{
			out.eval = fathom_wdl_to_eval(TB_GET_WDL(tb_ret));	
		}

		//TB_GET_FROM, TB_GET_TO, TB_GET_PROMOTES, TB_GET_EP
		int sqFrom = TB_GET_FROM(tb_ret);
		int sqTo = TB_GET_TO(tb_ret);

		Square from(sqFrom % 8, 7 - sqFrom / 8);
		Square to(sqTo % 8, 7 - sqTo / 8);
		out.bestMove = Move(from, to, MoveType::MOVE_TO_SQUARE);
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_QUEEN) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_QUEEN;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_ROOK) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_ROOK;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_BISHOP) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_BISHOP;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_KNIGHT) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_KNIGHT;
		return true;
	}
	else
	{
		tb_ret = tb_probe_wdl(white, black, kings, queens, rooks, bishops, knights, pawns, gs.st.halfmoves, 0, enpassantIndex, gs.st.whitesTurn);
		if (tb_ret == TB_RESULT_FAILED) return false;
		out.eval = fathom_wdl_to_eval(TB_GET_WDL(tb_ret));
		return true;
	}
}

Search::Search(GameState& gameState) : gs(gameState)
{
}
