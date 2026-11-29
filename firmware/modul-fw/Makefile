# Modul-firmware (STM32) – a hardverfüggetlen rész tesztjei Linuxon
#   make test   – fordít és futtat (AddressSanitizer + UBSan)
#   make clean
CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -Wshadow -Wdouble-promotion -Werror -g -O1
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer
PROTO    = ../modul-protokoll
INC      = -Icore -I$(PROTO)/include -Itest
PROTO_SRC = $(PROTO)/src/mp_proto.c $(PROTO)/src/mp_node.c $(PROTO)/src/mp_master.c $(PROTO)/src/mp_led.c $(PROTO)/src/mp_relay.c $(PROTO)/src/mp_input.c
CORE_SRC = core/led_engine.c core/led_app.c core/relay_engine.c core/relay_app.c core/input_engine.c core/input_app.c
BUILD    = build

TESTS    = $(BUILD)/test_led_engine $(BUILD)/test_led_app $(BUILD)/test_relay $(BUILD)/test_input

test: $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; ./$$t || exit 1; done

$(BUILD)/test_%: test/test_%.c $(CORE_SRC) $(PROTO_SRC) core/*.h $(PROTO)/include/*.h test/test.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(INC) $< $(CORE_SRC) $(PROTO_SRC) -o $@ -lm

clean:
	rm -rf $(BUILD)

.PHONY: test clean
