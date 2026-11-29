# Vezérlő-mag (ESP32-C6) – a hardver- és Matter-független rész tesztjei Linuxon
#   make test   – fordít és futtat (AddressSanitizer + UBSan)
#   make clean
# A teszt a modul-firmware LED-alkalmazását is befordítja (virtuális LED-modulok a szimulált buszon).
CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -Wshadow -Wdouble-promotion -Werror -g -O1
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer
PROTO    = ../modul-protokoll
MODFW    = ../modul-fw
INC      = -Iinclude -I$(PROTO)/include -I$(MODFW)/core -I$(MODFW)/test
SRC      = src/vz_color.c src/vz_config.c src/vz_bridge.c src/vz_input.c
PROTO_SRC = $(PROTO)/src/mp_proto.c $(PROTO)/src/mp_node.c $(PROTO)/src/mp_master.c $(PROTO)/src/mp_led.c $(PROTO)/src/mp_relay.c $(PROTO)/src/mp_input.c
MOD_SRC  = $(MODFW)/core/led_engine.c $(MODFW)/core/led_app.c $(MODFW)/core/relay_engine.c \
           $(MODFW)/core/relay_app.c $(MODFW)/core/input_engine.c $(MODFW)/core/input_app.c
BUILD    = build

test: $(BUILD)/test_vz
	./$(BUILD)/test_vz

$(BUILD)/test_vz: test/test_vz.c $(SRC) include/*.h $(PROTO_SRC) $(PROTO)/include/*.h $(MOD_SRC) $(MODFW)/core/*.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $(INC) test/test_vz.c $(SRC) $(PROTO_SRC) $(MOD_SRC) -o $@ -lm

clean:
	rm -rf $(BUILD)

.PHONY: test clean
