# A szakdolgozat fordítása (D115): XeLaTeX + BibTeX, latexmk-val.
#   make        → szakdolgozat.pdf (a köztes fájlok a build/ mappában)
#   make watch  → mentéskor magától újrafordít
#   make clean  → a build/ törlése
# Az eredeti sablon Makefile-ja a sablon-minta/ helyett a zip-ben van.

DOC = thesis
OUT = build
LATEXMK = latexmk -xelatex -bibtex -interaction=nonstopmode -file-line-error -outdir=$(OUT)

all:
	@mkdir -p $(OUT)/content $(OUT)/include
	$(LATEXMK) $(DOC).tex
	cp $(OUT)/$(DOC).pdf szakdolgozat.pdf

watch:
	@mkdir -p $(OUT)/content $(OUT)/include
	$(LATEXMK) -pvc $(DOC).tex

clean:
	rm -rf $(OUT) szakdolgozat.pdf

.PHONY: all watch clean
