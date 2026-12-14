#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include "bmp.h"

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <stdexcept>
#include <unordered_map>

namespace {
template<class T>
struct Release {
    void operator()(T* object) const { if (object) object->Release(); }
};

template<class T>
using ComPtr = std::unique_ptr<T, Release<T>>;

void Require(HRESULT result)
{
    if (FAILED(result)) throw std::runtime_error("Cannot decode BMP");
}

void RemoveBackground(Image& image)
{
    auto& [width, height, pixels, visible, figureColor] = image;
    std::unordered_map<std::uint32_t, int> border;
    for (int x = 0; x < width; ++x) {
        ++border[pixels[x]];
        if (height > 1) ++border[pixels[(height - 1) * width + x]];
    }
    for (int y = 1; y < height - 1; ++y) {
        ++border[pixels[y * width]];
        if (width > 1) ++border[pixels[y * width + width - 1]];
    }
    const auto background = std::max_element(border.begin(), border.end(),
        [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second < b.second;
            return a.first > b.first;
        })->first;

    visible.assign(pixels.size(), true);
    std::vector<int> queue;
    auto enqueue = [&](int x, int y) {
        const int index = y * width + x;
        if (visible[index] && pixels[index] == background) {
            visible[index] = false;
            queue.push_back(index);
        }
    };
    for (int x = 0; x < width; ++x) {
        enqueue(x, 0);
        enqueue(x, height - 1);
    }
    for (int y = 1; y < height - 1; ++y) {
        enqueue(0, y);
        enqueue(width - 1, y);
    }
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const int x = queue[i] % width;
        const int y = queue[i] / width;
        if (x > 0) enqueue(x - 1, y);
        if (x + 1 < width) enqueue(x + 1, y);
        if (y > 0) enqueue(x, y - 1);
        if (y + 1 < height) enqueue(x, y + 1);
    }

    int left = width, top = height, right = -1, bottom = -1;
    std::unordered_map<std::uint32_t, std::size_t> colors;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            if (!visible[i]) continue;
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x);
            bottom = std::max(bottom, y);
            ++colors[pixels[i]];
        }
    }
    if (right < 0) throw std::runtime_error("BMP contains only background");
    Image cropped;
    cropped.width = right - left + 1;
    cropped.height = bottom - top + 1;
    cropped.figureColor = std::max_element(colors.begin(), colors.end(),
        [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second < b.second;
            return a.first > b.first;
        })->first;
    cropped.pixels.reserve(cropped.width * cropped.height);
    cropped.visible.reserve(cropped.width * cropped.height);
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const int i = y * width + x;
            cropped.pixels.push_back(pixels[i]);
            cropped.visible.push_back(visible[i]);
        }
    }
    image = std::move(cropped);
}
}

Image LoadFigure(const wchar_t* path)
{
    IWICImagingFactory* factoryRaw = nullptr;
    Require(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(&factoryRaw)));
    ComPtr<IWICImagingFactory> factory(factoryRaw);
    IWICBitmapDecoder* decoderRaw = nullptr;
    Require(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                WICDecodeMetadataCacheOnDemand, &decoderRaw));
    ComPtr<IWICBitmapDecoder> decoder(decoderRaw);
    GUID format{};
    Require(decoder->GetContainerFormat(&format));
    if (format != GUID_ContainerFormatBmp) throw std::runtime_error("Expected BMP");

    IWICBitmapFrameDecode* frameRaw = nullptr;
    Require(decoder->GetFrame(0, &frameRaw));
    ComPtr<IWICBitmapFrameDecode> frame(frameRaw);
    UINT width = 0, height = 0;
    Require(frame->GetSize(&width, &height));
    const std::uint64_t count = std::uint64_t{width} * height;
    constexpr std::uint64_t maxPixels = 16'000'000;
    if (!count || count > maxPixels) throw std::runtime_error("Unsupported BMP pixel count");

    IWICFormatConverter* converterRaw = nullptr;
    Require(factory->CreateFormatConverter(&converterRaw));
    ComPtr<IWICFormatConverter> converter(converterRaw);
    Require(converter->Initialize(frame.get(), GUID_WICPixelFormat32bppBGR,
                WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
    Image image{static_cast<int>(width), static_cast<int>(height),
                std::vector<std::uint32_t>(count), {}, 0};
    Require(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(count * 4),
                reinterpret_cast<BYTE*>(image.pixels.data())));
    for (auto& pixel : image.pixels) pixel &= 0x00ffffff;
    RemoveBackground(image);
    return image;
}
