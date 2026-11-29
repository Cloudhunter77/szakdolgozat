# Modul-protokoll – tesztek Linuxon (hardver nélkül)
#   make test   – fordít és futtat (AddressSanitizer + UBSan)
#   make clean
CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -g -O1
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer
SRC      = src/mp_proto.c src/mp_node.c src/mp_master.c src/mp_led.c src/mp_relay.c src/mp_input.c
BUILD    = build

test: $(BUILD)/test
	./$(BUILD)/test

$(BUILD)/test: $(SRC) test/test_main.c include/*.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) -Iinclude $(SRC) test/test_main.c -o $@ -lm

clean:
	rm -rf $(BUILD)

.PHONY: test clean
