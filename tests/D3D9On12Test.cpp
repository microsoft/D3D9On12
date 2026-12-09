// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.
#include "D3D9On12Test.h"

#include <cstdio>
#include <string>

extern "C" __declspec(dllexport) extern const UINT D3D12SDKVersion = D3D12_AGILITY_SDK_VERSION;
extern "C" __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";

static std::wstring g_driverPath;
static std::wstring g_warpPath;
static bool g_debugLayer = false;

static CComPtr<IDirect3D9> g_d3d9;
static CComPtr<IDirect3DDevice9> g_device;
static CComPtr<ID3D12Device> g_device12;
static CComPtr<ID3D12InfoQueue> g_infoQueue;
static bool g_unrestrictedCopyPitch = false;

class D3D9On12Environment : public ::testing::Environment
{
public:
    void SetUp() override
    {
        // d3d9.dll loads d3d9on12.dll by name, so preloading the driver under
        // test makes this process use it instead of the system driver.
        HMODULE driver = LoadLibraryExW(g_driverPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        ASSERT_NE(driver, nullptr) << "LoadLibraryExW failed with error " << GetLastError();
        wchar_t loadedPath[MAX_PATH] = {};
        GetModuleFileNameW(driver, loadedPath, MAX_PATH);
        std::printf("d3d9on12.dll: %ls\n", loadedPath);

        HMODULE warp = nullptr;
        if (!g_warpPath.empty())
        {
            std::printf("d3d10warp.dll: %ls\n", g_warpPath.c_str());
            warp = LoadLibraryExW(g_warpPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            ASSERT_NE(warp, nullptr) << "LoadLibraryExW failed with error " << GetLastError();
        }

        if (g_debugLayer)
        {
            CComPtr<ID3D12Debug> debug;
            ASSERT_HRESULT_SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)));
            debug->EnableDebugLayer();
        }

        D3D9ON12_ARGS args = {};
        args.Enable9On12 = TRUE;
        g_d3d9.Attach(Direct3DCreate9On12(D3D_SDK_VERSION, &args, 1));
        ASSERT_NE(g_d3d9, nullptr) << "Direct3DCreate9On12 failed";

        D3DADAPTER_IDENTIFIER9 adapter = {};
        ASSERT_HRESULT_SUCCEEDED(g_d3d9->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapter));
        std::printf("Adapter: %s (vendor %04lx, device %04lx)\n", adapter.Description, adapter.VendorId, adapter.DeviceId);

        D3DPRESENT_PARAMETERS present = {};
        present.Windowed = TRUE;
        present.SwapEffect = D3DSWAPEFFECT_DISCARD;
        present.hDeviceWindow = GetDesktopWindow();
        ASSERT_HRESULT_SUCCEEDED(g_d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, present.hDeviceWindow,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING, &present, &g_device));
        ASSERT_EQ(GetModuleHandleW(L"d3d9on12.dll"), driver) << "d3d9.dll loaded a different d3d9on12.dll";
        if (warp)
        {
            ASSERT_TRUE(adapter.VendorId == 0x1414 && adapter.DeviceId == 0x8c) << "--warp needs WARP to be the default D3D9 adapter";
            ASSERT_EQ(GetModuleHandleW(L"d3d10warp.dll"), warp) << "D3D12 loaded a different d3d10warp.dll";
        }

        HMODULE core = GetModuleHandleW(L"D3D12Core.dll");
        wchar_t corePath[MAX_PATH] = {};
        if (core)
        {
            GetModuleFileNameW(core, corePath, MAX_PATH);
        }
        std::printf("D3D12Core.dll: %ls\n", corePath);

        CComPtr<IDirect3DDevice9On12> interop;
        ASSERT_HRESULT_SUCCEEDED(g_device->QueryInterface(IID_PPV_ARGS(&interop)));
        ASSERT_HRESULT_SUCCEEDED(interop->GetD3D12Device(IID_PPV_ARGS(&g_device12)));

        D3D12_FEATURE_DATA_D3D12_OPTIONS13 options13 = {};
        g_unrestrictedCopyPitch = SUCCEEDED(g_device12->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS13, &options13, sizeof(options13))) &&
            options13.UnrestrictedBufferTextureCopyPitchSupported;
        std::printf("UnrestrictedBufferTextureCopyPitchSupported: %d\n", g_unrestrictedCopyPitch);

        if (g_debugLayer)
        {
            ASSERT_HRESULT_SUCCEEDED(g_device12->QueryInterface(IID_PPV_ARGS(&g_infoQueue)));
        }
    }

    void TearDown() override
    {
        g_infoQueue.Release();
        g_device12.Release();
        g_device.Release();
        g_d3d9.Release();
    }
};

