# Validation 0.27.0

97/97 Kova unit tests, release build (including primitives), dedicated hardware QA. At 144 DPI own QA client samples: red alpha 128, exact clip inside/outside; nested scale/translation blue exact, cropped half-opacity green 128. 16 transforms, 64 clips, invalid/singular/refused operations, unwind/reset, image bounds and target recreation passed. Affine roundtrip uses floating-point tolerance. No software renderer in production. Full integrated regression will be rerun at toolkit milestone.
