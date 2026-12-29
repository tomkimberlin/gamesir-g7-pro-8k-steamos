CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra

gamesir-bridge: gamesir-bridge.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -UNDEBUG $< $(LDFLAGS) -o $@

.PHONY: check
check: gamesir-bridge
	./gamesir-bridge --self-test
	bash -n install.sh
	bash -n uninstall.sh
	./install.sh --help
	! ./install.sh --unknown
