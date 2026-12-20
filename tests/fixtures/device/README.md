# Device rendering fixtures

The maintainer captured Paper Pro (pro), Paper Pro Move (move) and Paper Pure
(pure) on firmware 3.30.0.120 on 2026-12-20 in rm-device-checks/captures.
The numbered files are unmodified .rm entries from pdf-geometry-{device}.rmdoc
in .content cPages order (legacy pages array on Move), numbered from 1.
Each X was drawn by hand with a black Fineliner. pdf-geometry.pdf is the
original from make_pdf_geometry.py. Its crosses are at the visible centre and
60 pt from each side, 120 pt below the top or 60 pt above the bottom.

hh-move-1.rm comes from hh-move.rmdoc. The Move NOTES.md Hh observations
record visible yellow 3.98 and blue 3.93 and 13.70 px strokes. Yellow 0.08
and pink 0.08 and 0.21 px strokes disappeared after reopening.

pen-point-move-v2.rm is the Move page from pen_point_page.c. In the
“Pen single point v2” check on all three devices, only C (1 px apart)
remained visible after reopening. A (one point) and B (two identical
points) were blank for ballpoint, fineliner, marker, pencil, mechanical
pencil, paintbrush, calligraphy and shader. The fineliner frames and
letters are guides. Separate real taps as short as 0.01 px remained visible.
