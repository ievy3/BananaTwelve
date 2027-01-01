// Banana Twelve, a board game of twelve cells, on the two panels of the RG DS / RG DS Plus, for BananaOS. This file is the shell (SDL, the panels,
// the event loop), after BananaChess's and Twinana's; app.cpp is what the screens share, screens/ the screens, game/ the rules,
// ai/ the computer that plays them. The device parts follow github.com/tonywei92/banana-os-app-dev-guide.
//
// On a computer: arrows, Enter (A), Esc (B), x, y, q (L), e (R), s (Start), Tab (Select), f (F); the mouse on the bottom
// window is the finger. APP_PANEL=1024x768 gives the RG DS Plus's size, APP_SCRIPT a file of steps to run by itself (tests):
// wait <ms>, press <button>, hold <button> <ms>, tap <x> <y>, drag <x> <y> <x> <y>, down/move/up <x> <y>, shot <name>, lid, open, wake, quit, leave (F + Start),
// page <home, records, rules, puzzles, settings, language, about>: there at once, for what isn't about the way there.
#include "app.h"
#include "applog.h"
#include "lang.h"
#include "game/puzzles.h"
#include "levels.h"
#include "sleepwatch.h"
#include "version.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <malloc.h>
#include <sstream>
#include <unistd.h>

using namespace app;

namespace
{
	// the app's own files: beside the program on the handheld, in the project on a computer (tools/wsl-run.sh)
	std::string assets(const char* kind)
	{
		if (const char* e = getenv("APP_ASSETS")) return std::string(e) + "/" + kind;
		std::string d;
		if (char* base = SDL_GetBasePath()) { d = std::string(base) + "../share/" + APP_ID + "/" + kind; SDL_free(base); }
		return d;
	}

