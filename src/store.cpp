#include "store.h"
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <unistd.h>

namespace app
{
	// the card has no journal: a new name, or one that's gone, is only safe once its folder is written too
	static void syncFolderOf(const std::string& path)
	{
		const int fd = open(path.substr(0, path.rfind('/') + 1).c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (fd < 0) return;
		fsync(fd);
		close(fd);
	}

	bool removeWhole(const std::string& path)
	{
		if (unlink(path.c_str()) != 0) return errno == ENOENT;
		syncFolderOf(path);
		return true;
	}

	bool writeWhole(const std::string& path, const std::string& text, int mode)
	{
		std::string tmp = path + ".new";
		int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
		if (fd < 0) return false;
		size_t done = 0;
		while (done < text.size())
		{
			ssize_t n = write(fd, text.data() + done, text.size() - done);
			if (n <= 0) break;
			done += n;
		}
		bool ok = done == text.size() && fsync(fd) == 0;
		close(fd);
		if (ok) ok = rename(tmp.c_str(), path.c_str()) == 0;
		if (ok) syncFolderOf(path);
		else unlink(tmp.c_str());
		return ok;
	}

	// (what isn't one of those leaves it as it was)
	static void number(const std::string& v, int from, int to, int& out)
	{
		if (v.size() == 1 && v[0] >= '0' + from && v[0] <= '0' + to) out = v[0] - '0';
	}

	void Store::load(const std::string& d)
	{
		dir = d;
		std::ifstream in(dir + "/settings.conf");
		for (std::string l; std::getline(in, l);)
		{
			if (!l.empty() && l.back() == '\r') l.pop_back();
			const size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			if (k == "text") set.text = v;
			else if (k == "sounds") set.sounds = v == "on" || v == "quiet" || v == "off" ? v : "";
			else if (k == "updates") set.updates = v != "off";
			else if (k == "theme") set.light = v == "light";
			else if (k == "odds") set.odds = v != "off";
			else if (k == "warn") set.warn = v != "off";
			else if (k == "fast") set.fast = v == "on";
			else if (k == "level") number(v, 1, 5, set.level);
			else if (k == "rule") number(v, 0, 2, set.rule);
			else if (k == "peels") { if (v == "off") set.rule = 0; }	// (0.1.0's switch. On was how it came: that's no choice of anyone's)
			else if (k == "first") number(v, 0, 2, set.first);
			else if (k == "clock") number(v, 0, 2, set.clock);
		}
	}

	bool Store::save() const
	{
		auto on = [](bool b) { return b ? "on" : "off"; };
		return writeWhole(dir + "/settings.conf", "text=" + set.text + "\ntheme=" + (set.light ? "light" : "dark") + "\nsounds=" + set.sounds + "\nupdates=" + on(set.updates) + "\nodds=" + on(set.odds) + "\nfast=" + on(set.fast)
			+ "\nwarn=" + on(set.warn) + "\nlevel=" + std::to_string(set.level) + "\nrule=" + std::to_string(set.rule) + "\nfirst=" + std::to_string(set.first) + "\nclock=" + std::to_string(set.clock) + "\n");
	}
}
