#pragma once
#include <optional>

class Evaluation
{
public:
	Evaluation() {};
	Evaluation(float val, bool forWhite);

	//constructs an Evaluation object describing mate in n plies for corresponding side. Positive n means side scores mate, negative that side is mated 
	static Evaluation fromMatePlies(int n, bool forWhite);
	//constructs an Evaluation object describing victory/defeat in n plies for corresponding side. Positive n means side wins, negative that side loses. Optimized for endgame tablebase values
	static Evaluation fromEndgameTablebasePlies(int n, bool forWhite);

	float valueForWhite() const;
	float valueForBlack() const;
	float valueFor(bool white) const;

	std::optional<int> getMateTurns(bool forWhite) const;
	std::optional<int> getEndgameTablebasePlies() const;
private:
	float evalForWhite;
};