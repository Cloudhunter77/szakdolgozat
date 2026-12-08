# A szakdolgozat fordítása (D115): XeLaTeX + BibTeX, latexmk-val.
#   make        → szakdolgozat.pdf (a köztes fájlok a build/ mappában)
#   make watch  → mentéskor magától újrafordít
#   make clean  → a build/ törlése
#   make abrak  → a draw.io-ábrák PDF-exportja (csak ha a .drawio újabb; draw.io: flatpak, com.jgraph.drawio.desktop)
# Az eredeti sablon Makefile-ja a sablon-minta/ helyett a zip-ben van.

DOC = thesis
OUT = build
LATEXMK = latexmk -xelatex -bibtex -interaction=nonstopmode -file-line-error -outdir=$(OUT)
DRAWIO = flatpak run com.jgraph.drawio.desktop

# Követelményfa (D119–D122): a .drawio lapjai sorrendben → figures/kovetelmenyfa-<név>.pdf
KF_LAPOK = teljes A B C D E F G

all: abrak
	@mkdir -p $(OUT)/content $(OUT)/include
	$(LATEXMK) $(DOC).tex
	cp $(OUT)/$(DOC).pdf szakdolgozat.pdf

watch: abrak
	@mkdir -p $(OUT)/content $(OUT)/include
	$(LATEXMK) -pvc $(DOC).tex

clean:
	rm -rf $(OUT) szakdolgozat.pdf

abrak: figures/kovetelmenyfa-teljes.pdf figures/rendszer-blokk.pdf figures/firmware-retegek.pdf

figures/kovetelmenyfa-teljes.pdf: figures/kovetelmenyfa.drawio
	i=1; for n in $(KF_LAPOK); do \
	  $(DRAWIO) -x -f pdf -p $$i --crop -o figures/kovetelmenyfa-$$n.pdf $< >/dev/null 2>&1 || exit 1; i=$$((i+1)); \
	done

# Rendszerábrák (3. fejezet): rendszer.drawio lapjai → figures/rendszer-<név>.pdf
RS_LAPOK = blokk busz

figures/rendszer-blokk.pdf: figures/rendszer.drawio
	i=1; for n in $(RS_LAPOK); do \
	  $(DRAWIO) -x -f pdf -p $$i --crop -o figures/rendszer-$$n.pdf $< >/dev/null 2>&1 || exit 1; i=$$((i+1)); \
	done

# Firmware-ábrák (5. fejezet): firmware.drawio lapjai → figures/firmware-<név>.pdf (forrás: figures/firmware.py)
FW_LAPOK = retegek csatlakozas led pwm feladatok allapotok matter fenymotor flash

figures/firmware-retegek.pdf: figures/firmware.drawio
	i=1; for n in $(FW_LAPOK); do \
	  $(DRAWIO) -x -f pdf -p $$i --crop -o figures/firmware-$$n.pdf $< >/dev/null 2>&1 || exit 1; i=$$((i+1)); \
	done

.PHONY: all watch clean abrak