IDirect3D9* D3D9On12Test::D3D9()
{
    return g_d3d9;
}

IDirect3DDevice9* D3D9On12Test::Device()
{
    return g_device;
}

ID3D12Device* D3D9On12Test::Device12()
{
    return g_device12;
}

bool D3D9On12Test::UnrestrictedCopyPitchSupported()
{
    return g_unrestrictedCopyPitch;
}

void D3D9On12Test::SetUp()
{
    ASSERT_NE(g_device, nullptr) << "No D3D9 device; see the environment setup failure";
    if (g_infoQueue)
    {
        g_infoQueue->ClearStoredMessages();
    }
}

void D3D9On12Test::TearDown()
{
    if (!g_infoQueue)
    {
        return;
    }

    for (UINT64 i = 0; i < g_infoQueue->GetNumStoredMessages(); ++i)
    {
        SIZE_T size = 0;
        ASSERT_HRESULT_SUCCEEDED(g_infoQueue->GetMessage(i, nullptr, &size));
        std::string storage(size, '\0');
        D3D12_MESSAGE* message = reinterpret_cast<D3D12_MESSAGE*>(storage.data());
        ASSERT_HRESULT_SUCCEEDED(g_infoQueue->GetMessage(i, message, &size));
        if (message->Severity == D3D12_MESSAGE_SEVERITY_ERROR || message->Severity == D3D12_MESSAGE_SEVERITY_CORRUPTION)
        {
            ADD_FAILURE() << "D3D12 debug layer: " << message->pDescription;
        }
    }
}

void TightPitchTest::SetUp()
{
    D3D9On12Test::SetUp();
    if (HasFatalFailure())
    {
        return;
    }
    if (!UnrestrictedCopyPitchSupported())
    {
        GTEST_SKIP() << "UnrestrictedBufferTextureCopyPitchSupported is required for tight row pitches";
    }
}

int wmain(int argc, wchar_t** argv)
{
    ::testing::InitGoogleTest(&argc, argv);

    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    g_driverPath = exePath;
    g_driverPath.resize(g_driverPath.find_last_of(L'\\') + 1);
    g_driverPath += L"d3d9on12.dll";

    const std::wstring driverArg = L"--d3d9on12=";
    for (int i = 1; i < argc; ++i)
    {
        const std::wstring arg = argv[i];
        if (arg == L"--debug-layer")
        {
            g_debugLayer = true;
        }
        else if (arg == L"--warp")
        {
            g_warpPath = exePath;
            g_warpPath.resize(g_warpPath.find_last_of(L'\\') + 1);
            g_warpPath += L"WARP\\d3d10warp.dll";
        }
        else if (arg.compare(0, driverArg.size(), driverArg) == 0)
        {
            g_driverPath = arg.substr(driverArg.size());
        }
        else
        {
            std::printf("Unknown argument: %ls\n"
                "Usage: d3d9on12test [gtest options] [--d3d9on12=<path to d3d9on12.dll>] [--debug-layer] [--warp]\n", argv[i]);
            return 2;
        }
    }

    ::testing::AddGlobalTestEnvironment(new D3D9On12Environment);
    return RUN_ALL_TESTS();
}
