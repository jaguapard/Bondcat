#pragma once
#include "Move.h"
#include <string>
#include "Square.h"
#include <optional>
#include <stdint.h>
#include <unordered_map>

struct CastlingRights
{
	uint8_t whiteKingside : 1 = false, whiteQueenside : 1 = false, blackKingside : 1 = false, blackQueenside : 1 = false;

	uint8_t toUint() const
	{
		return whiteKingside | (whiteQueenside << 1) | (blackKingside << 2) | (blackQueenside << 3);
	}

	static CastlingRights fromUint(uint8_t val)
	{
		CastlingRights ret;
		ret.whiteKingside = val & 1;
		ret.whiteQueenside = (val >> 1) & 1;
		ret.blackKingside = (val >> 2) & 1;
		ret.blackQueenside = (val >> 3) & 1;
		return ret;
	}

	//Returs whether or not a castling right corresponding this moveType is present. Returns false if moveType is not a castling move.
	bool corresponding(MoveType moveType) const
	{
		switch (moveType)
		{
		case MoveType::WHITE_KINGSIDE_CASTLE: return whiteKingside;
		case MoveType::BLACK_KINGSIDE_CASTLE: return blackKingside;
		case MoveType::WHITE_QUEENSIDE_CASTLE: return whiteQueenside;
		case MoveType::BLACK_QUEENSIDE_CASTLE: return blackQueenside;
		default: return false;
		}
	}

	bool allPresent() const
	{
		return whiteKingside && whiteQueenside && blackKingside && blackQueenside;
	}

	bool nonePresent() const
	{
		return !whiteKingside && !whiteQueenside && !blackKingside && !blackQueenside;
	}

	bool operator==(const CastlingRights& rhs) const
	{
		return whiteKingside == rhs.whiteKingside && blackKingside == rhs.blackKingside && whiteQueenside == rhs.whiteQueenside && blackQueenside == rhs.blackQueenside;
	}
};

struct FEN_Codec
{
	uint32_t halfmoves, fullmoves;
	CastlingRights castlingRights;
	bool whitesTurn;
	std::optional<Square> enpassant; //current turn's en passant square
	std::array<Piece, 64> board = { TeamedPieceType::EMPTY }; //board as array of pieces. default-initialized to fully empty board

	FEN_Codec() = default;
	FEN_Codec(const std::string& fen);	//extract data from FEN string
	std::string toFEN() const; //serializes data from this object to FEN string

	//static const std::unordered_map<char, TeamedPieceType> fenCharTo
};