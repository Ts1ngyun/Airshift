# ufbx

MapLab uses [ufbx v0.25.0](https://github.com/ufbx/ufbx/tree/29903ab594e6c569e41ec1bf683aff23a5356116) for static FBX and OBJ import. Airshift selects alternative A, the MIT license. Copyright © 2020 Samuli Raivio. The complete upstream license accompanies distributions in `LICENSES/ufbx-LICENSE.txt`.

`ufbx.c` and `ufbx.h` are unmodified upstream files. The upstream `LICENSE` file is named `ufbx-LICENSE.txt` here. The wrapper `../ModelFormats.cpp` builds the implementation once with `UFBX_NO_STDIO`. MapLab supplies the input and optional MTL as memory buffers. The glTF loader is implemented separately within Airshift.

| File | SHA-256 |
| --- | --- |
| ufbx.c | `fec0fc4fc19b5448bda73107a55ad3a64f84a05db87137f00d1cb06e77216f97` |
| ufbx.h | `8143498efaf5d79b78366e1c5017cf6a43302b0d3f80837d051530571ba9ce65` |
| ufbx-LICENSE.txt | `0dd48ebadf52273c736256325c8f078c03c8bb4facee22a4122de0ad3f615391` |
