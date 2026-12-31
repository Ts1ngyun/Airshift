// A single static dark glass texture for the unlit surfaces in the source meshes.
#pragma once
#include <cstdint>
#include <vector>
namespace air {
struct Panel final {
    static constexpr int Width=768, Height=320;
    static const std::vector<std::uint32_t>& blankGlass();
    Panel()=delete;
};
}
