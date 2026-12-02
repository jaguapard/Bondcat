#pragma once
#include <optional>
#include <vector>
#include "Move.h"

class GameState;
struct UCI_InfoLine
{
	std::optional<uint64_t> time, depth, seldepth, multipv, nodes, nps, hashfull;
	std::optional<int64_t> cp, mate;
	std::optional<std::array<uint64_t, 3>> wdl;
	std::vector<Move> pv;
	std::string string;

	UCI_InfoLine() = default;
	UCI_InfoLine(const std::string& s, const GameState& gs);
	std::string toString() const;
};
class UCI_Codec
{
public:
	std::vector<UCI_InfoLine> infoLines;
	std::optional<Move> bestmove, ponder;
	UCI_Codec() = default;
	UCI_Codec(const std::string& s, const GameState& gs);
	std::string toString() const;
private:
};