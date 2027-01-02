#pragma once
#include <string>

namespace app
{
	// What the app remembers, in plain text in its state folder (kept through updates): settings.conf.
	struct Settings
	{
		std::string sounds;	// "on", "quiet", "off"; "": as BananaOS's own menu has them
		bool updates = true;	// a new version is looked for and fetched by itself
		std::string text;	// the app's own language (lang.h): "ko"...; "": the handheld's
		bool light = false;	// the colours: light or dark
		bool odds = true;	// the bar that shows who stands better
		bool warn = true;	// it's said when the own chief could be taken
		bool fast = false;	// pieces and the computer take less time
		// what was chosen last for a new game
		int level = 2;	// the computer's: 1..5
		int rule = 2;	// a Rule of game/rules.h: 0 Classic, 1 Open, 2 Fair
		int first = 1;	// who begins: 0 me, 1 either, 2 the other one
		int clock = 0;	// 0: no limit, 1: 90 seconds a move, 2: 30
	};
	class Store
	{
	public:
		void load(const std::string& dir);
		void save() const;
		const std::string& folder() const { return dir; }
		Settings set;

	private:
		std::string dir;
	};
	bool writeWhole(const std::string& path, const std::string& text, int mode = 0644);	// the old file or the new one, never half
	bool removeWhole(const std::string& path);	// true: it's gone, and stays so when the power is cut
}
