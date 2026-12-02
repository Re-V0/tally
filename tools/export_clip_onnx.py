#!/usr/bin/env python3
# Copyright (c) 2026 re-v0
# Portions: Copyright (c) 2021 OpenAI (MIT, see LICENSES/MIT-OpenAI-CLIP.txt)
# SPDX-License-Identifier: MPL-2.0 AND MIT
#
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

"""Turns the image half of OpenAI's CLIP ViT-B/32 into an ONNX file TALLY
runs with ONNX Runtime. A tool for whoever prepares a release, not part of
the program: it needs PyTorch, TALLY does not.

    python3 tools/export_clip_onnx.py ViT-B-32.pt clip-vit-b32-visual.onnx

ViT-B-32.pt is OpenAI's release (MIT):
https://openaipublic.azureedge.net/clip/models/40d365715913c9da98579312b702a82c18be219cc2a73407c4526f58eba950af/ViT-B-32.pt

The model and the weight reader follow CLIP's clip/model.py (github.com/openai/CLIP).
OpenAI ships the weights as a TorchScript archive; read_torchscript_weights()
reads only the numbers, with a pickle reader that refuses anything but
tensors and plain module objects, so no code of the archive runs.

Input "pixels": float32 [n, 3, 224, 224], CLIP-normalised RGB.
Output "embedding": float32 [n, 512], not normalised.
"""

import hashlib
import io
import pickle
import sys
import zipfile
from collections import OrderedDict
from pathlib import Path

import numpy as np
import torch
from torch import nn

MODEL_SHA256 = "40d365715913c9da98579312b702a82c18be219cc2a73407c4526f58eba950af"


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


class QuickGELU(nn.Module):
    def forward(self, x):
        return x * torch.sigmoid(1.702 * x)


class ResidualAttentionBlock(nn.Module):
    def __init__(self, width: int, heads: int, attn_mask: torch.Tensor | None = None):
        super().__init__()
        self.attn = nn.MultiheadAttention(width, heads)
        # The text half's tokens see only those before them; images see all.
        self.attn_mask = attn_mask
        self.ln_1 = nn.LayerNorm(width)
        self.mlp = nn.Sequential(OrderedDict([
            ("c_fc", nn.Linear(width, width * 4)),
            ("gelu", QuickGELU()),
            ("c_proj", nn.Linear(width * 4, width)),
        ]))
        self.ln_2 = nn.LayerNorm(width)

    def forward(self, x):
        y = self.ln_1(x)
        mask = None if self.attn_mask is None else self.attn_mask.to(dtype=x.dtype)
        x = x + self.attn(y, y, y, need_weights=False, attn_mask=mask)[0]
        return x + self.mlp(self.ln_2(x))


class Transformer(nn.Module):
    def __init__(self, width: int, layers: int, heads: int, attn_mask: torch.Tensor | None = None):
        super().__init__()
        self.resblocks = nn.Sequential(*[ResidualAttentionBlock(width, heads, attn_mask) for _ in range(layers)])

    def forward(self, x):
        return self.resblocks(x)


