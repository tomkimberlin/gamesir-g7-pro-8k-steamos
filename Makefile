CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra

gamesir-bridge: gamesir-bridge.c steam-shortcuts.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -UNDEBUG $< $(LDFLAGS) -o $@

.PHONY: check
check: gamesir-bridge
	./gamesir-bridge --self-test
	bash -n install.sh
	bash -n uninstall.sh
	./install.sh --help | grep -q -- --steam-shortcuts
	! ./install.sh --unknown
	! ./install.sh --steam-shortcuts --unknown
