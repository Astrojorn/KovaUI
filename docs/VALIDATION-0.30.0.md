# Validation 0.30.0

107/107 release tests, native build. Virtual model can address up to 1,000,000 rows, visible cap 80; actual workbench 10,000 rows. UIA GUI verified selection, Home/End, page-up, offscreen row removed, captured scrollbar to end while keeping prior selection. 17 descendants at sampled end viewport, 45.188 MiB working set, 68.441 MiB private commit, 0% CPU in 3.004 s idle sample. [Raw](benchmarks/0.30.0-toolkit/gui-table.json). Row controls use accessible toggles; full Table/Grid/Scroll patterns are future work.