	struct Script
	{
		std::vector<std::vector<std::string>> steps;
		size_t at = 0;
		Uint32 until = 0;
		std::string out = ".";
		void load(const char* path)
		{
			std::ifstream in(path);
			std::string l;
			while (std::getline(in, l))
			{
				std::istringstream s(l);
				std::vector<std::string> w;
				for (std::string x; s >> x;) w.push_back(x);
				if (!w.empty() && w[0][0] != '#') steps.push_back(w);
			}
			if (const char* o = getenv("APP_SHOTS")) out = o;
		}
		bool active() const { return at < steps.size(); }
		static std::unique_ptr<Screen> page(App& a, const std::string& n)
		{
			const struct { const char* name; std::unique_ptr<Screen> (*make)(App&); } PAGES[] = {{"home", homeScreen}, {"records", recordsScreen}, {"rules", rulesScreen}, {"settings", settingsScreen}, {"puzzles", puzzlesScreen}, {"language", languageScreen}, {"about", aboutScreen}};
			for (auto& p : PAGES)
				if (n == p.name) return p.make(a);
			logf("script: no page %s", n.c_str());
			return nullptr;
		}
		static Button named(const std::string& n)
		{
			for (int i = 1; i <= (int)Button::Right; i++)
				if (n == buttonName((Button)i)) return (Button)i;
			return Button::None;
		}
		void run(App& a, Panel& top, Panel& bottom)
		{
			while (active() && SDL_GetTicks() >= until)
			{
				auto w = steps[at++];
				w.resize(6);
				auto f = [&](int i, int size) { return (float)atof(w[i].c_str()) / size; };
				logf("script: %s %s %s", w[0].c_str(), w[1].c_str(), w[2].c_str());
				if (w[0] == "wait") until = SDL_GetTicks() + atoi(w[1].c_str());
				else if (w[0] == "press") { a.press(named(w[1]), true); a.press(named(w[1]), false); until = SDL_GetTicks() + 60; }
				else if (w[0] == "hold") { a.press(named(w[1]), true); steps.insert(steps.begin() + at, {{"wait", w[2]}, {"release", w[1]}}); }
				else if (w[0] == "release") a.press(named(w[1]), false);
				else if (w[0] == "tap") { a.pointer(Pointer::Down, f(1, W), f(2, H)); a.pointer(Pointer::Up, f(1, W), f(2, H)); until = SDL_GetTicks() + 60; }
				else if (w[0] == "down" || w[0] == "move" || w[0] == "up") a.pointer(w[0] == "down" ? Pointer::Down : w[0] == "up" ? Pointer::Up : Pointer::Move, f(1, W), f(2, H));
				else if (w[0] == "drag")
				{
					a.pointer(Pointer::Down, f(1, W), f(2, H));
					for (int i = 1; i <= 8; i++)
					{
						SDL_Delay(10);
						a.pointer(Pointer::Move, f(1, W) + (f(3, W) - f(1, W)) * i / 8, f(2, H) + (f(4, H) - f(2, H)) * i / 8);
					}
					a.pointer(Pointer::Up, f(3, W), f(4, H));
				}
				else if (w[0] == "shot")
				{
					top.shot = out + "/" + w[1] + "-top.bmp";
					bottom.shot = out + "/" + w[1] + "-bottom.bmp";
					a.refresh();
					until = SDL_GetTicks() + 1;
				}
				else if (w[0] == "lid") a.lid(true);
				else if (w[0] == "open") a.lid(false);
				else if (w[0] == "wake") a.woke();
				else if (w[0] == "quit" || w[0] == "leave") a.quit = true;
				else if (w[0] == "page") a.go(page(a, w[1]));
#ifdef APP_TEST_HOOKS
				// await <found or ready>: until the new version is that far, however busy the computer is
				else if (w[0] == "await") { if (a.updater.state() != (w[1] == "found" ? Updater::Found : Updater::Ready)) { at--; until = SDL_GetTicks() + 200; } }
				// room <size> <width> <lines> <bold: 0 or 1> <English line>: has it room there, in this language? (the log says when not.) After a "/": what's in place of {1}
				else if (w[0] == "room")
				{
					std::string en, in = "0.10.12";
					bool line = true;
					for (size_t i = 5; i < steps[at - 1].size(); i++)
					{
						const std::string& x = steps[at - 1][i];
						if (x == "/") { line = false; in.clear(); continue; }
						std::string& to = line ? en : in;
						to += (to.empty() ? "" : " ") + x;
					}
					const int size = atoi(w[1].c_str()), width = atoi(w[2].c_str()), lines = atoi(w[3].c_str());
					const std::string said = tr(en.c_str(), tr(in.c_str()), "60");
					if (lines < 2) top.sized(said, size, width, w[4] == "1");
					else for (auto& l : top.wrap(said, size, width, lines, w[4] == "1")) top.sized(l, size, width, w[4] == "1");
				}
#endif
				else logf("script: ? %s", w[0].c_str());
			}
		}
	};
}

