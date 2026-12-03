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
other than its MIT licence. The export tool turns them into
`clip-vit-b32-visual.onnx` (351 774 953 bytes, SHA-256
`3e276806957d6d912cb8464139550962997df1df9ece6dea0ab17e9d4bfed048`), the same
numbers in ONNX's format (checked against PyTorch to within 1e-3), under the
same licence. The program does not contain it: the file is attached to TALLY's
0.2.0 release on GitHub, and TALLY downloads it from there on the first start,
after asking, and checks its checksum.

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

## WD14 (the optional add-on)

**The model** is SmilingWolf's `wd-vit-tagger-v3`
(<https://huggingface.co/SmilingWolf/wd-vit-tagger-v3>), under the Apache-2.0
licence, trained on Danbooru's pictures. TALLY does not ship it: when the user
turns the add-on on, after asking, it downloads `model.onnx` (378 536 310
bytes, SHA-256 `35f23693620b668f4d53fd3c62bf65e40af739bc52c7eb0fbc49258b58d065b6`)
and `selected_tags.csv` (308 468 bytes, SHA-256
`298633d94d0031d2081c0893f29c82eab7f0df00b08483ba8f29d1e979441217`) from
commit `7f6b584d0bd3f55c4531f14ba3d4761b2bccdc0f` of that repository, and
checks both. The tags it knows are Danbooru's.

`src/core/Preprocess.cpp` prepares pictures as the model's demo
(<https://huggingface.co/spaces/SmilingWolf/wd-tagger>) describes it:
transparency over white, padded to a white square, scaled, BGR, 0-255. No
code of the demo is copied.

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

## ONNX Runtime in the Ubuntu 24.04 package

Ubuntu 24.04 has no ONNX Runtime, so TALLY's package for it carries
Microsoft's own build: `libonnxruntime.so.1` 1.29.0 from the NuGet package
`Microsoft.ML.OnnxRuntime` (SHA-256 of the package
`4557021fec4da3924e2e12ff44b1cc50b176de0d2c5c7daa89ab11c208b3a454`), in
`/usr/lib/tally`. It is under the MIT licence; the package installs its
licence and its third-party notices as
`/usr/share/licenses/tally/LICENSE-onnxruntime` and
`ThirdPartyNotices-onnxruntime.txt`. Every other package uses the system's.

## Qt and ONNX Runtime in the Windows zip

The Windows zip carries Qt (LGPL-3.0, unmodified, linked dynamically and
replaceable), the same ONNX Runtime from the same NuGet package
(`onnxruntime.dll`, MIT) and Microsoft's Visual C++ runtime installer. Their
licences, and where Qt's source code is, are in its `licenses` folder
(`NOTICE.txt`).

## Libraries used, not shipped

| | Licence |
|---|---|
| Qt 6 (Widgets, SQL, Concurrent, Network), linked dynamically | LGPL-3.0 |
| ONNX Runtime, linked dynamically (except as above) | MIT |
