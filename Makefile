# make ARCH=amd64 (this computer) or ARCH=arm64 (the handheld), after tools/setup-build.sh. Run it in WSL/Ubuntu 24.04.
#   make        the app
#   make test   the tests, which need no window
#   make puzzles  the program that finds the puzzles: tools/wsl-run.sh puzzles runs it
include packaging/names.sh
ARCH ?= amd64
ENV_DIR ?= $(HOME)/.cache/banana-twelve
OUT ?= $(ENV_DIR)/obj-$(ARCH)
VERSION := $(shell cat VERSION)
COMMIT := $(shell git describe --always --dirty --exclude='*' 2>/dev/null || echo local)
ifeq ($(ARCH),arm64)
TRIPLET = aarch64-linux-gnu
CXX = aarch64-linux-gnu-g++
TUNE = -mcpu=cortex-a55
else
TRIPLET = x86_64-linux-gnu
CXX = g++
# what tests need (a computer that plays the same every time, a stand-in server), on this computer only: never in the handheld's build
TUNE = -DAPP_TEST_HOOKS
endif
ROOT = $(ENV_DIR)/$(ARCH)
CPPFLAGS = -Isrc -Ithird_party -I$(ROOT)/usr/include/SDL2 -I$(ROOT)/usr/include/$(TRIPLET) -I$(OUT)/inc
CXXFLAGS = -std=c++17 -O2 -g $(TUNE) $(SANITIZE) -Wall -Wextra -MMD -MP -pthread
LDFLAGS = -L$(OUT) -L$(ROOT)/usr/lib/$(TRIPLET) -Wl,--allow-shlib-undefined $(SANITIZE) -pthread -rdynamic
LIBS = -lSDL2_ttf -lSDL2 -lcurl

SRC = $(wildcard src/*.cpp src/*/*.cpp)
OBJS = $(SRC:src/%.cpp=$(OUT)/%.o) $(OUT)/version.o
# what needs no window: all that the tests and the tools link
LOGIC = applog errands json lang ui/hand sha256 store theme touch update net/address net/http $(patsubst src/%.cpp,%,$(wildcard src/game/*.cpp src/ai/*.cpp))
TESTS = unit

all: $(OUT)/$(APP_ID)
test: $(TESTS:%=$(OUT)/test-%)
	for t in $^; do $$t || exit 1; done
puzzles: $(OUT)/puzzles

# curl's headers alone (its folder also holds the other architecture's C headers)
$(OUT)/inc/.stamp:
	mkdir -p $(OUT)/inc && ln -sfn $(ENV_DIR)/arm64/usr/include/aarch64-linux-gnu/curl $(OUT)/inc/curl && touch $@
# BananaOS's libcurl is used at run time. It's linked through an empty stand-in, so the binary asks for the functions by
# name only and not for the symbol versions of Ubuntu's build, which another build of libcurl doesn't have
$(OUT)/libcurl.so: Makefile
	mkdir -p $(OUT)
	for f in global_init easy_init easy_cleanup easy_reset easy_setopt easy_perform easy_strerror easy_getinfo slist_append slist_free_all; do \
		echo "void curl_$$f(void){}"; done | $(CXX:g++=gcc) -x c -shared -fPIC -Wl,-soname,libcurl.so.4 -o $@ -
# (written anew only when the commit is another one)
$(shell mkdir -p $(OUT); echo '$(COMMIT)' | cmp -s - $(OUT)/commit || echo '$(COMMIT)' > $(OUT)/commit)
$(OUT)/version.cpp: VERSION AUTHOR packaging/names.sh Makefile $(OUT)/commit
	mkdir -p $(OUT)
	printf '#include "version.h"\nnamespace app { const char* const APP = "%s"; const char* const APP_ID = "%s"; const char* const REPOSITORY = "%s"; const char* const VERSION = "%s"; const char* const COMMIT = "%s"; const char* const AUTHOR = "%s"; }\n' '$(APP)' '$(APP_ID)' '$(REPOSITORY)' '$(VERSION)' '$(COMMIT)' "$$(cat AUTHOR)" > $@
$(OUT)/version.o: $(OUT)/version.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/%.o: src/%.cpp $(OUT)/inc/.stamp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/t_%.o: tests/%.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/t_%.o: tools/%.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/$(APP_ID): $(OBJS) $(OUT)/libcurl.so
	$(CXX) $(OBJS) $(LDFLAGS) $(LIBS) -o $@
$(TESTS:%=$(OUT)/test-%): $(OUT)/test-%: $(OUT)/t_%.o
$(OUT)/puzzles: $(OUT)/t_make-puzzles.o
$(TESTS:%=$(OUT)/test-%) $(OUT)/puzzles: $(LOGIC:%=$(OUT)/%.o) $(OUT)/version.o $(OUT)/libcurl.so
	$(CXX) $(filter %.o,$^) $(LDFLAGS) -lcurl -o $@
.PHONY: all test puzzles
.SECONDARY:
-include $(wildcard $(OUT)/*.d $(OUT)/*/*.d)
