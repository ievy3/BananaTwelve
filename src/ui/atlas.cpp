#include "ui/atlas.h"
#include "applog.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 4096
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "../../third_party/stb_image.h"
#pragma GCC diagnostic pop

namespace app
{
	bool Atlas::load(SDL_Renderer* ren, const std::string& dir, const std::vector<int>& sizes, int n)
	{
		across = n;
		for (const int px : sizes)
		{
			const std::string path = dir + "/" + std::to_string(px) + ".png";
			std::ifstream f(path, std::ios::binary);
			const std::string data{std::istreambuf_iterator<char>(f), {}};
			int w = 0, h = 0, c = 0;
			unsigned char* at = stbi_load_from_memory((const unsigned char*)data.data(), (int)data.size(), &w, &h, &c, 4);
			if (!at || w != px * n || h % px) { logf("pictures: %s can't be used", path.c_str()); stbi_image_free(at); return false; }
			SDL_Texture* tex = nullptr;
			if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(at, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32))
			{
				tex = SDL_CreateTextureFromSurface(ren, s);
				SDL_FreeSurface(s);
			}
			stbi_image_free(at);
			if (!tex) { logf("pictures: %s", SDL_GetError()); return false; }
			SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
			SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
			sheets.push_back({tex, px});
		}
		std::sort(sheets.begin(), sheets.end(), [](const Sheet& a, const Sheet& b) { return a.px < b.px; });
		return true;
	}

	void Atlas::close()
	{
		for (auto& s : sheets) SDL_DestroyTexture(s.tex);
		sheets.clear();
	}

	void Atlas::draw(SDL_Renderer* ren, int i, const SDL_Rect& to, SDL_Color c, double turned) const
	{
		if (i < 0 || sheets.empty()) return;
		size_t s = 0;
		while (s + 1 < sheets.size() && sheets[s].px < to.w - 1) s++;	// (rounding can make it a pixel more)
		const int px = sheets[s].px;
		const SDL_Rect from = {i % across * px, i / across * px, px, px};
		SDL_SetTextureColorMod(sheets[s].tex, c.r, c.g, c.b);
		SDL_SetTextureAlphaMod(sheets[s].tex, c.a);
		if (turned != 0) SDL_RenderCopyEx(ren, sheets[s].tex, &from, &to, turned, nullptr, SDL_FLIP_NONE);
		else SDL_RenderCopy(ren, sheets[s].tex, &from, &to);
	}
}
