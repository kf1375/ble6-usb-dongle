CFLAGS ?= -O2 -g
CFLAGS += -Wall -Wextra
ifdef LINUX
CPPFLAGS += -DUSE_KERNEL_PA -I$(LINUX)/include/net/bluetooth
ABI = $(LINUX)/include/net/bluetooth/pa.h
else
ABI = pa-abi.h
endif

pawr: pawr.c $(ABI)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

test-cli: test-cli.c pawr.c $(ABI)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

.PHONY: check clean
check: test-cli pawr
	./test-cli
	./pawr --help >/dev/null

clean:
	rm -f pawr test-cli
