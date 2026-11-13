# Support for running QuickTime's own startup code (docs/QUICKTIME-PLAYER-TRACES.md): the calls extensions make and the runtime lacked.
build/test_mac_ext_support: $(RUNTIME_OBJ) tests/test_mac_ext_support.c tests/ext_fixture.h $(RUNTIME_HDRS) $(CPUOBJ)
	$(CC) $(CFLAGS) $(CPUFLAGS) $(RUNTIME_OBJ) tests/test_mac_ext_support.c $(CPUOBJ) -lm $(FT_LIBS) -o $@

.PHONY: test-qt
test-qt: build/test_mac_ext_support
	./build/test_mac_ext_support

test: test-qt
