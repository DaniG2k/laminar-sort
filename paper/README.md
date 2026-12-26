# Laminar Sort — arXiv Preprint Bundle

Self-contained LaTeX source for the arXiv (`cs.DS`) preprint:

- `laminar_sort.tex` — main manuscript (`\pdfoutput=1`, standard TeX Live packages)
- `refs.bib` — BibTeX bibliography
- `figures/laminar_diagram.png` — high-resolution architecture diagram

## Building locally

Requires TeX Live (`pdflatex` + `bibtex`, or `latexmk`):

```sh
cd paper
pdflatex laminar_sort.tex
bibtex laminar_sort
pdflatex laminar_sort.tex
pdflatex laminar_sort.tex
```

## Preparing an arXiv upload archive

arXiv requires either the `.bbl` file alongside `laminar_sort.tex` (recommended) or compiling from source with `refs.bib`. After running the build above:

```sh
cd paper
tar -czf laminar_sort_arxiv.tar.gz laminar_sort.tex laminar_sort.bbl figures/laminar_diagram.png
```
