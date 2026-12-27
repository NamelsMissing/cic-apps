# Makefile: PC-Vorschau, Tests und SH4-Uebersetzungspruefung.
#   make            -> out/pc/cicsim (PC-Vorschau)
#   make test       -> alle Logik-Tests (gcc) + Python-Tests der Werkzeuge + Regelpruefung
#   make sh4check   -> jede CIC-Quelldatei mit SH4-gcc uebersetzen (nur Pruefung, kein lauffaehiges QNX-Programm)
#   make cic        -> CIC-Programme probe und cicapps frei bauen (out/qnxfree)
#   make previews   -> Vorschaubilder fuer den Store (out/previews)
#   make site       -> Store-Seite docs/ (GitHub Pages): Katalog, Vorschaubilder, Vorlagen, Programme

CC ?= gcc
CFLAGS ?= -std=gnu99 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -Wshadow -Wpointer-arith -Wno-missing-field-initializers
INC = -Ibase -Iapps

BASE_SRC = base/imath.c base/gfx.c base/font.c base/font_data.c base/fmt.c base/fileio.c base/log.c \
           base/input.c base/vdata.c base/vdiag.c base/pkg.c base/qr.c base/sha256.c base/gif.c base/icon.c base/ui.c base/status.c base/backup.c base/boot.c base/shell.c
APP_SRC = apps/applist.c apps/logic.c apps/icons.c launcher/launcher.c launcher/manager.c $(sort $(wildcard apps/*/*.c))
CORE_SRC = $(BASE_SRC) $(APP_SRC)

OUT = out
PC = $(OUT)/pc
OBJ = $(OUT)/obj
CORE_OBJ = $(patsubst %.c,$(OBJ)/%.o,$(CORE_SRC))
HDRS = $(wildcard base/*.h apps/*/*.h)

all: $(PC)/cicsim

$(OBJ)/%.o: %.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c -o $@ $<

# Schriftdaten aendern sich selten: ohne -g und mit -O0 deutlich schneller
$(OBJ)/base/font_data.o: base/font_data.c base/font.h base/gfx.h
	@mkdir -p $(dir $@)
	$(CC) -std=gnu99 -O0 -Wall -Werror $(INC) -c -o $@ $<

$(PC)/cicsim: $(CORE_OBJ) $(OBJ)/base/pc/main_pc.o
	@mkdir -p $(PC)
	$(CC) -o $@ $^

# Telefon-Terminal am PC: echter Webserver mit den Sockets dieses Rechners
$(PC)/termsim: $(CORE_OBJ) $(OBJ)/base/pc/term_pc.o $(OBJ)/base/pc/net_pc.o
	@mkdir -p $(PC)
	$(CC) -o $@ $^

TEST_C = $(wildcard tests/test_*.c)
TEST_BIN = $(patsubst tests/%.c,$(PC)/%,$(TEST_C))

$(PC)/test_%: tests/test_%.c $(CORE_OBJ) $(OBJ)/tests/host_test.o $(OBJ)/base/cic/knob_core.o $(OBJ)/base/cic/hmi_data.o tests/testlib.h
	@mkdir -p $(PC)
	$(CC) $(CFLAGS) $(INC) -Ibase/cic -Itests -o $@ $< $(CORE_OBJ) $(OBJ)/tests/host_test.o $(OBJ)/base/cic/knob_core.o $(OBJ)/base/cic/hmi_data.o

$(OBJ)/tests/host_test.o: tests/host_test.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c -o $@ $<

$(OBJ)/base/cic/%.o: base/cic/%.c base/cic/knob_core.h base/cic/hmi_data.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -Ibase/cic -c -o $@ $<

test: $(PC)/cicsim $(PC)/termsim $(TEST_BIN)
	@set -e; for t in $(TEST_BIN); do echo "== $$t"; $$t; done
	python3 -I tests/test_tools.py
	python3 -I tests/test_installer.py
	python3 -I tools/gen_page.py --check
	python3 -I tests/test_phone.py
	python3 -I tools/check_rules.py

sh4check:
	sh tools/sh4check.sh

cic:
	python3 -I tools/qnxfree/build_probe.py --cicapps

previews: $(PC)/cicsim
	python3 -I tools/render_previews.py

site: previews
	python3 -I tools/build_store.py

store: site

clean:
	rm -rf $(OUT)

.PHONY: all test sh4check cic previews site store clean