class VisionTransformer(nn.Module):
    """Cuts the image into patches, lets every patch look at every other
    through the transformer, and reads the result off one extra token."""

    def __init__(self, resolution: int, patch: int, width: int, layers: int, heads: int, output_dim: int):
        super().__init__()
        self.conv1 = nn.Conv2d(3, width, kernel_size=patch, stride=patch, bias=False)
        scale = width ** -0.5
        self.class_embedding = nn.Parameter(scale * torch.randn(width))
        self.positional_embedding = nn.Parameter(scale * torch.randn((resolution // patch) ** 2 + 1, width))
        self.ln_pre = nn.LayerNorm(width)
        self.transformer = Transformer(width, layers, heads)
        self.ln_post = nn.LayerNorm(width)
        self.proj = nn.Parameter(scale * torch.randn(width, output_dim))

    def forward(self, x):
        x = self.conv1(x)                                  # [n, width, grid, grid]
        x = x.reshape(x.shape[0], x.shape[1], -1).permute(0, 2, 1)  # [n, patches, width]
        cls = self.class_embedding + torch.zeros(x.shape[0], 1, x.shape[-1], dtype=x.dtype)
        x = torch.cat([cls, x], dim=1) + self.positional_embedding
        x = self.ln_pre(x)
        x = self.transformer(x.permute(1, 0, 2)).permute(1, 0, 2)
        return self.ln_post(x[:, 0, :]) @ self.proj


def vision_from_state_dict(state: dict) -> VisionTransformer:
    """Builds the vision transformer that fits CLIP's weights and loads them."""
    visual = {k[len("visual."):]: v.float() for k, v in state.items() if k.startswith("visual.")}
    width = visual["conv1.weight"].shape[0]
    patch = visual["conv1.weight"].shape[-1]
    grid = round((visual["positional_embedding"].shape[0] - 1) ** 0.5)
    layers = len({k.split(".")[2] for k in visual if k.startswith("transformer.resblocks.")})
    model = VisionTransformer(patch * grid, patch, width, layers, width // 64, visual["proj"].shape[1])
    model.load_state_dict(visual)
    return model.eval()


# The storages a TorchScript archive keeps its tensors in.
_STORAGE_DTYPES = {
    "FloatStorage": np.float32, "HalfStorage": np.float16, "DoubleStorage": np.float64,
    "LongStorage": np.int64, "IntStorage": np.int32, "BoolStorage": np.bool_,
}


class _ScriptObject:
    """A module of the archive: its attributes and nothing else. Pickle
    fills __dict__ from the archive's state; no code of the archive runs."""


class _StorageType:
    def __init__(self, name: str):
        self.dtype = _STORAGE_DTYPES[name]


def _rebuild_tensor(storage, offset, size, stride, *_):
    return torch.from_numpy(storage).as_strided(tuple(size), tuple(stride), offset)


class _WeightsUnpickler(pickle.Unpickler):
    """Only what a TorchScript archive of weights needs. Any other global -
    a function the pickle would call, a class it would build - stops the
    reading before it runs."""

    def __init__(self, data: bytes, archive: zipfile.ZipFile, prefix: str):
        super().__init__(io.BytesIO(data))
        self.archive = archive
        self.prefix = prefix
        self.storages: dict[str, np.ndarray] = {}

    def find_class(self, module, name):
        if module.startswith("__torch__.") or module == "__torch__":
            return type(name, (_ScriptObject,), {})
        if module == "collections" and name == "OrderedDict":
            return OrderedDict
        if module == "torch._utils" and name == "_rebuild_tensor_v2":
            return _rebuild_tensor
        if module == "torch" and name in _STORAGE_DTYPES:
            return _StorageType(name)
        raise pickle.UnpicklingError(f"refusing {module}.{name} in the model file")

    def persistent_load(self, pid):
        kind, storage_type, key, _location, _numel = pid
        if kind != "storage" or not isinstance(storage_type, _StorageType):
            raise pickle.UnpicklingError(f"unexpected reference {pid!r} in the model file")
        if key not in self.storages:
            raw = self.archive.read(f"{self.prefix}/data/{key}")
            self.storages[key] = np.frombuffer(raw, dtype=storage_type.dtype).copy()
        return self.storages[key]


def _collect_tensors(obj, prefix: str, out: dict) -> None:
    for name, value in vars(obj).items():
        if isinstance(value, torch.Tensor):
            out[prefix + name] = value
        elif isinstance(value, _ScriptObject):
            _collect_tensors(value, f"{prefix}{name}.", out)


def read_torchscript_weights(path: Path) -> dict[str, torch.Tensor]:
    """Every tensor of a TorchScript archive, named as its state_dict()
    names it ("visual.conv1.weight", ...)."""
    with zipfile.ZipFile(path) as archive:
        pickles = [n for n in archive.namelist() if n.endswith("/data.pkl") and n.count("/") == 1]
        if len(pickles) != 1:
            raise ValueError(f"{path} is not a TorchScript archive")
        prefix = pickles[0].split("/")[0]
        root = _WeightsUnpickler(archive.read(pickles[0]), archive, prefix).load()
    if not isinstance(root, _ScriptObject):
        raise ValueError(f"{path} holds no module")
    weights: dict[str, torch.Tensor] = {}
    _collect_tensors(root, "", weights)
    return weights


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    weights, target = Path(sys.argv[1]), Path(sys.argv[2])
    if sha256_of(weights) != MODEL_SHA256:
        print(f"{weights} is not OpenAI's ViT-B-32.pt (checksum differs)")
        return 1
    model = vision_from_state_dict(read_torchscript_weights(weights))
    sample = torch.randn(2, 3, 224, 224)
    with torch.inference_mode():
        expected = model(sample).numpy()
    torch.onnx.export(model, (sample,), str(target), input_names=["pixels"], output_names=["embedding"],
                      dynamic_axes={"pixels": {0: "n"}, "embedding": {0: "n"}}, opset_version=17, dynamo=False)
    try:
        import onnxruntime
    except ImportError:
        print(f"wrote {target}; onnxruntime is missing here, so it is not checked")
    else:
        session = onnxruntime.InferenceSession(str(target), providers=["CPUExecutionProvider"])
        got = session.run(["embedding"], {"pixels": sample.numpy()})[0]
        worst = float(np.abs(got - expected).max())
        print(f"wrote {target}; largest difference from PyTorch: {worst:.2e}")
        if worst > 1e-3:
            return 1
    print(f"sha256 {sha256_of(target)}  size {target.stat().st_size}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
