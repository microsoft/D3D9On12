// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.
#include "D3D9On12Test.h"

#include <cstring>
#include <string>
#include <tuple>
#include <vector>

// Writes through GDI on 16 bpp surfaces whose tight row pitch isn't DWORD
// aligned. GDI rounds 16 bpp rows up to a DWORD, so 9on12 has to report a
// DWORD aligned pitch for GetDC to address the same bytes as LockRect.

static const char* FormatName(D3DFORMAT format)
{
    switch (format)
    {
    case D3DFMT_R5G6B5: return "R5G6B5";
    case D3DFMT_X1R5G5B5: return "X1R5G5B5";
    case D3DFMT_X8R8G8B8: return "X8R8G8B8";
    default: return "Unknown";
    }
}

static COLORREF Pattern(UINT x, UINT y, UINT seed)
{
    return RGB(((x + y + seed) & 1) ? 255 : 0,
               ((x + 2 * y + seed) & 2) ? 255 : 0,
               ((3 * x + y + seed) & 4) ? 255 : 0);
}

static UINT PackedPixel(COLORREF color, D3DFORMAT format)
{
    const UINT red = GetRValue(color), green = GetGValue(color), blue = GetBValue(color);
    if (format == D3DFMT_R5G6B5)
    {
        return ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3);
    }
    if (format == D3DFMT_X1R5G5B5)
    {
        return ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);
    }
    return (red << 16) | (green << 8) | blue;
}

static void WritePattern(IDirect3DSurface9* surface, UINT seed)
{
    D3DSURFACE_DESC desc = {};
    ASSERT_HRESULT_SUCCEEDED(surface->GetDesc(&desc));

    HDC dc = nullptr;
    ASSERT_HRESULT_SUCCEEDED(surface->GetDC(&dc));
    UINT failedWrites = 0;
    for (UINT y = 0; y < desc.Height; ++y)
    {
        for (UINT x = 0; x < desc.Width; ++x)
        {
            failedWrites += SetPixel(dc, x, y, Pattern(x, y, seed)) == CLR_INVALID;
        }
    }
    ASSERT_HRESULT_SUCCEEDED(surface->ReleaseDC(dc));
    ASSERT_EQ(failedWrites, 0u) << "SetPixel failures";
}

static void VerifyPattern(IDirect3DSurface9* surface, UINT seed)
{
    D3DSURFACE_DESC desc = {};
    ASSERT_HRESULT_SUCCEEDED(surface->GetDesc(&desc));
    const UINT bytesPerPixel = desc.Format == D3DFMT_X8R8G8B8 ? 4 : 2;
    const UINT mask = desc.Format == D3DFMT_R5G6B5 ? 0xffff :
                      desc.Format == D3DFMT_X1R5G5B5 ? 0x7fff : 0xffffff;

    D3DLOCKED_RECT locked = {};
    ASSERT_HRESULT_SUCCEEDED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    UINT lockedMismatches = 0;
    for (UINT y = 0; y < desc.Height; ++y)
    {
        for (UINT x = 0; x < desc.Width; ++x)
        {
            UINT actual = 0;
            std::memcpy(&actual, static_cast<const BYTE*>(locked.pBits) + y * locked.Pitch + x * bytesPerPixel, bytesPerPixel);
            lockedMismatches += (actual & mask) != PackedPixel(Pattern(x, y, seed), desc.Format);
        }
    }
    ASSERT_HRESULT_SUCCEEDED(surface->UnlockRect());

    HDC dc = nullptr;
    ASSERT_HRESULT_SUCCEEDED(surface->GetDC(&dc));
    UINT dcMismatches = 0;
    for (UINT y = 0; y < desc.Height; ++y)
    {
        for (UINT x = 0; x < desc.Width; ++x)
        {
            dcMismatches += GetPixel(dc, x, y) != Pattern(x, y, seed);
        }
    }
    ASSERT_HRESULT_SUCCEEDED(surface->ReleaseDC(dc));

    // Managed surfaces are runtime-owned system memory; their pitch isn't 9on12's.
    if (desc.Pool == D3DPOOL_DEFAULT)
    {
        EXPECT_EQ(locked.Pitch, static_cast<INT>((desc.Width * bytesPerPixel + 3) & ~3u));
    }
    EXPECT_EQ(lockedMismatches, 0u) << "texels in the locked surface that don't match the GDI writes";
    EXPECT_EQ(dcMismatches, 0u) << "pixels read back through GetDC that don't match the GDI writes";
}

using GetDCSurfaceParams = std::tuple<D3DFORMAT, UINT, UINT, bool>;

