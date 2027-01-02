# Third-party components

Atom Player is MIT-licensed (see LICENSE). The release package also contains:

| Component | License | Source |
|---|---|---|
| Qt 6 (Core, Gui, Network, Svg and plugins) | LGPL-3.0 (dynamically linked) | https://www.qt.io/ · source: https://download.qt.io/official_releases/qt/ |
| ONNX Runtime 1.32.0 | MIT | https://github.com/microsoft/onnxruntime |
| Depth Anything V2 Small (ONNX export by onnx-community) | Apache-2.0 | https://huggingface.co/onnx-community/depth-anything-v2-small · https://github.com/DepthAnything/Depth-Anything-V2 |
| Beat This! `small0` (turned into ONNX; not in the 0.2.1 package yet) | MIT | https://github.com/CPJKU/beat_this |
| Microsoft Visual C++ Redistributable | Microsoft software license | https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist |

The 81 album covers in `egg/phoenix/covers` of the release package (shown while the phoenix flies past them; not in this repository) belong to their record labels. They are **not** under the MIT license and may not be reused under it.

The strands of the fifth nebula in the second easter egg (`egg/phoenix/cloud/relief.plu`) were worked out from a drawing of a phoenix signed M7 Creativ. That file is **not** under the MIT license; without it the program runs the same, only that nebula has fewer feathers.

The ground of the earth in the easter egg (`textures/earth8k.jpg`) is NASA imagery, not under copyright (see `textures/SOURCES.txt`).

The networks that hear the drums (`src/DrumNet.h`) were trained for this program on made-up songs that a program of ours put together; no recorded music was used.

The Qt libraries are used unmodified and can be replaced by the user with other builds of the same version (they are separate DLL files next to `AtomPlayer.exe`).
The full license texts are in the `licenses` folder of the release package.
