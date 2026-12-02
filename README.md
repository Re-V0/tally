<img src="data/icons/hicolor/scalable/apps/io.github.re_v0.Tally.svg" width="96" align="right" alt="">

# TALLY

Tagging Assistant for Local Libraries (Yours).

Suggests tags for your pictures based on the tags already in your own library. Made as a companion to [B.LAIR_QT](https://github.com/Re-V0/Booruqt/), but it neither needs it running nor changes anything in it.

Point it at a folder, go through the suggestions, accept what fits. The accepted tags are written next to the pictures in B.LAIR_QT's tags file format, so B.LAIR_QT's local import picks them up together with the pictures. All of it runs locally on your machine.

## Features

- Learns from B.LAIR_QT's library (read only) and from any folders with tags files.
- Optional WD14 add-on: Danbooru's tags for what is in a picture, with no library at all. Its suggestions are mixed with your library's, and TALLY measures both on your pictures.
- Suggestions with confidence, and the similar pictures each one comes from.
- Measures how good the guesses are on your own library before you trust them.
- Tick, untick, add tags by hand with completion from your library's tags; bulk accept for many pictures at once.
- Never overwrites a tags file: new tags are added to what is there.
- Warns about pictures already in the library (same file): the import would skip them or add a second copy.
- Or puts the reviewed pictures with their tags straight into B.LAIR_QT's folder (Ctrl+M): moved, or copied with the originals kept. A move on another disk is a checked copy with the original sent to the trash, never deleted outright. B.LAIR_QT's import then indexes them where they are, without a copy. The folder is remembered, so it is one dialog.
- Review progress is kept, so you can stop and come back.
- EN, PL, DE, DA, RU; B.LAIR_QT's themes.

## How it works

Every picture becomes 512 numbers from OpenAI's CLIP (ViT-B/32), such that similar-looking pictures get similar numbers. A new picture's tags are voted on by its 10 most similar pictures in your library, the nearer ones counting more. A tag shown at 70% is on 70% of that weighted vote.

So it is as good as your library: tags you use often come out well, rare ones poorly or not at all. Tags about the file rather than the picture (`highres`, `*_commentary`…) are never suggested; the list is in the settings.

### WD14

Optional, like CLIP in HOARD. TALLY works without it.

Your library only knows the tags it has; an empty library knows none. The WD14 add-on ([wd-vit-tagger-v3](https://huggingface.co/SmilingWolf/wd-vit-tagger-v3) by SmilingWolf, Apache-2.0) was trained on Danbooru and suggests its tags, about 8,100 for what is drawn and 2,750 characters, for any picture. Both kinds of suggestions are shown together, each with where it comes from. Characters count only from 85% (in the settings), as a name that is nearly right is wrong.

Turned on from the toolbar (WD14 add-on…): a one-time, 379 MB download from Hugging Face, a fixed version checked by its SHA-256. On a CPU it looks at a picture or two a second, once; the result is kept.

C++20/Qt6, ONNX Runtime for CLIP and WD14, SQLite for the cache. No external services, no LLMs.

## The model

TALLY needs `clip-vit-b32-visual.onnx` (335 MiB) in `~/.local/share/tally/models/`. Make it once from OpenAI's weights; this needs Python with PyTorch and `onnx`, TALLY itself does not. The tool is `tools/` here, or `/usr/share/tally/tools/` when installed from the package:

```sh
curl -LO https://openaipublic.azureedge.net/clip/models/40d365715913c9da98579312b702a82c18be219cc2a73407c4526f58eba950af/ViT-B-32.pt
python3 tools/export_clip_onnx.py ViT-B-32.pt ~/.local/share/tally/models/clip-vit-b32-visual.onnx
```

## Build

Dependencies:

- Qt6 (base, tools, svg)
- ONNX Runtime (Arch: `onnxruntime-cpu`)
- CMake >= 3.21
- Ninja

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/tally
```

Install:

```sh
sudo cmake --install build
```

For Arch Linux, PKGBUILD is provided.

```sh
makepkg -si
```

## Data

```
~/.local/share/tally/models/   the CLIP model, and WD14's when the add-on is on
~/.config/tally/               settings
~/.cache/tally/                CLIP's numbers and WD14's tags for each picture, review progress
```

TALLY reads B.LAIR_QT's library and never writes to it. On disk it writes only its own files above and, when you ask it to, the tags files next to your pictures. It goes online only to download the WD14 add-on, when you turn it on.

## Support

[buymeacoffee.com/re_v0](https://buymeacoffee.com/re_v0)

## Licence

[MPL-2.0](LICENSE). Third-party notices, CLIP's included: [NOTICE.md](NOTICE.md).
