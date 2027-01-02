#include "app.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "net/address.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <sys/random.h>

namespace app
{
	App::App(Panel& t, Panel& b, Uint32 ed) : top(t), bottom(b), evDone(ed) {}

	void App::start(const std::string& dir)
	{
		if (getrandom(&seed, sizeof seed, GRND_NONBLOCK) != (ssize_t)sizeof seed) seed = (uint64_t)time(nullptr) ^ (uint64_t)bootMs() << 20;
		store.load(dir);
		records.load(dir);
		setTheme(store.set.light);
		speak();
		wifi = !localAddress().empty();
		logf("wifi: %s", wifi ? "connected" : "no address yet");
		wifiAt = bootMs() + 2000;
		sounds.level(store.set.sounds);
		fetching.start(evDone);
		std::string program;
		if (char* base = SDL_GetBasePath()) { program = base; SDL_free(base); }
#ifdef APP_TEST_HOOKS
		if (const char* e = getenv("APP_TEST_PROGRAM")) program = e;
		if (const char* e = getenv("APP_TEST_SEED")) seed = strtoull(e, nullptr, 10);
#endif
		updater.start(program, &fetching, [this](const std::string& s, int ms) { toast(s, ms); }, [this] { refresh(); });
		screen = homeScreen(*this);
	}

	uint64_t App::dice()
	{
		seed += 0x9e3779b97f4a7c15ull;
		uint64_t x = seed;
		x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9ull;
		x = (x ^ x >> 27) * 0x94d049bb133111ebull;
		return x ^ x >> 31;
	}

	void App::end()
	{
		thinker.cancel();
		next.reset();
		screen.reset();
		fetching.stop();
		errands.finish();
		sounds.close();
		if (drawn.n) logf("drawing: %d times, %.1f ms on average, %.1f at most", drawn.n, drawn.all / 1000.0 / drawn.n, drawn.most / 1000.0);
	}

	void App::speak()
	{
		const std::string code = useLanguage(store.set.text);
		top.shapesFor(code);
		bottom.shapesFor(code);
	}

	void App::settle()
	{
		while (next)
		{
			auto to = std::move(next);
			screen = std::move(to);
			held = Button::None;
			deaf = true;
			backDown = false;
			turnedAt = bootMs();
			warned = false;
			refresh();
		}
	}

	void App::press(Button b, bool down)
	{
		if (!down) { downs &= ~(1u << (int)b); if (b == held) held = Button::None; return; }
		downs |= 1u << (int)b;
		const bool arrow = b == Button::Up || b == Button::Down || b == Button::Left || b == Button::Right;
		held = arrow ? b : Button::None;
		heldAt = repeatAt = bootMs();
		sound(b == Button::A || b == Button::X || b == Button::Y || b == Button::Start ? Sounds::Choose : b == Button::B ? Sounds::Back : Sounds::Move);
		screen->press(b);
		bottom.dirty = true;
		settle();
		play();
	}

	void App::pointer(Pointer::Kind kind, float x, float y)
	{
		if (kind == Pointer::Down) deaf = false;
		if (deaf) return;
		const int px = (int)(x * W), py = (int)(y * H);
		// the way back at a page's top: as B
		const SDL_Rect& r = bottom.back;
		const bool on = px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h;
		if (kind == Pointer::Down) backDown = on;
		if (backDown)
		{
			if (kind != Pointer::Up) return;
			backDown = false;
			if (on) { press(Button::B, true); press(Button::B, false); }
			return;
		}
		const unsigned ran = Tiles::ran;
		if (screen->pointer(kind, px, py)) bottom.dirty = true;
		if (Tiles::ran != ran) sound(Sounds::Choose);
		settle();
		play();
	}

	void App::play()
	{
		sounds.play(heard);
		heard = Sounds::None;
	}

	void App::lid(bool closed)
	{
		if (shut != closed) screen->lid(closed);
		shut = closed;	// (with the handheld's lid sleep off the app goes on: only the drawing rests)
		held = Button::None;
		downs = 0;
		if (!closed) refresh();
		if (!closed && unsaid) unsaved();
	}

	void App::woke()
	{
		held = Button::None;
		downs = 0;
		wifiAt = 0;
		screen->woke();
		refresh();
	}

	void App::lookAtWifi()
	{
		const bool now = !localAddress().empty();
		if (now == wifi) return;
		logf("wifi: %s", now ? "connected" : "the address is gone");
		wifi = now;
		refresh();
	}

