// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.
#include "D3D9On12Test.h"

#include <cstring>
#include <string>
#include <tuple>

// GetRenderTargetData into a system-memory surface must copy only the texels
// of each row and leave the padding after them untouched.

struct RenderTargetFormat
{
    D3DFORMAT Format;
    const char* Name;
    UINT BytesPerPixel;
    UINT Mask;
    UINT Alpha, Red, Green, Blue;
};

// Every channel is filled with 0 or its maximum, so the packed value is exact.
static const RenderTargetFormat g_formats[] =
{
    { D3DFMT_R5G6B5,   "R5G6B5",   2, 0xffff,     0,          0xf800,   0x07e0,   0x001f },
    { D3DFMT_X1R5G5B5, "X1R5G5B5", 2, 0x7fff,     0,          0x7c00,   0x03e0,   0x001f },
    { D3DFMT_A1R5G5B5, "A1R5G5B5", 2, 0xffff,     0x8000,     0x7c00,   0x03e0,   0x001f },
    { D3DFMT_A4R4G4B4, "A4R4G4B4", 2, 0xffff,     0xf000,     0x0f00,   0x00f0,   0x000f },
    { D3DFMT_X4R4G4B4, "X4R4G4B4", 2, 0x0fff,     0,          0x0f00,   0x00f0,   0x000f },
    { D3DFMT_A8,       "A8",       1, 0xff,       0xff,       0,        0,        0      },
    { D3DFMT_X8R8G8B8, "X8R8G8B8", 4, 0xffffff,   0,          0xff0000, 0x00ff00, 0x0000ff },
    { D3DFMT_A8R8G8B8, "A8R8G8B8", 4, 0xffffffff, 0xff000000, 0xff0000, 0x00ff00, 0x0000ff },
};

static constexpr BYTE g_sentinel = 0xcd;

static bool IsRenderTargetFormat(IDirect3D9* d3d9, D3DFORMAT format)
{
    D3DDISPLAYMODE mode = {};
    return SUCCEEDED(d3d9->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode)) &&
        SUCCEEDED(d3d9->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, mode.Format, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE, format));
}

// Adjacent rows always differ, so bytes read from the next source row show up.
static D3DCOLOR RowColor(UINT y)
{
    const UINT bits = (y % 15) + 1;
    return D3DCOLOR_ARGB((bits & 8) ? 0xff : 0, (bits & 4) ? 0xff : 0, (bits & 2) ? 0xff : 0, (bits & 1) ? 0xff : 0);
}

static UINT RowPixel(const RenderTargetFormat& format, UINT y)
{
    const D3DCOLOR color = RowColor(y);
    return ((color >> 24) ? format.Alpha : 0) |
           (((color >> 16) & 0xff) ? format.Red : 0) |
           (((color >> 8) & 0xff) ? format.Green : 0) |
           ((color & 0xff) ? format.Blue : 0);
}

using GetRenderTargetDataParams = std::tuple<UINT, UINT, UINT>;

class GetRenderTargetData : public TightPitchTest, public ::testing::WithParamInterface<GetRenderTargetDataParams>
{
};

// The system-memory surface is prefilled with a sentinel. The copy must write
// every texel and leave the padding after each row alone.
TEST_P(GetRenderTargetData, CopiesOnlyRowTexels)
{
    const auto [formatIndex, width, height] = GetParam();
    const RenderTargetFormat& format = g_formats[formatIndex];
    if (!IsRenderTargetFormat(D3D9(), format.Format))
    {
        GTEST_SKIP() << format.Name << " isn't a render target format on this device";
    }

    CComPtr<IDirect3DSurface9> renderTarget;
    ASSERT_HRESULT_SUCCEEDED(Device()->CreateRenderTarget(width, height, format.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &renderTarget, nullptr));
    CComPtr<IDirect3DSurface9> systemMemory;
    ASSERT_HRESULT_SUCCEEDED(Device()->CreateOffscreenPlainSurface(width, height, format.Format, D3DPOOL_SYSTEMMEM, &systemMemory, nullptr));

    for (UINT y = 0; y < height; ++y)
    {
        const RECT row = { 0, static_cast<LONG>(y), static_cast<LONG>(width), static_cast<LONG>(y + 1) };
        ASSERT_HRESULT_SUCCEEDED(Device()->ColorFill(renderTarget, &row, RowColor(y)));
    }

    D3DLOCKED_RECT locked = {};
    ASSERT_HRESULT_SUCCEEDED(systemMemory->LockRect(&locked, nullptr, 0));
    const UINT pitch = static_cast<UINT>(locked.Pitch);
    std::memset(locked.pBits, g_sentinel, static_cast<size_t>(pitch) * height);
    ASSERT_HRESULT_SUCCEEDED(systemMemory->UnlockRect());

    ASSERT_HRESULT_SUCCEEDED(Device()->GetRenderTargetData(renderTarget, systemMemory));

    ASSERT_HRESULT_SUCCEEDED(systemMemory->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    const UINT rowBytes = width * format.BytesPerPixel;
    UINT texelMismatches = 0, paddingWrites = 0;
    for (UINT y = 0; y < height; ++y)
    {
        const BYTE* row = static_cast<const BYTE*>(locked.pBits) + static_cast<size_t>(y) * pitch;
        for (UINT x = 0; x < width; ++x)
        {
            UINT actual = 0;
            std::memcpy(&actual, row + x * format.BytesPerPixel, format.BytesPerPixel);
            texelMismatches += (actual & format.Mask) != RowPixel(format, y);
        }
        for (UINT offset = rowBytes; offset < pitch; ++offset)
        {
            paddingWrites += row[offset] != g_sentinel;
        }
    }
    ASSERT_HRESULT_SUCCEEDED(systemMemory->UnlockRect());

    EXPECT_EQ(texelMismatches, 0u) << "texels that don't match the render target (pitch " << pitch << ")";
    EXPECT_EQ(paddingWrites, 0u) << "padding bytes written after the row texels (pitch " << pitch << ")";
}

INSTANTIATE_TEST_SUITE_P(
    TightPitch,
    GetRenderTargetData,
    ::testing::Combine(
        ::testing::Range(0u, static_cast<UINT>(ARRAYSIZE(g_formats))),
        ::testing::Values(1u, 3u, 31u, 63u, 64u, 65u, 127u),
        ::testing::Values(3u, 64u)),
    [](const ::testing::TestParamInfo<GetRenderTargetDataParams>& info)
    {
        return std::string(g_formats[std::get<0>(info.param)].Name) + "_" +
            std::to_string(std::get<1>(info.param)) + "x" + std::to_string(std::get<2>(info.param));
    });

class GetRenderTargetDataFormats : public TightPitchTest
{
};

// Only 8 and 16 bpp formats can have padding after the row texels. Fail
// rather than skip every interesting case.
TEST_F(GetRenderTargetDataFormats, HasPaddedRowRenderTargetFormat)
{
    bool found = false;
    for (const RenderTargetFormat& format : g_formats)
    {
        found |= format.BytesPerPixel < 4 && IsRenderTargetFormat(D3D9(), format.Format);
    }
    EXPECT_TRUE(found) << "no 8 or 16 bpp render target format is supported";
}