int main()
{
	// what's freed goes back to the system instead of staying with the heap: there's 1 GB for everything, and no swap
	mallopt(M_MMAP_THRESHOLD, 256 << 10);
	mallopt(M_ARENA_MAX, 2);
	const std::string state = stateDir();
	openLog(state);
	installCrashHandler(state);
	logf("%s %s (%s), state %s", APP, VERSION, COMMIT, state.c_str());
	httpInit();

	SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) < 0 || TTF_Init() < 0)
	{
		logf("SDL: %s", SDL_GetError());
		return 1;
	}
	const Uint32 evTouch = SDL_RegisterEvents(4), evLid = evTouch + 1, evWake = evTouch + 2, evDone = evTouch + 3;

	// Each panel is an SDL display on the handheld; elsewhere two windows stand in. BananaOS's launchers make the top one
	// (DSI-2) display 0; its name is looked at for a start without them.
	const char* driver = SDL_GetCurrentVideoDriver();
	const bool handheld = !strcmp(driver, "KMSDRM");
	const int displays = SDL_GetNumVideoDisplays();
	int topDisplay = 0;
	const char* topEnv = getenv("BANANA_TOP");
	const std::string connector = topEnv && *topEnv ? topEnv : "DSI-2";
	for (int i = 0; i < displays; i++)
	{
		const char* name = SDL_GetDisplayName(i);
		logf("display %d of %s: %s", i, driver, name ? name : "?");
		if (handheld && name && strstr(name, connector.c_str())) topDisplay = i;
	}
	SDL_Window *topWin = nullptr, *bottomWin = nullptr;
	if (handheld)
	{
		if (displays < 2) { logf("only %d display: this app needs both panels", displays); return 1; }
		const int other = topDisplay == 0 ? 1 : 0;
		topWin = SDL_CreateWindow("top", SDL_WINDOWPOS_UNDEFINED_DISPLAY(topDisplay), SDL_WINDOWPOS_UNDEFINED_DISPLAY(topDisplay), W, H, SDL_WINDOW_FULLSCREEN_DESKTOP);
		bottomWin = SDL_CreateWindow("bottom", SDL_WINDOWPOS_UNDEFINED_DISPLAY(other), SDL_WINDOWPOS_UNDEFINED_DISPLAY(other), W, H, SDL_WINDOW_FULLSCREEN_DESKTOP);
	}
	else
	{
		int w = W, h = H;
		if (const char* e = getenv("APP_PANEL")) sscanf(e, "%dx%d", &w, &h);
		topWin = SDL_CreateWindow((std::string(APP) + " (top)").c_str(), 60, 40, w, h, 0);
		bottomWin = SDL_CreateWindow((std::string(APP) + " (bottom)").c_str(), 60, 80 + h, w, h, 0);
	}
	Fonts fonts;
	const char* fontDir = getenv("APP_FONTS");
	fonts.init(fontDir ? fontDir : assets("fonts"));
	findLanguages(assets("lang"), state + "/lang");
	Panel top, bottom;
	if (!topWin || !bottomWin || !top.init(topWin, &fonts, 0, false) || !bottom.init(bottomWin, &fonts, 1, false))
	{
		logf("window: %s", SDL_GetError());
		return 1;
	}
	if (!fonts.get(0, 16)) return 1;	// (no letters at all: the log says which file)

	BottomTouch touch;
	const char* touchEnv = getenv("BANANA_TOUCH");
	const bool ownTouch = handheld && touch.start(touchEnv && *touchEnv ? touchEnv : "fe5e0000.i2c", [evTouch](Pointer p) {
		SDL_Event e = {};
		e.type = evTouch;
		e.user.code = p.kind;
		e.user.data1 = (void*)(intptr_t)std::lround(p.x * 100000);
		e.user.data2 = (void*)(intptr_t)std::lround(p.y * 100000);
		SDL_PushEvent(&e);
	});
	if (ownTouch) SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	if (handheld) SDL_ShowCursor(SDL_DISABLE);
	logf("touch: %s", ownTouch ? "the bottom touchscreen" : "none; the mouse on the bottom window stands in");

	SleepWatch sleep;
	sleep.start([evLid](bool closed) { SDL_Event e = {}; e.type = evLid; e.user.code = closed; SDL_PushEvent(&e); },
		[evWake] { SDL_Event e = {}; e.type = evWake; SDL_PushEvent(&e); });

	int left = 0;
	bool restart = false;
	{
		BottomPanel light;
		light.init();
		App a(top, bottom, evDone);
		// (all of them are tried, so that the log names each that's missing)
		bool whole = true;
		auto need = [&](const char* what, bool there) { if (!there) logf("the app ends: its %s are missing or broken, in %s", what, assets("").c_str()); whole &= there; };
		need("icons or logo", top.loadIcons(assets("icons"), assets("logo")) && bottom.loadIcons(assets("icons"), assets("logo")));
		need("pieces or faces", top.loadPictures(assets("pieces"), assets("faces")) && bottom.loadPictures(assets("pieces"), assets("faces")));
		need("puzzles", loadPuzzles(assets("puzzles")));
		if (!whole) return 1;
		a.start(state);
		Input input;
		Script script;
		if (const char* f = getenv("APP_SCRIPT")) script.load(f);

		// KMSDRM drops the first pictures presented after a start and after a wake, so both panels are drawn again every
		// 100 ms for a while then, and every 2 s at any time
		Uint32 freshUntil = SDL_GetTicks() + 8000, refreshedAt = 0;
		bool fHeld = false;
		while (!a.quit)
		{
			Uint32 t = SDL_GetTicks();
			int wait = std::min(a.waitMs(), t < freshUntil ? 100 : 1000);
			if (script.active()) wait = std::min(wait, 20);
			SDL_Event e;
			bool got = wait > 0 ? SDL_WaitEventTimeout(&e, wait) : SDL_PollEvent(&e);
			while (got)
			{
				if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) a.quit = true;
				else if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_EXPOSED || e.window.event == SDL_WINDOWEVENT_SHOWN))
					freshUntil = std::max(freshUntil, SDL_GetTicks() + 500);
				else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) input.hotplug(e);
				else if (e.type == evDone) { const std::unique_ptr<Jobs::Done> d((Jobs::Done*)e.user.data1); a.done(*d); }
				else if (e.type == evLid) { logf("lid %s", e.user.code ? "closed" : "open"); a.lid(e.user.code != 0); }
				else if (e.type == evWake) { logf("wake"); a.woke(); a.lid(sleep.lidClosed()); freshUntil = SDL_GetTicks() + 2000; }
				else if (e.type == evTouch) a.pointer((Pointer::Kind)e.user.code, (intptr_t)e.user.data1 / 100000.f, (intptr_t)e.user.data2 / 100000.f);
				else if (!ownTouch && (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEMOTION))
				{
					const bool move = e.type == SDL_MOUSEMOTION;
					if ((move ? e.motion.windowID : e.button.windowID) == SDL_GetWindowID(bottomWin) && (!move || (e.motion.state & SDL_BUTTON_LMASK)))
					{
						int w = W, h = H;
						SDL_GetWindowSize(bottomWin, &w, &h);
						a.pointer(move ? Pointer::Move : e.type == SDL_MOUSEBUTTONDOWN ? Pointer::Down : Pointer::Up,
							(move ? e.motion.x : e.button.x) / (float)w, (move ? e.motion.y : e.button.y) / (float)h);
					}
				}
				else if (Input::Press p = input.translate(e); p.button != Button::None)
				{
					logf("input: %s %s", buttonName(p.button), p.down ? "down" : "up");
					// F belongs to BananaOS too (with the volume keys: brightness): alone it does nothing here
					if (p.button == Button::F) fHeld = p.down;
					else if (fHeld && p.down && p.button == Button::Start) a.quit = true;
					else a.press(p.button, p.down);
				}
				got = SDL_PollEvent(&e);
			}
			if (script.active()) script.run(a, top, bottom);
			a.tick();
			t = SDL_GetTicks();
			if (t - refreshedAt >= (t < freshUntil ? 100u : 2000u)) { refreshedAt = t; a.refresh(); }
			a.draw();
		}

		logf("quit");
		// each is told to end and notices within a second. Not waited for longer: a dead Wi-Fi must not hold the menu
		a.end();
		restart = a.restart;
		light.set(true);
		for (int i = 0; i < 150 && Jobs::running(); i++) SDL_Delay(10);
		left = Jobs::running();
	}
	touch.stop();
	sleep.stop();
	top.close();
	bottom.close();
	std::ifstream mem("/proc/self/status");
	for (std::string l; std::getline(mem, l);)
		if (l.compare(0, 6, "VmHWM:") == 0) logf("memory at its most: %s", l.c_str() + 7);
	logf("bye (%d threads left)", left);
	// (a thread still in a network call would find its libraries taken down under it by a normal exit)
	const int status = restart ? 75 : 0;	// (packaging/run.sh begins again then)
	if (left) _exit(status);
	SDL_Quit();
	return status;
}
