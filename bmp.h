#pragma once

#include <cstdint>
#include <vector>

struct Image
{
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
    std::vector<bool> visible;
    std::uint32_t figureColor = 0;
};

Image LoadFigure(const wchar_t* path);
