#ifndef SDW_D3D12_DIAGNOSTICS_H
#define SDW_D3D12_DIAGNOSTICS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Enables the Windows D3D12 debug facilities before SDL creates its device.
 * The function is intentionally a no-op unless SDW_D3D12_DEBUG=1 (or the VR
 * alias SDW_VR_D3D12_DEBUG=1) is present. */
int SDW_D3D12_PrepareDiagnostics(const char *driver);

#ifdef __cplusplus
}
#endif

#endif
