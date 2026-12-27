# No install target. Loading the module is an explicit, per-process choice.
CC ?= cc
CXX ?= c++
PKG_CONFIG ?= pkg-config
CFLAGS ?= -Os
CXXFLAGS ?= -O2
WARN = -Wall -Wextra
C = $(CC) -std=gnu11 $(CPPFLAGS) -Isrc -Iexamples $(CFLAGS) $(WARN)
GTK = gtk+-3.0 gdk-x11-3.0
MODULE = src/module.c src/viewport.c src/widgets.c src/pan.c src/hints.c
HEADERS = src/viewport.h src/widgets.h src/pan.h src/hints.h
LIB = libpadtouch.so
RUN = env -u GTK3_MODULES GDK_BACKEND=x11 GTK_MODULES="$(CURDIR)/$(LIB)"

.PHONY: all check test test-core test-ui test-editor test-terminal demo demo-editor clean
all: $(LIB) build/demo-form

build:
	mkdir -p $@

$(LIB): $(MODULE) $(HEADERS) Makefile
	$(C) -fPIC -fvisibility=hidden -shared $(shell $(PKG_CONFIG) --cflags $(GTK)) $(MODULE) -o $@ $(LDFLAGS) $(shell $(PKG_CONFIG) --libs $(GTK)) -ldl -lm $(LDLIBS)

build/demo-form: examples/demo-form.c examples/probe.h Makefile | build
	$(C) $(shell $(PKG_CONFIG) --cflags $(GTK)) $< -o $@ $(LDFLAGS) $(shell $(PKG_CONFIG) --libs $(GTK)) $(LDLIBS)

build/motion: tests/motion.cpp pad-motion.h tests/check.h Makefile | build
	$(CXX) $(CPPFLAGS) -I. $(CXXFLAGS) $(WARN) -std=c++17 $< -o $@ $(LDFLAGS) $(LDLIBS)

build/pan: tests/pan.c src/pan.c src/pan.h tests/check.h Makefile | build
	$(C) $< src/pan.c -o $@ $(LDFLAGS) -lm $(LDLIBS)

build/hints: tests/hints.c src/hints.c src/hints.h examples/probe.h tests/check.h Makefile | build
	$(C) -UPADTOUCH_DEFAULT_SOCKET $(shell $(PKG_CONFIG) --cflags glib-2.0) $< src/hints.c -o $@ $(LDFLAGS) $(shell $(PKG_CONFIG) --libs glib-2.0) $(LDLIBS)

test-core: build/motion build/pan
	./build/motion
	./build/pan

test: all test-core build/hints
	./build/hints

build/editor: EXTRA = geany
build/terminal: EXTRA = vte-2.91
build/ui build/editor build/terminal: build/%: tests/%.c tests/display.h tests/check.h examples/probe.h Makefile | build
	$(C) $(shell $(PKG_CONFIG) --cflags $(GTK) $(EXTRA)) $< -o $@ $(LDFLAGS) $(shell $(PKG_CONFIG) --libs $(GTK) $(EXTRA)) $(LDLIBS)

test-ui test-editor test-terminal: test-%: build/% $(LIB)
	$(RUN) ./$<

# Each test window needs focus. Run these in sequence even with make -j.
check: test
	$(MAKE) test-ui
	$(MAKE) test-editor
	$(MAKE) test-terminal

demo: all
	$(RUN) ./build/demo-form

demo-editor: $(LIB)
	$(RUN) sh examples/try-editor.sh

clean:
	$(RM) $(LIB) build/motion build/pan build/hints build/demo-form build/ui build/editor build/terminal
