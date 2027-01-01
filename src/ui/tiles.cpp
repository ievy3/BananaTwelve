#include "ui/tiles.h"
#include "theme.h"
#include <algorithm>
#include <cstdlib>

namespace app
{
	unsigned Tiles::ran = 0;

	void drawCard(Panel& p, int x, int y, int w, int h, int r)
	{
		p.shadow(x, y + 3, w, h, r, 12, theme.shade);
		p.round(x, y, w, h, r, theme.card, theme.cardLow);
		p.ring(x, y, w, h, r, 1, theme.line);
	}

	// where the button's name ends in a hint; npos: it has none
	static size_t keyEnd(const std::string& s) { return s.find("  "); }

	int hintWidth(Panel& p, const std::string& s, int size)
	{
		const size_t k = keyEnd(s);
		if (k == s.npos) return p.width(s, size);
		return std::max(size + 8, p.width(s.substr(0, k), size - 1, true) + 14) + 8 + p.width(s.substr(k + 2), size);
	}

	int drawHint(Panel& p, int x, int y, const std::string& s, int size, int w, int side)
	{
		while (size > 11 && hintWidth(p, s, size) > w) size--;
		const int all = std::min(w, hintWidth(p, s, size)), h = size + 8;
		if (side > 0) x += w - all;
		else if (!side) x += (w - all) / 2;
		const size_t k = keyEnd(s);
		if (k == s.npos) return p.label(x, y, s, size, all, theme.dim);
		const std::string key = s.substr(0, k);
		const int kw = std::max(h, p.width(key, size - 1, true) + 14);
		p.round(x, y - 1, kw, h, h / 2, fade(theme.ink, 34));
		p.label(x, y, key, size - 1, kw, theme.ink, true, 0);
		return p.label(x + kw + 8, y, s.substr(k + 2), size, all - kw - 8, theme.dim);
	}

	void drawHead(Panel& p, const std::string& title, const std::string& right)
	{
		int used = 0;
		if (!right.empty())
		{
			const bool back = right.compare(0, 3, "B  ") == 0;
			used = std::min(280, hintWidth(p, right, 16)) + (back ? 24 : 0);
			const int x = W - 16 - used;
			if (back)
			{
				p.round(x, 9, used, 38, 19, theme.card, theme.cardLow);
				p.ring(x, 9, used, 38, 19, 1, theme.line);
				p.back = {x - 12, 0, W - x + 12, HEAD_H};
			}
			drawHint(p, x + (back ? 12 : 0), 17, right, 16, used - (back ? 24 : 0), 1);
		}
		p.round(16, 16, 5, 25, 2, theme.accent, theme.accentLow);
		p.label(32, 11, title, 23, W - 64 - used, theme.ink, true);
	}

	// a tile's picture. Of one that can't be used, under a veil of the tile's own colour
	static void shown(Panel& p, const Tile& t, const SDL_Rect& r)
	{
		t.picture(p, r);
		if (t.off) p.fill(r.x, r.y, r.w, r.h, fade(mix(theme.card, theme.cardLow, .5f), 140));
	}

