#pragma once
#include <optional>
#include <vector>
#include "Move.h"

class GameState;
struct UCI_InfoLine
{
	std::optional<uint64_t> time, depth, seldepth, multipv, nodes, nps;
	std::optional<int64_t> cp, mate;
	std::optional<std::array<uint64_t, 3>> wdl;
	std::vector<Move> pv;

	UCI_InfoLine() = default;
	UCI_InfoLine(const std::string& s, GameState& gameState);
	std::string toString() const;
};
class UCI_Codec
{
public:
	std::vector<UCI_InfoLine> infoLines;
	std::optional<Move> bestmove, ponder;
	UCI_Codec() = default;

	std::string toString() const;
private:
};