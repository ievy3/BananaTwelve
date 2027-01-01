#pragma once
#include <SDL.h>
#include <string>
#include <vector>

namespace app
{
	// Small pictures of one size side by side in a file, and the same ones again in other sizes: each is drawn from the file
	// that's nearest above, so it's shown pixel for pixel or a little smaller. Knows nothing of units: real pixels.
	class Atlas
	{
	public:
		// dir/<px>.png for each size; across: how many to a row
		bool load(SDL_Renderer* ren, const std::string& dir, const std::vector<int>& sizes, int across);
		void close();	// before its renderer
		void draw(SDL_Renderer* ren, int index, const SDL_Rect& to, SDL_Color c = {255, 255, 255, 255}, double turned = 0) const;	// turned: degrees

	private:
		struct Sheet { SDL_Texture* tex; int px; };
		std::vector<Sheet> sheets;	// from small to large
		int across = 1;
	};
}