	void App::tick()
	{
		const int64_t now = bootMs();
		if (held != Button::None && now - heldAt >= 350 && now - repeatAt >= 75) { repeatAt = now; sound(Sounds::Move); screen->press(held); bottom.dirty = true; settle(); }
		if (now >= wifiAt) { wifiAt = now + 2000; lookAtWifi(); }
		if (toastUntil && now >= toastUntil) { toastUntil = 0; bottom.dirty = true; }
		if (thinker.poll()) settle();
		screen->tick(now);
		settle();
		updater.tick(now, store.set.updates, !screen->playing(), online());
		play();
		// what moves by itself
		if (shut) return;
		for (Panel* p : {&top, &bottom})
			if (p->again && SDL_GetTicks() - p->shownAt >= (Uint32)p->again) p->dirty = true;
	}

	int App::waitMs() const
	{
		if (!shut && (top.dirty || bottom.dirty)) return 0;
		const int64_t now = bootMs();
		// (with the lid shut nothing is drawn, so what a screen waits to draw never comes: only looked at now and then)
		int64_t wait = std::min<int64_t>(shut ? 250 : screen->waitMs(now), wifiAt - now);
		if (held != Button::None) wait = std::min<int64_t>(wait, 20);
		if (toastUntil) wait = std::min(wait, toastUntil - now);
		if (thinker.busy()) wait = std::min<int64_t>(wait, 15);
		for (const Panel* p : {&top, &bottom})
			if (p->again && !shut) wait = std::min<int64_t>(wait, std::max<int64_t>(p->again, 8));
		return (int)std::clamp<int64_t>(wait, 1, 1000);
	}

	void App::toast(const std::string& s, int ms)
	{
		toastText = s;
		if (!toastUntil) toastAt = bootMs();
		toastUntil = bootMs() + ms;
		bottom.dirty = true;
	}

	void App::save(std::function<bool()> f)
	{
		aside([this, f = std::move(f)] {
			if (f()) return;
			SDL_Event e = {};
			e.type = evDone;
			e.user.data1 = new Jobs::Done([this] { unsaved(); });
			if (SDL_PushEvent(&e) != 1) delete (Jobs::Done*)e.user.data1;
		});
	}

	void App::unsaved()
	{
		unsaid = shut;	// (it waits till somebody can see it)
		if (warned || shut) return;
		warned = true;
		logf("saving: failed");
		toast(tr("It can't be saved on the card."), 5000);
	}

	void App::draw()
	{
		if (shut) return;
		const int64_t now = bootMs();
		// another screen comes out of the ground's colour, rather than all at once
		auto appear = [&](Panel& p) {
			const float t = (now - turnedAt) / 130.f;
			if (t >= 1) return;
			p.fill(0, 0, W, H, fade(mix(theme.bg, theme.low, .5f), (int)(230 * (1 - t) * (1 - t))));
			p.again = 1;
		};
		const Uint64 began = SDL_GetPerformanceCounter();
		const bool any = top.dirty || bottom.dirty;
		if (top.dirty)
		{
			top.begin(theme.bg, theme.low);
			screen->drawTop(top);
			appear(top);
			top.present();
		}
		if (bottom.dirty)
		{
			bottom.begin(theme.bg, theme.low);
			screen->drawBottom(bottom);
			appear(bottom);
			if (toastUntil)
			{
				// (it comes up from below)
				const float t = std::min(1.f, (now - toastAt) / 160.f);
				if (t < 1) bottom.again = 1;
				const auto lines = bottom.wrap(toastText, 17, W - 110, 5);
				int w = 0, y = H - 40 - (int)lines.size() * 26 + (int)((1 - t) * (1 - t) * 40);
				const int h = 20 + (int)lines.size() * 26;
				for (auto& l : lines) w = std::max(w, std::min(W - 32, bottom.width(l, 17) + 74));
				const int x = (W - w) / 2;
				bottom.shadow(x, y + 5, w, h, 16, 22, {0, 0, 0, 150});
				// (light on dark by day, dark on light at night: it stands out from everything else)
				bottom.round(x, y, w, h, 16, theme.light ? SDL_Color{58, 38, 80, 255} : theme.ink);
				const SDL_Color ink = theme.light ? SDL_Color{250, 247, 238, 255} : SDL_Color{40, 26, 56, 255};
				bottom.icon(Icon::Info, x + 16, y + (h - 26) / 2, 26, theme.light ? SDL_Color{250, 208, 80, 255} : SDL_Color{104, 62, 140, 255});
				y += 8;
				for (auto& l : lines) { bottom.label(x + 54, y, l, 17, w - 70, ink); y += 26; }
			}
			bottom.present();
		}
		if (any)
		{
			const int us = (int)((SDL_GetPerformanceCounter() - began) * 1000000 / SDL_GetPerformanceFrequency());
			drawn.n++;
			drawn.all += us;
			drawn.most = std::max(drawn.most, us);
		}
	}
}
