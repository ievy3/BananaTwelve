#pragma once

namespace app
{
	// Written into the build folder by the Makefile (version.cpp) from packaging/names.sh and VERSION: the app's names are in
	// that one script, for the program and its bundle both, and nowhere else.
	extern const char* const APP;	// "BananaTwelve": what's shown, and the bundle's folder
	extern const char* const APP_ID;	// "bananatwelve": the program, its state folder under $XDG_CONFIG_HOME, its folder in share
	extern const char* const REPOSITORY;	// where its releases are on GitHub, "user/name"; "": nowhere yet
	extern const char* const VERSION;
	extern const char* const COMMIT;
	extern const char* const AUTHOR;	// who made it, for the credits: from the file AUTHOR
}
