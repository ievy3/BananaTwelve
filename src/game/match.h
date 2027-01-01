#pragma once
#include "game/rules.h"
#include <cstdint>
#include <string>
#include <vector>

namespace app
{
	struct Setup
	{
		bool two = false;	// two people on this handheld; else one against the computer
		int level = 3;	// the computer's, 1..5
		bool peels = true;	// the peel rule
		int mine = 0;	// the side the (first) person has: 0 begins
		int clock = 0;	// seconds for each move; 0: no limit
		int won[2] = {}, drawn = 0;	// the games before this one in a row: by the first person, by the other one or the computer
	};

	// A game from its beginning: what was played, every position, how it ended.
	class Match
	{
	public:
		static constexpr int LONGEST = 200;	// half-moves, then it's drawn
		static constexpr int16_t UNKNOWN = INT16_MIN;
		explicit Match(const Setup& s = {});
		Setup setup;
		const Position& now() const { return at.back(); }
		const Position& position(int ply) const { return at[(size_t)ply]; }
		const std::vector<Move>& moves() const { return made; }
		int plies() const { return (int)made.size(); }
		std::vector<uint64_t> seen() const;	// the keys of all of them, for the Brain
		int times() const;	// how often this position has been there, this time too
		bool person() const { return setup.two || now().turn == setup.mine; }	// it's a person's turn
		bool play(const Move& m);	// false: not a legal one, or it's over
		bool takeBack();	// the person's last move, with the computer's answer; for two the last one
		bool canTakeBack() const;
		void stop(End e, int winner);	// Resigned, Agreed, Time
		End end() const { return how; }
		int winner() const { return won; }	// a side; -1: nobody
		bool over() const { return how != End::None; }
		Setup again() const;	// for the next one in the row: this one is counted, and the other side begins
		// what the computer thought of each position, for side 0; UNKNOWN where nobody has asked
		int16_t worth(int ply) const { return worths[(size_t)ply]; }
		void worth(int ply, int score) { if (ply >= 0 && ply < (int)worths.size()) worths[(size_t)ply] = (int16_t)score; }
		int hints = 0, undone = 0;	// how often they were used

		std::string text() const;	// several lines, and back; what can't be read gives false
		static bool read(const std::string& s, Match& m);

	private:
		void judge();
		std::vector<Position> at;
		std::vector<Move> made;
		std::vector<int16_t> worths;
		End how = End::None;
		int won = -1;
	};

	// the game that's under way, in the state folder
	bool keptMatch(const std::string& dir, Match& m);	// false: there's none
	bool keepMatch(const std::string& dir, const Match& m);	// one that's over or hasn't begun isn't kept: it's taken away
}
