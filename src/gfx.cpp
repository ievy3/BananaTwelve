#include "gfx.h"
#include "arabic.h"
#include "applog.h"
#include "flow.h"
#include <algorithm>
#include <cmath>
#include <dlfcn.h>

namespace app
{
	uint32_t nextChar(const std::string& s, size_t& i)
	{
		unsigned char c = s[i++];
		if (c < 0x80) return c;
		int n = c >= 0xF0 && c < 0xF8 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
		if (n < 0 || c >= 0xF8) return 0xFFFD;
		uint32_t v = c & (0x3F >> n);
		for (; n > 0; n--)
		{
			if (i >= s.size() || ((unsigned char)s[i] & 0xC0) != 0x80) return 0xFFFD;
			v = v << 6 | ((unsigned char)s[i++] & 0x3F);
		}
		return v;
	}

	// ---- fonts -------------------------------------------------------------------------------------------------------

	void Fonts::init(const std::string& from)
	{
		dir = from;
		faces = {
			{dir + "/NotoSansCJK-Regular.ttc", 1, false},	// index 1: the Korean one; Latin, Cyrillic, kana, hanzi too
			{dir + "/DejaVuSans.ttf", 0, false},	// what it lacks: arrows, signs, Hebrew
			{dir + "/bold-kr.otf", 0, false},	// for bold text alone, and only the letters the app's own words need (tools/make-fonts.py)
		};
	}

	Fonts::~Fonts()
	{
		if (TTF_WasInit())
			for (auto& f : open)
				if (f.second) TTF_CloseFont(f.second);
	}

	void Fonts::shapesFor(const std::string& language)
	{
		// (the .ttc's order: Japan, Korea, China, Taiwan, Hong Kong)
		const int index = language == "zh-cn" ? 2 : language == "zh-hant" ? 3 : language == "ja" ? 0 : 1;
		if (faces.empty() || faces[0].index == index) return;
		faces[0].index = index;
		faces[BOLD].file = dir + (index == 2 ? "/bold-sc.otf" : index == 3 ? "/bold-tc.otf" : "/bold-kr.otf");
		for (auto it = open.begin(); it != open.end();)
		{
			if (it->first.first == SIGNS) { ++it; continue; }
			if (it->second) TTF_CloseFont(it->second);
			it = open.erase(it);
		}
		for (auto& c : chosen) c.clear();
		widths.clear();
	}

	TTF_Font* Fonts::get(int face, int px)
	{
		if (faces[face].color) px = 109;	// (its glyphs are pictures of one size: scaled as they're drawn)
		auto key = std::make_pair(face, px);
		auto it = open.find(key);
		if (it != open.end()) return it->second;
		TTF_Font* f = TTF_OpenFontIndex(faces[face].file.c_str(), px, faces[face].index);
		if (!f) logf("font %s: %s", faces[face].file.c_str(), TTF_GetError());
		return open[key] = f;
	}

	int Fonts::faceFor(uint32_t c, bool bold)
	{
		auto& known = chosen[bold];
		auto it = known.find(c);
		if (it != known.end()) return it->second;
		int8_t pick = 0;
		for (const int i : {bold ? (int)BOLD : 0, 0, (int)SIGNS})
		{
			TTF_Font* f = get(i, 16);
			if (f && TTF_GlyphIsProvided32(f, c)) { pick = (int8_t)i; break; }
		}
		return known[c] = pick;
	}

	// characters with no width of their own, that go with the one before them
	static bool joins(uint32_t c)
	{
		return c == 0x200D || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || c == 0x20E3;
	}
	static bool invisible(uint32_t c)
	{
		return c < 0x20 || c == 0x7F || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || c == 0xFEFF || c >= 0xE0000 ||
			c == 0x2060 || c == 0x034F;
	}

	// Can SDL_ttf put an emoji together from its parts (a hand and its color, a family, a flag)? BananaOS's can't, having
	// no HarfBuzz: there the first part stands for all of it, and a flag's two letters are shown as they are.
	static bool assembles()
	{
		static const bool can = [] {
#ifdef APP_TEST_HOOKS
			if (getenv("APP_TEST_PARTS")) return false;
#endif
			using Version = void (*)(int*, int*, int*);
			const auto version = (Version)dlsym(RTLD_DEFAULT, "TTF_GetHarfBuzzVersion");
			int a = 0, b = 0, c = 0;
			if (version) version(&a, &b, &c);
			return a > 0;
		}();
		return can;
	}

