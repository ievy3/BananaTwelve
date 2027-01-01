#pragma once
#include <SDL.h>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace app
{
	// The app's own sounds, all made in code (after Twinana's): a tick as the choice moves, two notes up to choose, two down to
	// go back; a piece put down on wood, one taken, a peel dropped, a slip, a banana that ripens; how a game begins and ends. In
	// a puzzle (after the knock of the piece): the right move, a wrong one, solved.
	class Sounds
	{
	public:
		// (from what matters least on: of several at once the last in this row is heard)
		enum Kind { None = -1, Move, Back, Choose, Piece, Peel, Take, Slip, Ripen, Danger, Begin, Right, Wrong, Solved, Draw, Lose, Win, KINDS };
		static constexpr int RATE = 48000;
		// level: "on", "quiet", "off", or "": as BananaOS's own menu has it
		void level(const std::string& s);
		void play(Kind k);
		void close();	// before SDL goes
		void mix(int16_t* out, size_t n);	// added to n stereo samples: the device's thread
		static const std::vector<float>& wave(Kind k);

	private:
		void open();
		struct Voice { const std::vector<float>* wave = nullptr; size_t at = 0; float gain = 0; };
		std::mutex m;
		static constexpr int VOICES = 8;	// (one begun before the last has died away doesn't cut it off, which would click)
		Voice voices[VOICES];
		int next = 0;
		float gain = 0;
		SDL_AudioDeviceID device = 0;
		Uint32 triedAt = 0;
		bool tried = false;
	};
}