	void Tiles::draw(Panel& p) const
	{
		for (int i = 0; i < (int)all.size(); i++)
		{
			const Tile& t = all[i];
			SDL_Rect r = t.r;
			const bool down = i == under, big = t.tint.a > 0;
			const int radius = t.small ? 12 : 14;
			SDL_Color ink = theme.ink, dim = theme.dim, sign = theme.accent;
			if (down) r.y += 2;
			else p.shadow(r.x, r.y + 3, r.w, r.h, radius, t.small ? 8 : 12, theme.shade);
			if (big)
			{
				p.round(r.x, r.y, r.w, r.h, radius, mix(t.tint, tint::INK, down ? .0f : .12f), mix(t.tint, {0, 0, 0, 255}, down ? .34f : .22f));
				p.ring(r.x, r.y, r.w, r.h, radius, 1, {255, 255, 255, 46});
				ink = sign = tint::INK;
				dim = tint::DIM;
			}
			else if (t.main && !t.off)
			{
				p.round(r.x, r.y, r.w, r.h, radius, down ? theme.accentLow : theme.accent, theme.accentLow);
				ink = dim = sign = theme.onAccent;
			}
			else if (t.on)
			{
				p.round(r.x, r.y, r.w, r.h, radius, mix(theme.card, theme.accent, .22f), mix(theme.cardLow, theme.accent, .16f));
				p.ring(r.x, r.y, r.w, r.h, radius, 3, theme.accent);
				dim = theme.ink;
			}
			else
			{
				p.round(r.x, r.y, r.w, r.h, radius, down ? theme.focus : theme.card, theme.cardLow);
				p.ring(r.x, r.y, r.w, r.h, radius, 1, theme.line);
			}
			if (t.off) { ink = theme.faint; dim = theme.dim; sign = theme.faint; }
			// the chosen one by an edge of its own around it, not by its colour alone
			if (i == chosen) p.ring(r.x - 5, r.y - 5, r.w + 10, r.h + 10, radius + 5, 3, theme.ink);

			if (big && r.h >= 120)
			{
				p.clip(r.x, r.y, r.w, r.h);
				const int size = std::min(r.h - 34, 150);
				if (t.picture) t.picture(p, {r.x + r.w - size + 6, r.y + r.h - size + 2, size, size});
				else p.icon(t.icon, r.x + r.w - 108, r.y + r.h - 106, 96, {255, 255, 255, 120});
				p.unclip();
				p.label(r.x + 18, r.y + 12, t.title, t.size, r.w - 36, ink, true);
				if (!t.sub.empty()) p.label(r.x + 18, r.y + 14 + t.size * 3 / 2, t.sub, 16, r.w - 36, dim);
				continue;
			}
			if (t.small)
			{
				if (t.icon == Icon::None && !t.picture) { p.label(r.x + 6, r.y + (r.h - t.size * 3 / 2) / 2, t.title, t.size, r.w - 12, ink, true, 0); continue; }
				const int words = t.title.empty() ? 0 : 26, s = t.picture ? std::min(r.w - 12, r.h - words - 10) : 26, y = r.y + (r.h - s - words) / 2;
				if (t.picture) shown(p, t, {r.x + (r.w - s) / 2, y, s, s});
				else p.icon(t.icon, r.x + (r.w - s) / 2, y, s, sign);
				if (words) p.label(r.x + 5, y + s + 5, t.title, 14, r.w - 10, ink, true, 0);
				continue;
			}
			int x = r.x + 8, w = r.w - 16;
			const bool aside = t.icon != Icon::None || t.picture;
			if (t.picture)
			{
				const int s = std::min(52, r.h - 12);
				shown(p, t, {r.x + 10, r.y + (r.h - s) / 2, s, s});
				x = r.x + 18 + s;
				w = r.x + r.w - 12 - x;
			}
			else if (aside)
			{
				const int s = std::min(44, r.h - 20);
				p.round(r.x + 14, r.y + (r.h - s) / 2, s, s, s / 2, fade(sign, big ? 46 : 34));
				p.icon(t.icon, r.x + 14 + (s - 26) / 2, r.y + (r.h - 26) / 2, 26, sign);
				x = r.x + 26 + s;
				w = r.x + r.w - 14 - x;
			}
			if (t.toggle >= 0)
			{
				const int tx = r.x + r.w - 66, ty = r.y + r.h / 2 - 14;
				p.round(tx, ty, 50, 28, 14, t.toggle ? theme.accent : fade(theme.ink, 50));
				p.disc(tx + (t.toggle ? 36 : 14), ty + 14, 10, t.toggle ? theme.onAccent : theme.ink);
				w -= 62;
				if (t.icon == Icon::None && !aside) { x += 6; w -= 6; }
			}
			const int side = aside || t.toggle >= 0 ? -1 : 0, lines = t.size * 3 / 2 + (t.sub.empty() ? 0 : 24), y = r.y + (r.h - lines) / 2;
			p.label(x, y, t.title, t.size, w, ink, true, side);
			if (!t.sub.empty()) p.label(x, y + t.size * 3 / 2, t.sub, 16, w, dim, false, side);
		}
	}

	int Tiles::at(int x, int y) const
	{
		for (int i = 0; i < (int)all.size(); i++)
			if (const SDL_Rect& r = all[i].r; x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return i;
		return -1;
	}

	void Tiles::run(int i)
	{
		const auto f = all[i].act;	// (it may make the tiles anew)
		if (!all[i].off) ran++;
		if (f) f();
	}

	bool Tiles::press(Button b)
	{
		if (all.empty()) return false;
		if (b == Button::A) { run(chosen); return true; }
		const int dx = b == Button::Left ? -1 : b == Button::Right ? 1 : 0, dy = b == Button::Up ? -1 : b == Button::Down ? 1 : 0;
		if (!dx && !dy) return false;
		// the nearest one that way, one in line with it before one aside
		const SDL_Rect& from = all[chosen].r;
		const int cx = from.x + from.w / 2, cy = from.y + from.h / 2;
		int best = -1, cost = 0;
		for (int i = 0; i < (int)all.size(); i++)
		{
			const SDL_Rect& r = all[i].r;
			const int ahead = dx ? (dx > 0 ? r.x - (from.x + from.w) : from.x - (r.x + r.w)) : dy > 0 ? r.y - (from.y + from.h) : from.y - (r.y + r.h);
			if (i == chosen || ahead < 0) continue;
			const int aside = dx ? std::abs(r.y + r.h / 2 - cy) : std::abs(r.x + r.w / 2 - cx);
			const int now = ahead * 3 + aside;
			if (best < 0 || now < cost) { best = i; cost = now; }
		}
		if (best >= 0) chosen = best;
		return true;
	}

	bool Tiles::pointer(Pointer::Kind k, int x, int y)
	{
		const int i = at(x, y), before = under;
		if (k == Pointer::Down) under = i;
		else if (k == Pointer::Move) { if (i != under) under = -1; }
		else
		{
			under = -1;
			if (k == Pointer::Up && before >= 0 && i == before) { chosen = i; run(i); }
		}
		return under != before;
	}
}
