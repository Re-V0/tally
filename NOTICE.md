# Notices

TALLY – Tagging Assistant for Local Libraries (Yours).
Copyright (c) 2026 re-v0. Mozilla Public License 2.0, see [LICENSE](LICENSE).

## OpenAI CLIP

`tools/export_clip_onnx.py` holds a port of the vision half of CLIP's
`clip/model.py`, and `src/core/Preprocess.cpp` of its image preprocessing
(the normalisation constants, the resize and crop), from
<https://github.com/openai/CLIP>:

> Copyright (c) 2021 OpenAI — MIT License, full text in
> [LICENSES/MIT-OpenAI-CLIP.txt](LICENSES/MIT-OpenAI-CLIP.txt).

**The weights** (`ViT-B-32.pt`, 353 976 522 bytes, SHA-256
`40d365715913c9da98579312b702a82c18be219cc2a73407c4526f58eba950af`) are
OpenAI's release from the same repository, which puts them under no licence
other than its MIT licence. TALLY does not ship them. The export tool turns
them into `clip-vit-b32-visual.onnx`, the same numbers in ONNX's format
(checked against PyTorch to within 1e-3), which is under the same licence.

**OpenAI's model card** (<https://github.com/openai/CLIP/blob/main/model-card.md>)
describes CLIP as a research model. These are OpenAI's recommendations, not
terms of the licence, but TALLY keeps to them:

- any *deployed* use, commercial or not, is out of the scope OpenAI intended;
  TALLY uses the model only locally, to compare the user's own pictures;
- image search is recommended only after testing in the domain it is used
  in. CLIP was evaluated mostly on photographs, and drawings are not its
  domain, so its similarities can be wrong; TALLY measures its guesses on
  the user's own library and shows the result;
- surveillance and facial recognition are always out of scope. TALLY does
  neither and must not be extended to;
- the model carries the biases of the data it was trained on, which OpenAI's
  card describes.

## B.LAIR_QT

TALLY reads B.LAIR_QT's library database (`posts`: source, file path, tags),
opened read-only, and never writes to it. It writes tags files in the format
B.LAIR_QT's downloads and local import use (a hidden `.<file>.txt` with tags
separated by spaces). For the theme and language "as B.LAIR_QT" it reads
B.LAIR_QT's `theme.json` and the `language` of its settings, never writing
either. B.LAIR_QT is the same author's MPL-2.0 project.

**From B.LAIR_QT:** the twenty themes (`data/curated_themes.json`). Their
colours follow the published palettes of Nord, Dracula, Gruvbox, Solarized,
Catppuccin and the others, whose names are their authors'.

## Libraries used, not shipped

| | Licence |
|---|---|
| Qt 6 (Widgets, SQL, Concurrent), linked dynamically | LGPL-3.0 |
| ONNX Runtime, linked dynamically | MIT |