	uint32_t nextSign(const std::string& s, size_t& i)
	{
		const uint32_t first = nextChar(s, i);
		auto letter = [](uint32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; };
		bool half = letter(first) && assembles();	// of a flag
		for (size_t to = i; first > 0x2000 && to < s.size(); i = to)
		{
			const uint32_t c = nextChar(s, to);
			if (c == 0x200D && to < s.size()) nextChar(s, to);
			else if (half && letter(c)) half = false;
			else if (!joins(c)) break;
		}
		return first;
	}

	// (with the marks written inside a number)
	static bool arabicDigit(uint32_t c) { return (c >= 0x0660 && c <= 0x0669) || (c >= 0x06F0 && c <= 0x06F9) || c == 0x066B || c == 0x066C; }
	bool Fonts::rightToLeft(uint32_t c)
	{
		return !arabicDigit(c) && ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFE) || c == 0x200F);
	}
	// a letter that's written left to right: not a space, a sign, a digit or an emoji, which go the way of what's around them
	static bool leftToRight(uint32_t c)
	{
		if (c < 0xC0) return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
		return c != 0xD7 && c != 0xF7 && !(c >= 0x2000 && c < 0x2C00) && !(c >= 0x3000 && c < 0x3040) && !(c >= 0xFE00 && c < 0xFE10) &&
			!(c >= 0x1F000 && c < 0x1FB00) && c < 0xE0000 && !arabicDigit(c) && !Fonts::rightToLeft(c);
	}
	bool Fonts::endsRightToLeft(const std::string& s)
	{
		bool rtl = false;
		for (size_t i = 0; i < s.size();)
			if (uint32_t c = nextChar(s, i); rightToLeft(c)) rtl = true;
			else if (leftToRight(c)) rtl = false;
		return rtl;
	}
	bool Fonts::mostlyRightToLeft(const std::string& s)
	{
		int more = 0;
		for (size_t i = 0; i < s.size();)
			if (uint32_t c = nextChar(s, i); rightToLeft(c)) more++;
			else if (leftToRight(c)) more--;
		return more > 0;
	}
	size_t Fonts::stretchEnd(const std::string& s, size_t at)
	{
		size_t end = 0;
		for (size_t i = 0; i < s.size();)
		{
			const size_t from = i;
			const uint32_t c = nextChar(s, i);
			// (a number goes with the words before it)
			if (rightToLeft(c) || (end && ((c >= '0' && c <= '9') || arabicDigit(c)))) end = i;
			else if (leftToRight(c)) { if (from >= at) break; end = 0; }
		}
		return end;
	}
	// a bracket opens the other way in a text that goes the other way
	static uint32_t mirrored(uint32_t c)
	{
		static const char PAIRS[] = "()[]{}<>";
		for (int i = 0; i < 8; i++)
			if (c == (uint32_t)PAIRS[i]) return PAIRS[i ^ 1];
		return c == 0xAB ? 0xBB : c == 0xBB ? 0xAB : c;
	}

	void Fonts::direct(TTF_Font* f, bool rtl)
	{
		// (looked up, not linked: an SDL_ttf without them still shows the rest)
		using Direction = int (*)(TTF_Font*, int);
		using Script = int (*)(TTF_Font*, const char*);
		static const auto direction = (Direction)dlsym(RTLD_DEFAULT, "TTF_SetFontDirection");
		static const auto script = (Script)dlsym(RTLD_DEFAULT, "TTF_SetFontScriptName");
		static std::unordered_map<TTF_Font*, bool> was;
		if (!direction || !script || was[f] == rtl) return;
		was[f] = rtl;
		direction(f, rtl ? 1 : 0);	// TTF_DIRECTION_RTL, _LTR
		script(f, rtl ? "Arab" : "Zyyy");
	}

	std::vector<Fonts::Run> Fonts::runs(const std::string& t, bool bold)
	{
		struct Char { size_t from, to; uint32_t c; bool rtl, number; };
		std::vector<Char> chars;
		bool any = false;
		for (size_t i = 0; i < t.size();)
		{
			const size_t from = i;
			Char c = {i, 0, nextChar(t, i), false, false};
			c.to = i;
			if (!assembles()) nextSign(t, i = from);
			any |= c.rtl = rightToLeft(c.c);
			chars.push_back(c);
		}
		// a number is its digits and the signs in it: 10:30, 24/12/2026; after Hebrew, not after Arabic, 10-20 and 50% too
		auto digit = [&](size_t i) { return i < chars.size() && ((chars[i].c >= '0' && chars[i].c <= '9') || arabicDigit(chars[i].c)); };
		bool hebrew = false;
		for (size_t i = 0; any && i < chars.size(); i++)
		{
			const uint32_t c = chars[i].c;
			const bool after = i && digit(i - 1), before = digit(i + 1);
			if (chars[i].rtl) hebrew = c < 0x0600 || (c >= 0xFB1D && c < 0xFB50);
			chars[i].number = digit(i) || (after && before && (c == '.' || c == ',' || c == ':' || c == '/' || (hebrew && (c == '-' || c == '+')))) ||
				(hebrew && (after || before) && (c == '%' || c == '$' || c == 0x20AA || c == 0x20AC));
		}
		// between two right-to-left words, spaces, signs and numbers go their way too, and so does a number after them
		// (and the bracket that closes one opened among them; one that closes a bracket opened outside ends their stretch)
		if (any)
			for (size_t i = 0, last = std::string::npos, open = 0, outer = 0; i < chars.size(); i++)
			{
				const uint32_t c = chars[i].c;
				const bool in = last != std::string::npos, shuts = c == ')' || c == ']' || c == '}', closes = shuts && in && open, ends = shuts && !closes && outer;
				if (c == '(' || c == '[' || c == '{') (in ? open : outer)++;
				if (closes) open--;
				if (ends) outer--;
				if (chars[i].rtl || closes || (in && chars[i].number))
				{
					for (size_t k = last; in && ++k <= i;) chars[k].rtl = true;
					last = i;
				}
				else if (ends || leftToRight(c)) { last = std::string::npos; outer += open; open = 0; }
			}
		std::vector<Run> out;
		enum { Letters, Number, Sign } kind = Letters, before = Letters;
		for (size_t i = 0; i < chars.size(); i++)
		{
			const Char& ch = chars[i];
			const uint32_t c = ch.c;
			// (it keeps two Arabic letters from joining)
			if (c == 0x200C && !out.empty() && out.back().rtl && before == Letters) { out.back().text += "\u200C"; continue; }
			if (joins(c))
			{
				// only an emoji has a use for these; after a letter they'd be a box
				if (!out.empty() && faces[out.back().face].color) out.back().text.append(t, ch.from, ch.to - ch.from);
				continue;
			}
			if (invisible(c)) continue;
			// a ring that holds a mark comes from the mark's font, or the two wouldn't meet; the signs' font has all of Latin's
			auto accent = [](uint32_t a) { return a >= 0x0300 && a < 0x0370; };
			const uint32_t held = c == 0x25CC && i + 1 < chars.size() ? chars[i + 1].c : 0;
			const bool ringed = accent(held) || (accent(c) && i > 0 && chars[i - 1].c == 0x25CC);
			const int f = ringed ? (int)SIGNS : faceFor(held ? held : c, bold);
			// among right-to-left words every sign is a piece of its own, to be put in order with them; a number stays whole
			kind = !ch.rtl || rightToLeft(c) ? Letters : ch.number ? Number : Sign;
			if (out.empty() || out.back().face != f || out.back().rtl != ch.rtl || kind != before || (kind == Sign && !faces[f].color)) out.push_back({f, "", ch.rtl, kind == Number});
			before = kind;
			if (c == 0xFFFD) out.back().text += "\xEF\xBF\xBD";
			else if (const uint32_t m = kind == Sign ? mirrored(c) : c; m != c) out.back().text += m < 0x80 ? std::string(1, (char)m) : m == 0xAB ? "\u00AB" : "\u00BB";
			else out.back().text.append(t, ch.from, ch.to - ch.from);
		}
		if (any)
			for (size_t i = 0; i < out.size();)
			{
				size_t k = i;
				while (k < out.size() && out[k].rtl) k++;
				std::reverse(out.begin() + i, out.begin() + k);
				// (a number can take two fonts: its pieces keep their order)
				for (size_t a = i, b; a < k; a = std::max(b, a + 1))
				{
					for (b = a; b < k && out[b].number;) b++;
					std::reverse(out.begin() + a, out.begin() + b);
				}
				i = std::max(k, i + 1);
			}
		// signs and numbers among them are drawn the usual way round
		for (auto& r : out)
		{
			if (size_t i = 0; r.rtl) r.rtl = rightToLeft(nextChar(r.text, i));
			if (r.rtl && !assembles()) r.text = turnedRound(r.text);
		}
		return out;
	}

	int Fonts::advance(uint32_t c, int px, bool bold)
	{
		if (joins(c) || invisible(c)) return 0;
		const uint64_t key = (uint64_t)(px * 2 + bold) << 32 | c;
		auto it = widths.find(key);
		if (it != widths.end()) return it->second;
		int face = faceFor(c, bold), adv = px;
		if (color(face)) adv = px * 5 / 4;
		else if (TTF_Font* f = get(face, px))
		{
			TTF_SetFontStyle(f, bold && face != BOLD ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
			TTF_GlyphMetrics32(f, c, nullptr, nullptr, nullptr, nullptr, &adv);
		}
		return widths[key] = (short)adv;
	}

	// ---- a panel -----------------------------------------------------------------------------------------------------

	bool Panel::init(SDL_Window* w, Fonts* f, int idx, bool software)
	{
		window = w;
		fonts = f;
		if (!software) ren = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
		if (!ren) ren = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
		if (!ren) return false;
		int ow = 0, oh = 0;
		SDL_GetRendererOutputSize(ren, &ow, &oh);
		scale = std::min(ow / (float)W, oh / (float)H);
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_RendererInfo info = {};
		SDL_GetRendererInfo(ren, &info);
		logf("panel %d: %dx%d pixels, scale %.2f, %s", idx, ow, oh, scale, info.name ? info.name : "?");
		return true;
	}

	bool Panel::loadIcons(const std::string& dir, const std::string& logos)
	{
		return icons.load(ren, dir, scale > 1 ? std::vector<int>{42, 70, 154} : std::vector<int>{26, 44, 96}, 10) && mark.load(ren, logos, scale > 1 ? std::vector<int>{154, 224} : std::vector<int>{96, 140}, 1);
	}
	void Panel::logo(int x, int y, int size) { mark.draw(ren, 0, px(x, y, size, size)); }
	bool Panel::loadPictures(const std::string& p, const std::string& f)
	{
		return pieces.load(ren, p, scale > 1 ? std::vector<int>{58, 102, 160, 240} : std::vector<int>{36, 64, 100, 150}, 3) && faces.load(ren, f, scale > 1 ? std::vector<int>{103, 154, 246} : std::vector<int>{64, 103, 154}, 5);
	}
	void Panel::piece(int which, int x, int y, int size, int alpha, double turned) { pieces.draw(ren, which, px(x, y, size, size), {255, 255, 255, (Uint8)alpha}, turned); }
	void Panel::monkey(int level, int x, int y, int size, int alpha) { faces.draw(ren, level - 1, px(x, y, size, size), {255, 255, 255, (Uint8)alpha}); }
	void Panel::icon(Icon i, int x, int y, int size, SDL_Color c) { icons.draw(ren, (int)i, px(x, y, size, size), c); }

	void Panel::close()
	{
		for (auto& l : lines)
			for (auto& p : l.second.pieces) SDL_DestroyTexture(p.tex);
		lines.clear();
		for (auto& c : shapes) SDL_DestroyTexture(c.second.tex);
		shapes.clear();
		icons.close();
		mark.close();
		pieces.close();
		faces.close();
		if (ren) SDL_DestroyRenderer(ren);
		ren = nullptr;
	}

	void Panel::shapesFor(const std::string& language)
	{
		fonts->shapesFor(language);
		for (auto& l : lines)
			for (auto& p : l.second.pieces) SDL_DestroyTexture(p.tex);
		lines.clear();
		dirty = true;
	}

	SDL_Rect Panel::px(int x, int y, int w, int h) const
	{
		// (both edges rounded, not the size: boxes side by side leave no seam)
		int x0 = (int)std::lround(x * scale), y0 = (int)std::lround(y * scale);
		return {x0, y0, (int)std::lround((x + w) * scale) - x0, (int)std::lround((y + h) * scale) - y0};
	}

	void Panel::begin(SDL_Color top, SDL_Color bottom)
	{
		draws++;
		flows = again = 0;
		back = {0, 0, 0, 0};
		SDL_RenderSetClipRect(ren, nullptr);
		int w = 0, h = 0;
		SDL_GetRendererOutputSize(ren, &w, &h);
		SDL_Vertex v[4];
		for (int i = 0; i < 4; i++) v[i] = {{i % 2 ? (float)w : 0, i > 1 ? (float)h : 0}, i > 1 ? bottom : top, {0, 0}};
		const int order[] = {0, 1, 2, 2, 1, 3};
		SDL_RenderGeometry(ren, nullptr, v, 4, order, 6);
	}

	void Panel::present()
	{
		if (!shot.empty())
		{
			int w = 0, h = 0;
			SDL_GetRendererOutputSize(ren, &w, &h);
			if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888))
			{
				SDL_RenderReadPixels(ren, nullptr, s->format->format, s->pixels, s->pitch);
				SDL_SaveBMP(s, shot.c_str());
				SDL_FreeSurface(s);
			}
			shot.clear();
		}
		SDL_RenderPresent(ren);
		dirty = false;
		shownAt = SDL_GetTicks();
		flowing.erase(std::remove_if(flowing.begin(), flowing.end(), [&](const std::string& k) {
			auto it = lines.find(k);
			if (it != lines.end() && it->second.used == draws) return false;
			if (it != lines.end()) { for (auto& p : it->second.pieces) SDL_DestroyTexture(p.tex); lines.erase(it); }
			return true;
		}), flowing.end());
		// what this drawing and the ones just before it didn't use goes, once there's a lot of it
		if (lines.size() > 700)
		{
			for (auto it = lines.begin(); it != lines.end();)
			{
				if (it->second.used + 20 >= draws) { ++it; continue; }
				for (auto& p : it->second.pieces) SDL_DestroyTexture(p.tex);
				it = lines.erase(it);
			}
		}
	}

	void Panel::fill(int x, int y, int w, int h, SDL_Color c)
	{
		SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
		SDL_Rect r = px(x, y, w, h);
		SDL_RenderFillRect(ren, &r);
	}

	// A square of 2r + 2 pixels, white, only as much of it as the shape covers: a disc, its edge t wide, or a disc that goes out
	// softly over t. The two in the middle are alike, so what's between them can be drawn out to any size.
	const Panel::Corners& Panel::corners(Shape kind, int r, int t)
	{
		Corners& c = shapes[(int)kind << 24 | r << 12 | t];
		if (c.tex) return c;
		c.px = 2 * r + 2;
		SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, c.px, c.px, 32, SDL_PIXELFORMAT_ARGB8888);
		if (!s) return c;
		for (int y = 0; y < c.px; y++)
			for (int x = 0; x < c.px; x++)
			{
				// (the middle row and column stand for the straight edges)
				const float dx = x < r ? r - x - .5f : x > r + 1 ? x - r - 1.5f : 0, dy = y < r ? r - y - .5f : y > r + 1 ? y - r - 1.5f : 0;
				const float d = std::sqrt(dx * dx + dy * dy);
				float on = std::clamp(r - d + .5f, 0.f, 1.f);
				if (dx == 0 || dy == 0) on = std::min(1.f, r - d + .5f);
				if (kind == Edge) on *= std::clamp(d - (r - t) + .5f, 0.f, 1.f);
				if (kind == Soft) { const float f = std::clamp((r - d) / std::max(1, t), 0.f, 1.f); on = f * f * (3 - 2 * f); }
				((Uint32*)((char*)s->pixels + y * s->pitch))[x] = (Uint32)std::lround(on * 255) << 24 | 0xFFFFFF;
			}
		c.tex = SDL_CreateTextureFromSurface(ren, s);
		SDL_FreeSurface(s);
		if (c.tex) SDL_SetTextureBlendMode(c.tex, SDL_BLENDMODE_BLEND);
		return c;
	}

	void Panel::stretch(const Corners& c, const SDL_Rect& to, SDL_Color top, SDL_Color bottom, bool hollow)
	{
		if (!c.tex || to.w <= 0 || to.h <= 0) return;
		const int r = (c.px - 2) / 2;
		const float xs[] = {(float)to.x, (float)to.x + r, (float)to.x + to.w - r, (float)to.x + to.w}, ys[] = {(float)to.y, (float)to.y + r, (float)to.y + to.h - r, (float)to.y + to.h};
		const float us[] = {0, r / (float)c.px, (r + 2) / (float)c.px, 1};
		SDL_Vertex v[16];
		int order[54], n = 0;
		for (int y = 0; y < 4; y++)
		{
			const float t = (ys[y] - ys[0]) / to.h;
			auto one = [t](Uint8 a, Uint8 b) { return (Uint8)(a + (b - a) * t + .5f); };
			const SDL_Color col = {one(top.r, bottom.r), one(top.g, bottom.g), one(top.b, bottom.b), one(top.a, bottom.a)};
			for (int x = 0; x < 4; x++) v[y * 4 + x] = {{xs[x], ys[y]}, col, {us[x], us[y]}};
		}
		for (int y = 0; y < 3; y++)
			for (int x = 0; x < 3; x++)
			{
				if (hollow && x == 1 && y == 1) continue;
				const int a = y * 4 + x;
				for (const int k : {a, a + 1, a + 4, a + 4, a + 1, a + 5}) order[n++] = k;
			}
		SDL_RenderGeometry(ren, c.tex, v, 16, order, n);
	}

	void Panel::round(int x, int y, int w, int h, int radius, SDL_Color top, SDL_Color bottom)
	{
		const SDL_Rect b = px(x, y, w, h);
		stretch(corners(Full, std::max(0, std::min({(int)std::lround(radius * scale), b.w / 2, b.h / 2})), 0), b, top, bottom, false);
	}
	void Panel::ring(int x, int y, int w, int h, int radius, int t, SDL_Color c)
	{
		const SDL_Rect b = px(x, y, w, h);
		const int wide = std::max(1, (int)std::lround(t * scale));
		stretch(corners(Edge, std::max(wide, std::min({(int)std::lround(radius * scale), b.w / 2, b.h / 2})), wide), b, c, c, true);
	}
	void Panel::shadow(int x, int y, int w, int h, int radius, int soft, SDL_Color c)
	{
		const SDL_Rect b = px(x - soft / 2, y - soft / 2, w + soft / 2 * 2, h + soft / 2 * 2);
		const int t = (int)std::lround(soft * scale);
		stretch(corners(Soft, std::min({(int)std::lround((radius + soft / 2) * scale), b.w / 2, b.h / 2}), t), b, c, c, false);
	}

	void Panel::frame(int x, int y, int w, int h, int t, SDL_Color c)
	{
		fill(x, y, w, t, c);
		fill(x, y + h - t, w, t, c);
		fill(x, y + t, t, h - 2 * t, c);
		fill(x + w - t, y + t, t, h - 2 * t, c);
	}

	Panel::Line& Panel::line(const std::string& s, int size, bool bold)
	{
		const std::string key = Panel::key(s, size, bold);
		auto it = lines.find(key);
		if (it != lines.end()) { it->second.used = draws; return it->second; }
		Line l;
		l.used = draws;
		int real = std::max(6, (int)std::lround(size * scale));
		TTF_Font* base = fonts->get(0, real);
		int ascent = base ? TTF_FontAscent(base) : real;
		// Noto's CJK line box is far taller than its letters: taken up a little, so a text sits where its size says
		int lift = base ? (TTF_FontHeight(base) - (int)(real * 1.5)) / 2 : 0;
		for (auto& r : fonts->runs(s, bold))
		{
			TTF_Font* f = fonts->get(r.face, real);
			if (!f) continue;
			const bool color = fonts->color(r.face);
			if (!color) { TTF_SetFontStyle(f, bold && !fonts->isBold(r.face) ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL); Fonts::direct(f, r.rtl); }
			// white, coloured as it's drawn: one texture serves every colour
			SDL_Surface* surf = TTF_RenderUTF8_Blended(f, r.text.c_str(), {255, 255, 255, 255});
			if (!surf) { l.w += color ? real : 0; continue; }
			// an emoji's picture is some 130 pixels high: shrunk here, by halves for a clean one, not kept at that size
			for (const int h = (int)std::lround(real * 1.15); color && surf->h > h;)
			{
				const int to = std::max(h, (surf->h + 1) / 2);
				SDL_Surface* small = SDL_CreateRGBSurfaceWithFormat(0, std::max(1, surf->w * to / surf->h), to, 32, surf->format->format);
				if (!small || SDL_SoftStretchLinear(surf, nullptr, small, nullptr)) { SDL_FreeSurface(small); break; }
				SDL_FreeSurface(surf);
				surf = small;
			}
			Piece p;
			p.color = color;
			p.tex = SDL_CreateTextureFromSurface(ren, surf);
			p.w = surf->w;
			p.h = surf->h;
			SDL_FreeSurface(surf);
			if (color) p.dy = (int)(real * 0.18);
			else p.dy = ascent - TTF_FontAscent(f) - lift;
			l.w += p.w;
			l.pieces.push_back(p);
		}
		return lines[key] = l;
	}

	int Panel::text(int x, int y, const std::string& s, int size, SDL_Color c, bool bold)
	{
		if (s.empty()) return x;
		Line& l = line(s, size, bold);
		put(l, (int)std::lround(x * scale), (int)std::lround(y * scale), c);
		return x + (int)std::ceil(l.w / scale);
	}

	void Panel::put(const Line& l, int x, int y, SDL_Color c)
	{
		for (auto& p : l.pieces)
		{
			SDL_Rect r = {x, y + p.dy, p.w, p.h};
			if (!p.color) SDL_SetTextureColorMod(p.tex, c.r, c.g, c.b);
			SDL_SetTextureAlphaMod(p.tex, c.a);
			SDL_RenderCopy(ren, p.tex, nullptr, &r);
			x += p.w;
		}
	}

	int Panel::flow(int x, int y, const std::string& s, int size, int w, SDL_Color c, Uint32 ms, bool bold)
	{
		const std::string cut = fit(s, size, w, bold);
		if (cut == s) return text(x, y, s, size, c, bold);
		// (the whole of it isn't made before it's needed: most rows are only passed by)
		Flow f = {0, (int)(Flow::REST - std::min(ms, Flow::REST))};
		Line* all = nullptr;
		int whole = 0;
		if (ms >= Flow::REST)
		{
			if (const std::string k = key(s, size, bold); std::find(flowing.begin(), flowing.end(), k) == flowing.end()) flowing.push_back(k);
			all = &line(s, size, bold);
			whole = all->w + (int)std::lround(size * 3 * scale);
			f = Flow::at(ms, whole, 45 * scale);
		}
		flows = flows ? std::min(flows, f.next) : f.next;
		if (!f.off) return text(x, y, cut, size, c, bold);
		const int room = line(cut, size, bold).w, left = (int)std::lround(x * scale), top = (int)std::lround(y * scale);
		SDL_Rect box = {left, 0, room, (int)std::lround(H * scale)}, old = {};
		const bool clipped = SDL_RenderIsClipEnabled(ren);
		SDL_RenderGetClipRect(ren, &old);
		if (!clipped || SDL_IntersectRect(&old, &box, &box))
		{
			SDL_RenderSetClipRect(ren, &box);
			// its beginning comes in again behind its end. Cut among right-to-left words, it goes on from there to the right
			const std::string dots = "\u2026";
			const bool rtl = Fonts::mostlyRightToLeft(s) && Fonts::endsRightToLeft(cut);
			if (rtl && all->start < 0)
			{
				const size_t end = Fonts::stretchEnd(s, cut.size() - dots.size());
				all->start = end == s.size() ? all->w : (int)std::lround(width(s.substr(0, end), size, bold) * scale);
			}
			const int at = rtl ? left + room - line(dots, size, bold).w - all->start + f.off : left - f.off;
			put(*all, at, top, c);
			put(*all, rtl ? at - whole : at + whole, top, c);
			SDL_RenderSetClipRect(ren, clipped ? &old : nullptr);
		}
		return x + (int)std::ceil(room / scale);
	}

	int Panel::width(const std::string& s, int size, bool bold)
	{
		// measured as it'll be drawn: kerning, bold and joined letters make it differ from the letters' own widths added up
		const int real = std::max(6, (int)std::lround(size * scale));
		int w = 0;
		for (auto& r : fonts->runs(s, bold))
		{
			TTF_Font* f = fonts->get(r.face, real);
			int rw = 0;
			if (!f) continue;
			if (fonts->color(r.face))
			{
				int h = 0;
				TTF_SizeUTF8(f, r.text.c_str(), &rw, &h);
				if (h > 0) rw = rw * (int)std::lround(real * 1.15) / h;
			}
			else
			{
				TTF_SetFontStyle(f, bold && !fonts->isBold(r.face) ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
				Fonts::direct(f, r.rtl);
				TTF_SizeUTF8(f, r.text.c_str(), &rw, nullptr);
			}
			w += rw;
		}
		return (int)std::ceil(w / scale);
	}

	std::string Panel::fit(const std::string& s, int size, int w, bool bold)
	{
		int real = std::max(6, (int)std::lround(size * scale)), max = (int)(w * scale), used = 0;
		int dots = fonts->advance(0x2026, real, bold);
		size_t cut = 0;
		for (size_t i = 0; i < s.size();)
		{
			used += fonts->advance(nextSign(s, i), real, bold);
			if (used + dots <= max) cut = i;
			if (used > max) { return s.substr(0, cut) + "\xE2\x80\xA6"; }
		}
		return s;
	}

	int Panel::sized(const std::string& s, int size, int w, bool bold)
	{
		const int least = std::min(size, size > 14 ? size * 7 / 10 : 11);
#ifdef APP_TEST_HOOKS
		const int wanted = size;
#endif
		while (size > least && width(s, size, bold) > w) size--;
#ifdef APP_TEST_HOOKS
		if (size == least && width(s, size, bold) > w) logf("cut: %d of %d: %s", w, width(s, size, bold), s.c_str());
		else if (size < wanted * 4 / 5) logf("small: %d of %d: %s", size, wanted, s.c_str());
#endif
		return size;
	}
	int Panel::label(int x, int y, const std::string& s, int size, int w, SDL_Color c, bool bold, int side)
	{
		const int now = sized(s, size, w, bold);
		const std::string shown = width(s, now, bold) > w ? fit(s, now, w, bold) : s;
		const int free = std::max(0, w - width(shown, now, bold));
		// (on the same middle line as at its full size)
		return text(x + (side < 0 ? 0 : side ? free : free / 2), y + (size - now) * 3 / 4, shown, now, c, bold);
	}

	std::string Panel::tail(const std::string& s, int size, int w)
	{
		const int real = std::max(6, (int)std::lround(size * scale)), max = (int)(w * scale);
		size_t from = s.size();
		// about as much as fits by the letters' own widths, then measured as it'll be drawn
		for (int used = 0; from > 0 && used <= max;)
		{
			while (--from > 0 && (s[from] & 0xC0) == 0x80) {}
			size_t i = from;
			used += fonts->advance(nextChar(s, i), real);
		}
		std::string t = from ? "\u2026" + s.substr(from) : s;
		while (from < s.size() && width(t, size) > w)
		{
			while (++from < s.size() && (s[from] & 0xC0) == 0x80) {}
			t = "\u2026" + s.substr(from);
		}
		return t;
	}

	// Chinese has no spaces: a line may end beside any of its signs, but none begins with a mark that closes something, or ends
	// with one that opens. (Korean keeps to its spaces.)
	static bool hanzi(uint32_t c) { return (c >= 0x2E80 && c < 0xA000 && !(c >= 0x3130 && c < 0x3190)) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFF0); }
	static bool among(uint32_t c, const uint32_t* set) { while (*set) if (*set++ == c) return true; return false; }
	static bool endsBetween(uint32_t a, uint32_t b)
	{
		static const uint32_t CLOSES[] = {0x3001, 0x3002, 0x300D, 0x300F, 0x300B, 0x3011, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF01, 0xFF1F, 0xFF09, 0x201D, 0x2019, 0x2026, '.', ',', ':', ';', '!', '?', ')', 0};
		static const uint32_t OPENS[] = {0x300C, 0x300E, 0x300A, 0x3010, 0xFF08, 0x201C, 0x2018, '(', 0};
		return (hanzi(a) || hanzi(b)) && !among(b, CLOSES) && !among(a, OPENS);
	}

	std::vector<std::string> Panel::wrap(const std::string& s, int size, int w, int maxLines, bool bold)
	{
		std::vector<std::string> out;
		int real = std::max(6, (int)std::lround(size * scale)), max = (int)(w * scale);
		size_t start = 0;
		while (start < s.size() && (int)out.size() < maxLines)
		{
			if ((int)out.size() == maxLines - 1)
			{
				out.push_back(fit(s.substr(start), size, w, bold));
#ifdef APP_TEST_HOOKS
				if (out.back() != s.substr(start)) logf("cut: %d lines of %d: %s", maxLines, w, s.c_str());
#endif
				break;
			}
			int used = 0;
			size_t i = start, space = 0, cut = s.size();
			uint32_t before = 0;
			while (i < s.size())
			{
				size_t from = i;
				uint32_t c = nextSign(s, i);
				if (before && endsBetween(before, c)) space = from;
				before = c;
				used += fonts->advance(c, real, bold);
				if (used > max && from > start) { cut = space > start ? space : from; break; }
				if (c == ' ') space = i;
			}
			out.push_back(s.substr(start, cut - start));
			start = cut;
			while (start < s.size() && s[start] == ' ') start++;
		}
		return out;
	}

	void Panel::clip(int x, int y, int w, int h) { SDL_Rect r = px(x, y, w, h); SDL_RenderSetClipRect(ren, &r); }
	void Panel::unclip() { SDL_RenderSetClipRect(ren, nullptr); }
}
