// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.
#pragma once

#include <windows.h>
#include <atlbase.h>
#include <d3d9.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <d3d9on12.h>

#include <gtest/gtest.h>

// A D3D9 device created through Direct3DCreate9On12 on the d3d9on12.dll under
// test, shared by every test in the process.
class D3D9On12Test : public ::testing::Test
{
public:
    static IDirect3D9* D3D9();
    static IDirect3DDevice9* Device();
    static ID3D12Device* Device12();

    // True if the underlying D3D12 device supports unrestricted buffer/texture
    // copy pitches, which give 9on12 resources tight row pitches.
    static bool UnrestrictedCopyPitchSupported();

protected:
    void SetUp() override;

    // Fails the test if the D3D12 debug layer reported errors during it.
    void TearDown() override;

private:
    UINT64 m_firstDebugMessage = 0;
};

// Tests that exercise tight row pitches. Skipped when the device doesn't
// support them, since 9on12 then keeps the 256-byte aligned pitches.
class TightPitchTest : public D3D9On12Test
{
protected:
    void SetUp() override;
};
