#include "net/address.h"
#include <arpa/inet.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <ifaddrs.h>
#include <net/if.h>

namespace app
{
	std::string localAddress()
	{
#ifdef APP_TEST_HOOKS
		if (const char* e = getenv("APP_TEST_ADDRESS"))	// (a file with the address in it, or nothing)
		{
			std::ifstream f(e);
			std::string s;
			std::getline(f, s);
			return s;
		}
#endif
		ifaddrs* all = nullptr;
		if (getifaddrs(&all)) return "";
		std::string found;
		for (ifaddrs* a = all; a; a = a->ifa_next)
		{
			if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET || !(a->ifa_flags & IFF_RUNNING) || (a->ifa_flags & IFF_LOOPBACK)) continue;
			const bool wireless = !strncmp(a->ifa_name, "wl", 2);
			if (!found.empty() && !wireless) continue;
			char s[INET_ADDRSTRLEN] = "";
			inet_ntop(AF_INET, &((sockaddr_in*)a->ifa_addr)->sin_addr, s, sizeof s);
			if (!strncmp(s, "169.254.", 8)) continue;	// (made up by the handheld itself: nobody gave it one)
			found = s;
			if (wireless) break;
		}
		freeifaddrs(all);
		return found;
	}
}
