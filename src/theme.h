#pragma once
#include <SDL.h>

namespace app
{
	// The colours the app draws with: a plum-coloured night with a banana's yellow, or warm paper by day with plum.
	struct Theme
	{
		bool light;
		SDL_Color bg, low;	// the ground, from top to bottom
		SDL_Color card, cardLow, focus;	// what stands on it, from top to bottom; while a finger is on it
		SDL_Color line, shade;	// a card's lit edge; its shadow
		SDL_Color ink, dim, faint;	// text, from strong to weak
		SDL_Color accent, accentLow, onAccent;	// what's on or whose turn it is, and what's written on it
		SDL_Color warn;	// what's wrong
	};
	extern Theme theme;
	void setTheme(bool light);
	SDL_Color mix(SDL_Color a, SDL_Color b, float t);	// 0: a, 1: b
	inline SDL_Color fade(SDL_Color c, int alpha) { c.a = (Uint8)alpha; return c; }

	// the large buttons of the first page, with white written on them in both
	namespace tint
	{
		constexpr SDL_Color PLUM = {104, 62, 140, 255}, SEA = {36, 88, 148, 255}, LEAF = {34, 104, 72, 255}, BRASS = {146, 84, 18, 255}, ROSE = {158, 56, 74, 255};
		constexpr SDL_Color INK = {255, 255, 255, 255}, DIM = {255, 255, 255, 230};
	}

	// The board and its pieces, the same by day and at night. [0]: the side that begins, yellow; [1]: the other one, violet
	namespace board
	{
		constexpr SDL_Color WOOD = {112, 74, 46, 255}, WOOD_LOW = {78, 50, 32, 255};
		constexpr SDL_Color CELL = {226, 200, 156, 255}, CELL_LOW = {214, 185, 138, 255};
		constexpr SDL_Color CAMP[2] = {{240, 206, 112, 255}, {188, 168, 216, 255}};
		constexpr SDL_Color PLATE[2] = {{255, 246, 214, 255}, {226, 214, 246, 255}}, PLATE_LOW[2] = {{255, 222, 128, 255}, {186, 164, 224, 255}};
		constexpr SDL_Color EDGE[2] = {{176, 112, 20, 255}, {88, 58, 140, 255}};
		constexpr SDL_Color MARK = {34, 122, 84, 255}, TAKE = {206, 56, 44, 255}, LAST = {255, 250, 232, 150}, DARK = {40, 26, 18, 255}, PAPER = {255, 252, 244, 255};
	}
}
