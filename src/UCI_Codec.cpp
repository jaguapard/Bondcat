#include "UCI_Codec.h"
#include "GameState.h"
#include <sstream>

std::string UCI_InfoLine::toString() const
{
    std::stringstream ss;
    if (depth) ss << "depth " << *depth << " ";
    if (seldepth) ss << "seldepth " << *seldepth << " ";
    if (multipv) ss << "multipv " << *multipv << " ";
    if (cp) ss << "score cp " << *cp << " ";
    if (mate) ss << "score mate " << *mate << " ";
    if (nodes) ss << "nodes " << *nodes << " ";
    if (nps) ss << "nps " << *nps << " ";
    if (time) ss << "time " << *time << " ";
    if (pv.size() > 0)
    {
        ss << "pv ";
        for (auto& it : pv) ss << it.toUCI() << " ";
    }
    
    std::string s = ss.str();
    if (s.length() > 0)
    {
        if (s.back() == ' ') s.pop_back();
        return "info " + s;
    }
    return "";
}

std::string UCI_Codec::toString() const
{
    std::stringstream ss;
    for (auto& l : infoLines) ss << l.toString() << "\n";
    if (bestmove) ss << "bestmove " << bestmove->toUCI() << " ";
    if (ponder) ss << "ponder " << ponder->toUCI() << " ";
    
    std::string s = ss.str();
    if (s.length() > 0 && s.back() == ' ') s.pop_back();
    return s;
}
