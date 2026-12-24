# Builds docs/pdf/furrow-paper.pdf from furrow.tex (pdflatex, two passes for references).
OUT := ../pdf/furrow-paper.pdf
$(OUT): furrow.tex ../validation/xte.png ../validation/stops.png
	pdflatex -interaction=nonstopmode -halt-on-error -output-directory=$(TMPDIR) furrow.tex >/dev/null
	pdflatex -interaction=nonstopmode -halt-on-error -output-directory=$(TMPDIR) furrow.tex >/dev/null
	cp $(TMPDIR)/furrow.pdf $(OUT)
TMPDIR ?= /tmp
