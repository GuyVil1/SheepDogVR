#include "d3d12_diagnostics.h"

#include <SDL3/SDL.h>

#if defined(_WIN32)
#include <windows.h>
#include <d3d12.h>

typedef HRESULT (WINAPI *SdwD3D12GetDebugInterface)(REFIID riid, void **ppvDebug);

static int Sdw_D3D12DiagnosticsRequested()
{
    const char *enabled = SDL_getenv("SDW_D3D12_DEBUG");
    const char *vrEnabled = SDL_getenv("SDW_VR_D3D12_DEBUG");
    return (enabled && enabled[0] == '1') || (vrEnabled && vrEnabled[0] == '1');
}

int SDW_D3D12_PrepareDiagnostics(const char *driver)
{
    static int prepared;
    HMODULE d3d12;
    SdwD3D12GetDebugInterface getDebugInterface;
    ID3D12Debug *debug = NULL;
    ID3D12Debug1 *debug1 = NULL;
    ID3D12DeviceRemovedExtendedDataSettings *dred = NULL;
    HRESULT hr;

    if (prepared || !driver || SDL_strcmp(driver, "direct3d12") != 0 || !Sdw_D3D12DiagnosticsRequested())
        return 0;
    prepared = 1;

    d3d12 = LoadLibraryA("d3d12.dll");
    if (!d3d12) {
        SDL_Log("SheepDogVR D3D12 diagnostics: d3d12.dll could not be loaded");
        return 0;
    }
    getDebugInterface = (SdwD3D12GetDebugInterface)GetProcAddress(d3d12, "D3D12GetDebugInterface");
    if (!getDebugInterface) {
        SDL_Log("SheepDogVR D3D12 diagnostics: D3D12GetDebugInterface is unavailable");
        return 0;
    }

    hr = getDebugInterface(__uuidof(ID3D12Debug), (void **)&debug);
    if (SUCCEEDED(hr) && debug) {
        debug->EnableDebugLayer();
        if (SUCCEEDED(debug->QueryInterface(__uuidof(ID3D12Debug1), (void **)&debug1)) && debug1) {
            debug1->SetEnableGPUBasedValidation(TRUE);
            debug1->Release();
            SDL_Log("SheepDogVR D3D12 diagnostics: debug layer and GPU-based validation enabled");
        } else {
            SDL_Log("SheepDogVR D3D12 diagnostics: debug layer enabled; GPU-based validation unavailable");
        }
        debug->Release();
    } else {
        SDL_Log("SheepDogVR D3D12 diagnostics: debug layer unavailable (HRESULT 0x%08lX)", (unsigned long)hr);
    }

    hr = getDebugInterface(__uuidof(ID3D12DeviceRemovedExtendedDataSettings), (void **)&dred);
    if (SUCCEEDED(hr) && dred) {
        dred->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
        dred->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
        dred->Release();
        SDL_Log("SheepDogVR D3D12 diagnostics: DRED auto breadcrumbs and page-fault reporting enabled");
    } else {
        SDL_Log("SheepDogVR D3D12 diagnostics: DRED settings unavailable (HRESULT 0x%08lX)", (unsigned long)hr);
    }
    return 1;
}

#else

int SDW_D3D12_PrepareDiagnostics(const char *driver)
{
    (void)driver;
    return 0;
}

#endif