class GetDCSurface : public TightPitchTest, public ::testing::WithParamInterface<GetDCSurfaceParams>
{
};

TEST_P(GetDCSurface, GdiWritesMatchLockedSurface)
{
    const auto [format, width, height, renderTarget] = GetParam();
    CComPtr<IDirect3DSurface9> surface;
    if (renderTarget)
    {
        ASSERT_HRESULT_SUCCEEDED(Device()->CreateRenderTarget(width, height, format, D3DMULTISAMPLE_NONE, 0, TRUE, &surface, nullptr));
    }
    else
    {
        ASSERT_HRESULT_SUCCEEDED(Device()->CreateOffscreenPlainSurface(width, height, format, D3DPOOL_DEFAULT, &surface, nullptr));
    }

    ASSERT_NO_FATAL_FAILURE(WritePattern(surface, width + height));
    VerifyPattern(surface, width + height);
}

INSTANTIATE_TEST_SUITE_P(
    TightPitch,
    GetDCSurface,
    ::testing::Combine(
        ::testing::Values(D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_X8R8G8B8),
        ::testing::Values(1u, 3u, 31u, 63u, 64u, 65u, 127u),
        ::testing::Values(3u, 64u),
        ::testing::Bool()),
    [](const ::testing::TestParamInfo<GetDCSurfaceParams>& info)
    {
        return std::string(FormatName(std::get<0>(info.param))) + "_" +
            std::to_string(std::get<1>(info.param)) + "x" + std::to_string(std::get<2>(info.param)) +
            (std::get<3>(info.param) ? "_RenderTarget" : "_Offscreen");
    });

using GetDCMipChainParams = std::tuple<D3DFORMAT, UINT, D3DPOOL>;

class GetDCMipChain : public TightPitchTest, public ::testing::WithParamInterface<GetDCMipChainParams>
{
};

// Writes every level before verifying any, to catch writes that land in
// another subresource.
TEST_P(GetDCMipChain, GdiWritesMatchLockedSurface)
{
    const auto [format, width, pool] = GetParam();
    CComPtr<IDirect3DTexture9> texture;
    ASSERT_HRESULT_SUCCEEDED(Device()->CreateTexture(width, 64, 0, pool == D3DPOOL_DEFAULT ? D3DUSAGE_DYNAMIC : 0,
        format, pool, &texture, nullptr));

    std::vector<CComPtr<IDirect3DSurface9>> levels(texture->GetLevelCount());
    for (UINT level = 0; level < levels.size(); ++level)
    {
        ASSERT_HRESULT_SUCCEEDED(texture->GetSurfaceLevel(level, &levels[level]));
        ASSERT_NO_FATAL_FAILURE(WritePattern(levels[level], level));
    }
    for (UINT level = 0; level < levels.size(); ++level)
    {
        SCOPED_TRACE(::testing::Message() << "mip level " << level);
        VerifyPattern(levels[level], level);
    }
}

INSTANTIATE_TEST_SUITE_P(
    TightPitch,
    GetDCMipChain,
    ::testing::Combine(
        ::testing::Values(D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_X8R8G8B8),
        ::testing::Values(127u, 128u),
        ::testing::Values(D3DPOOL_DEFAULT, D3DPOOL_MANAGED)),
    [](const ::testing::TestParamInfo<GetDCMipChainParams>& info)
    {
        return std::string(FormatName(std::get<0>(info.param))) + "_" + std::to_string(std::get<1>(info.param)) +
            (std::get<2>(info.param) == D3DPOOL_DEFAULT ? "_Dynamic" : "_Managed");
    });

class GetDCPitch : public TightPitchTest
{
};

// 8 bpp formats are rounded up to a DWORD too.
TEST_F(GetDCPitch, L8PitchIsDwordAligned)
{
    CComPtr<IDirect3DTexture9> texture;
    ASSERT_HRESULT_SUCCEEDED(Device()->CreateTexture(63, 7, 0, D3DUSAGE_DYNAMIC, D3DFMT_L8, D3DPOOL_DEFAULT, &texture, nullptr));
    for (UINT level = 0; level < texture->GetLevelCount(); ++level)
    {
        D3DSURFACE_DESC desc = {};
        ASSERT_HRESULT_SUCCEEDED(texture->GetLevelDesc(level, &desc));
        D3DLOCKED_RECT locked = {};
        ASSERT_HRESULT_SUCCEEDED(texture->LockRect(level, &locked, nullptr, 0));
        ASSERT_HRESULT_SUCCEEDED(texture->UnlockRect(level));
        EXPECT_EQ(locked.Pitch, static_cast<INT>((desc.Width + 3) & ~3u)) << "mip level " << level;
    }
}
