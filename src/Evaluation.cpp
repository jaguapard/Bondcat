#include "Evaluation.h"

Evaluation::Evaluation(float val, bool forWhite)
{
    evalForWhite = forWhite ? val : -val;
}

Evaluation Evaluation::fromMatePlies(int n, bool forWhite)
{
    Evaluation ret;
    float v = 10000 - abs(n); //further mate gets less absolute value
    //For example: 5 plies for white: 1 ^ 1 == 0, use v == 9995
    //-5 plies for white: v == 9995, but 1 ^ 0 == 1, use -v == -9995
    //5 plies for black: v == 9995, 0 ^ 1 == 1, use -v == -9995
    //-5 plies for black: 0 ^ 0 == 0, use v == 9995
    ret.evalForWhite = forWhite ^ (n >= 0) ? -v : v;
    return ret;
}

Evaluation Evaluation::fromEndgameTablebasePlies(int n, bool forWhite)
{
    Evaluation ret;
    float v = 1000 - abs(n);
    ret.evalForWhite = forWhite ^ (n >= 0) ? -v : v;
    return ret;
}

float Evaluation::valueForWhite() const
{
    return evalForWhite;
}

float Evaluation::valueForBlack() const
{
    return -evalForWhite;
}

float Evaluation::valueFor(bool white) const
{
    return white ? valueForWhite() : valueForBlack();
}

std::optional<int> Evaluation::getMateTurns(bool forWhite) const
{
    if (abs(evalForWhite) <= 1000) return std::nullopt;
    int matePlies = 10000 - abs(evalForWhite);
    int mateMoves = (matePlies + 1) / 2;
    return ((evalForWhite >= 0) ^ forWhite) ? -mateMoves : mateMoves;
}
