DOMAIN  = xfce4-custom-separator
VERSION := $(shell sed -n '1s/.*(\(.*\)).*/\1/p' debian/changelog)

CC        ?= gcc
CFLAGS    ?= -O2 -g
PREFIX    ?= /usr
LIBDIR    ?= $(shell pkg-config --variable=libdir libxfce4panel-2.0)
LOCALEDIR ?= $(PREFIX)/share/locale

PLUGIN_DIR  = $(LIBDIR)/xfce4/panel/plugins
DESKTOP_DIR = $(PREFIX)/share/xfce4/panel/plugins

PKGS  = gtk+-3.0 libxfce4panel-2.0 libxfce4util-1.0
FLAGS = -Wall -Wextra -Wno-unused-parameter -fPIC -Isrc \
        -DGETTEXT_PACKAGE=\"$(DOMAIN)\" -DLOCALEDIR=\"$(LOCALEDIR)\" \
        -DPACKAGE_VERSION=\"$(VERSION)\" $(shell pkg-config --cflags $(PKGS))
LIBS  = $(shell pkg-config --libs $(PKGS)) -lm

PLUGIN    = build/libcustom-separator.so
SOURCES   = src/separator-plugin.c src/separator-config.c
LANGUAGES = $(basename $(notdir $(wildcard po/*.po)))
CATALOGS  = $(LANGUAGES:%=build/locale/%/LC_MESSAGES/$(DOMAIN).mo)

all: $(PLUGIN) $(CATALOGS)

$(PLUGIN): $(SOURCES) src/separator-config.h debian/changelog
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(FLAGS) $(CFLAGS) -shared -o $@ $(SOURCES) $(LDFLAGS) $(LIBS)

build/locale/%/LC_MESSAGES/$(DOMAIN).mo: po/%.po
	@mkdir -p $(@D)
	msgfmt --check -o $@ $<

build/test-config: tests/test-config.c src/separator-config.c src/separator-config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(FLAGS) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS) $(LIBS)

build/test-plugin: tests/test-plugin.c src/separator-config.c src/separator-config.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(FLAGS) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS) $(LIBS) -lgmodule-2.0

# Config parser, needs no display
check-config: build/test-config
	./build/test-config

# The real plugin on a display server without a screen
check-plugin: build/test-plugin $(PLUGIN) $(CATALOGS)
	sh tests/run-headless.sh ./build/test-plugin $(abspath $(PLUGIN))

check: check-config check-plugin

install: all
	install -D -m 644 $(PLUGIN) $(DESTDIR)$(PLUGIN_DIR)/libcustom-separator.so
	install -D -m 644 data/custom-separator.desktop $(DESTDIR)$(DESKTOP_DIR)/custom-separator.desktop
	for lang in $(LANGUAGES); do \
		install -D -m 644 build/locale/$$lang/LC_MESSAGES/$(DOMAIN).mo \
			$(DESTDIR)$(LOCALEDIR)/$$lang/LC_MESSAGES/$(DOMAIN).mo || exit 1; \
	done

uninstall:
	rm -f $(DESTDIR)$(PLUGIN_DIR)/libcustom-separator.so
	rm -f $(DESTDIR)$(DESKTOP_DIR)/custom-separator.desktop
	rm -f $(LANGUAGES:%=$(DESTDIR)$(LOCALEDIR)/%/LC_MESSAGES/$(DOMAIN).mo)

# Refresh the translations after changing a text
update-po:
	xgettext --from-code=UTF-8 -k_ --no-location --package-name=$(DOMAIN) \
		-o po/$(DOMAIN).pot src/separator-plugin.c
	for lang in $(LANGUAGES); do msgmerge -q -U --backup=none po/$$lang.po po/$(DOMAIN).pot || exit 1; done

# dpkg-buildpackage always writes to the parent directory
deb:
	dpkg-buildpackage -us -uc -b
	@mkdir -p output
	mv ../$(DOMAIN)_$(VERSION)_*.deb ../$(DOMAIN)_$(VERSION)_*.buildinfo \
		../$(DOMAIN)_$(VERSION)_*.changes output/
	-mv ../$(DOMAIN)-dbgsym_$(VERSION)_*.ddeb output/

clean:
	rm -rf build

.PHONY: all check check-config check-plugin install uninstall update-po deb clean
