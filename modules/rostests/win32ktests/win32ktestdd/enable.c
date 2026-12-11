#include <stdarg.h>
#include <windef.h>
#include <wingdi.h>
#include <winddi.h>
#include <string.h>

#define WIN32KTEST_ESCAPE 0x10000
#define WIN32KTEST_ESCAPE_RESULT 0x1234
#define WIN32KTEST_ALLOC_TAG 'dTkW'
#define WIN32KTEST_DEVICE_NAME L"win32ktestdd"
#define WIN32KTEST_DEFAULT_WIDTH 640
#define WIN32KTEST_DEFAULT_HEIGHT 480
#define WIN32KTEST_DEFAULT_REFRESH 60
#define WIN32KTEST_MAX_DIMENSION 8192

typedef struct _WIN32KTEST_PDEV
{
    HDEV hdev;
    HSURF hsurf;
    HPALETTE hpalDefault;
    PVOID pvBits;
    LONG lDelta;
    SIZEL sizl;
} WIN32KTEST_PDEV, *PWIN32KTEST_PDEV;

DHPDEV APIENTRY
DrvEnablePDEV(
    DEVMODEW *pdm,
    LPWSTR pwszLogAddress,
    ULONG cPat,
    HSURF *phsurfPatterns,
    ULONG cjCaps,
    ULONG *pdevcaps,
    ULONG cjDevInfo,
    DEVINFO *pdi,
    HDEV hdev,
    LPWSTR pwszDeviceName,
    HANDLE hDriver);

VOID APIENTRY
DrvCompletePDEV(DHPDEV dhpdev, HDEV hdev);

VOID APIENTRY
DrvDisablePDEV(DHPDEV dhpdev);

HSURF APIENTRY
DrvEnableSurface(DHPDEV dhpdev);

VOID APIENTRY
DrvDisableSurface(DHPDEV dhpdev);

BOOL APIENTRY
DrvAssertMode(DHPDEV dhpdev, BOOL enable);

ULONG APIENTRY
DrvEscape(
    SURFOBJ *pso,
    ULONG iEsc,
    ULONG cjIn,
    PVOID pvIn,
    ULONG cjOut,
    PVOID pvOut);

VOID APIENTRY
DrvDisableDriver(VOID);

ULONG APIENTRY
DrvGetModes(HANDLE hDriver, ULONG cjSize, DEVMODEW *pdm);

static DRVFN g_DrvFunctions[] =
{
    { INDEX_DrvEnablePDEV, (PFN)DrvEnablePDEV },
    { INDEX_DrvCompletePDEV, (PFN)DrvCompletePDEV },
    { INDEX_DrvDisablePDEV, (PFN)DrvDisablePDEV },
    { INDEX_DrvEnableSurface, (PFN)DrvEnableSurface },
    { INDEX_DrvDisableSurface, (PFN)DrvDisableSurface },
    { INDEX_DrvAssertMode, (PFN)DrvAssertMode },
    { INDEX_DrvEscape, (PFN)DrvEscape },
    { INDEX_DrvDisableDriver, (PFN)DrvDisableDriver },
    { INDEX_DrvGetModes, (PFN)DrvGetModes },
};

BOOL APIENTRY
DrvEnableDriver(
    ULONG iEngineVersion,
    ULONG cj,
    DRVENABLEDATA *pded)
{
    UNREFERENCED_PARAMETER(iEngineVersion);

    if (pded == NULL || cj < sizeof(*pded))
        return FALSE;

    pded->iDriverVersion = DDI_DRIVER_VERSION_NT5;
    pded->c = sizeof(g_DrvFunctions) / sizeof(g_DrvFunctions[0]);
    pded->pdrvfn = g_DrvFunctions;
    return TRUE;
}

DHPDEV APIENTRY
DrvEnablePDEV(
    DEVMODEW *pdm,
    LPWSTR pwszLogAddress,
    ULONG cPat,
    HSURF *phsurfPatterns,
    ULONG cjCaps,
    ULONG *pdevcaps,
    ULONG cjDevInfo,
    DEVINFO *pdi,
    HDEV hdev,
    LPWSTR pwszDeviceName,
    HANDLE hDriver)
{
    WIN32KTEST_PDEV *pdev;
    GDIINFO gdiInfo;
    DEVINFO devInfo;
    ULONG i;

    UNREFERENCED_PARAMETER(pwszLogAddress);
    UNREFERENCED_PARAMETER(pwszDeviceName);
    UNREFERENCED_PARAMETER(hDriver);

    if (pdevcaps == NULL || pdi == NULL ||
        cjCaps < sizeof(ULONG) || cjDevInfo < sizeof(ULONG))
    {
        return NULL;
    }

    pdev = EngAllocMem(FL_ZERO_MEMORY, sizeof(*pdev), WIN32KTEST_ALLOC_TAG);
    if (pdev == NULL)
        return NULL;

    pdev->hdev = hdev;
    pdev->sizl.cx = WIN32KTEST_DEFAULT_WIDTH;
    pdev->sizl.cy = WIN32KTEST_DEFAULT_HEIGHT;

    if (pdm != NULL && (pdm->dmFields & DM_PELSWIDTH) &&
        (pdm->dmFields & DM_PELSHEIGHT) &&
        pdm->dmPelsWidth > 0 && pdm->dmPelsHeight > 0 &&
        pdm->dmPelsWidth <= WIN32KTEST_MAX_DIMENSION &&
        pdm->dmPelsHeight <= WIN32KTEST_MAX_DIMENSION)
    {
        pdev->sizl.cx = (LONG)pdm->dmPelsWidth;
        pdev->sizl.cy = (LONG)pdm->dmPelsHeight;
    }

    memset(&gdiInfo, 0, sizeof(gdiInfo));
    gdiInfo.ulVersion = GDI_DRIVER_VERSION;
    gdiInfo.ulTechnology = DT_RASDISPLAY;
    gdiInfo.ulHorzRes = pdev->sizl.cx;
    gdiInfo.ulVertRes = pdev->sizl.cy;
    gdiInfo.cBitsPixel = 32;
    gdiInfo.cPlanes = 1;
    gdiInfo.ulNumColors = 0xFFFFFFFF;
    gdiInfo.ulLogPixelsX = 96;
    gdiInfo.ulLogPixelsY = 96;
    gdiInfo.ulAspectX = 0x24;
    gdiInfo.ulAspectY = 0x24;
    gdiInfo.ulAspectXY = 0x33;
    gdiInfo.xStyleStep = 1;
    gdiInfo.yStyleStep = 1;
    gdiInfo.denStyleStep = 3;
    gdiInfo.ulPrimaryOrder = PRIMARY_ORDER_CBA;
    gdiInfo.ulHTPatternSize = HT_PATSIZE_4x4_M;
    gdiInfo.ulHTOutputFormat = HT_FORMAT_32BPP;
    gdiInfo.ulBltAlignment = 1;

    memset(&devInfo, 0, sizeof(devInfo));
    devInfo.iDitherFormat = BMF_32BPP;
    devInfo.lfDefaultFont.lfHeight = -12;
    devInfo.lfDefaultFont.lfWeight = FW_NORMAL;
    devInfo.lfDefaultFont.lfCharSet = DEFAULT_CHARSET;
    devInfo.lfDefaultFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
    devInfo.lfDefaultFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    devInfo.lfDefaultFont.lfQuality = DEFAULT_QUALITY;
    devInfo.lfDefaultFont.lfPitchAndFamily = VARIABLE_PITCH | FF_DONTCARE;
    memcpy(devInfo.lfDefaultFont.lfFaceName, L"System", sizeof(L"System"));
    devInfo.lfAnsiVarFont = devInfo.lfDefaultFont;
    devInfo.lfAnsiFixFont = devInfo.lfDefaultFont;
    devInfo.lfAnsiFixFont.lfPitchAndFamily = FIXED_PITCH | FF_DONTCARE;
    memcpy(devInfo.lfAnsiFixFont.lfFaceName, L"Courier", sizeof(L"Courier"));

    pdev->hpalDefault = EngCreatePalette(PAL_BITFIELDS,
                                         0,
                                         NULL,
                                         0x00FF0000,
                                         0x0000FF00,
                                         0x000000FF);
    if (pdev->hpalDefault == NULL)
    {
        EngFreeMem(pdev);
        return NULL;
    }
    devInfo.hpalDefault = pdev->hpalDefault;

    memcpy(pdevcaps, &gdiInfo, min(cjCaps, sizeof(gdiInfo)));
    memcpy(pdi, &devInfo, min(cjDevInfo, sizeof(devInfo)));

    if (phsurfPatterns != NULL)
    {
        for (i = 0; i < cPat; ++i)
            phsurfPatterns[i] = NULL;
    }

    return (DHPDEV)pdev;
}

VOID APIENTRY
DrvCompletePDEV(DHPDEV dhpdev, HDEV hdev)
{
    PWIN32KTEST_PDEV pdev = (PWIN32KTEST_PDEV)dhpdev;

    if (pdev != NULL)
        pdev->hdev = hdev;
}

VOID APIENTRY
DrvDisableSurface(DHPDEV dhpdev)
{
    PWIN32KTEST_PDEV pdev = (PWIN32KTEST_PDEV)dhpdev;

    if (pdev != NULL && pdev->hsurf != NULL)
    {
        EngDeleteSurface(pdev->hsurf);
        pdev->hsurf = NULL;
    }

    if (pdev != NULL && pdev->pvBits != NULL)
    {
        EngFreeMem(pdev->pvBits);
        pdev->pvBits = NULL;
        pdev->lDelta = 0;
    }
}

VOID APIENTRY
DrvDisablePDEV(DHPDEV dhpdev)
{
    PWIN32KTEST_PDEV pdev = (PWIN32KTEST_PDEV)dhpdev;

    if (pdev == NULL)
        return;

    DrvDisableSurface(dhpdev);
    if (pdev->hpalDefault != NULL)
    {
        EngDeletePalette(pdev->hpalDefault);
        pdev->hpalDefault = NULL;
    }
    EngFreeMem(pdev);
}

BOOL APIENTRY
DrvAssertMode(DHPDEV dhpdev, BOOL enable)
{
    UNREFERENCED_PARAMETER(dhpdev);
    UNREFERENCED_PARAMETER(enable);
    return TRUE;
}

HSURF APIENTRY
DrvEnableSurface(DHPDEV dhpdev)
{
    PWIN32KTEST_PDEV pdev = (PWIN32KTEST_PDEV)dhpdev;
    HSURF hsurf;
    PVOID pvBits;
    ULONG stride, cbBits;

    if (pdev == NULL || pdev->hdev == NULL || pdev->hsurf != NULL)
        return NULL;

    if ((ULONG)pdev->sizl.cx > 0xFFFFFFFFUL / 4)
        return NULL;
    stride = (ULONG)pdev->sizl.cx * 4;
    if ((ULONG)pdev->sizl.cy > 0xFFFFFFFFUL / stride)
        return NULL;
    cbBits = stride * (ULONG)pdev->sizl.cy;

    pvBits = EngAllocMem(FL_ZERO_MEMORY, cbBits, WIN32KTEST_ALLOC_TAG);
    if (pvBits == NULL)
        return NULL;

    hsurf = EngCreateDeviceSurface((DHSURF)pdev, pdev->sizl, BMF_32BPP);
    if (hsurf == NULL)
    {
        EngFreeMem(pvBits);
        return NULL;
    }

    if (!EngModifySurface(hsurf,
                          pdev->hdev,
                          0,
                          0,
                          (DHSURF)pdev,
                          pvBits,
                          (LONG)stride,
                          NULL))
    {
        EngDeleteSurface(hsurf);
        EngFreeMem(pvBits);
        return NULL;
    }

    pdev->hsurf = hsurf;
    pdev->pvBits = pvBits;
    pdev->lDelta = (LONG)stride;
    return hsurf;
}

ULONG APIENTRY
DrvEscape(
    SURFOBJ *pso,
    ULONG iEsc,
    ULONG cjIn,
    PVOID pvIn,
    ULONG cjOut,
    PVOID pvOut)
{
    UNREFERENCED_PARAMETER(pso);
    UNREFERENCED_PARAMETER(cjIn);
    UNREFERENCED_PARAMETER(pvIn);
    UNREFERENCED_PARAMETER(cjOut);
    UNREFERENCED_PARAMETER(pvOut);

    if (iEsc == WIN32KTEST_ESCAPE)
        return WIN32KTEST_ESCAPE_RESULT;

    return 0;
}

VOID APIENTRY
DrvDisableDriver(VOID)
{
}

ULONG APIENTRY
DrvGetModes(HANDLE hDriver, ULONG cjSize, DEVMODEW *pdm)
{
    DEVMODEW devMode;

    UNREFERENCED_PARAMETER(hDriver);

    if (pdm == NULL)
        return sizeof(devMode);

    if (cjSize < sizeof(devMode))
        return 0;

    memset(&devMode, 0, sizeof(devMode));
    memcpy(devMode.dmDeviceName,
           WIN32KTEST_DEVICE_NAME,
           sizeof(WIN32KTEST_DEVICE_NAME));
    devMode.dmSpecVersion = DM_SPECVERSION;
    devMode.dmDriverVersion = DM_SPECVERSION;
    devMode.dmSize = sizeof(devMode);
    devMode.dmBitsPerPel = 32;
    devMode.dmPelsWidth = WIN32KTEST_DEFAULT_WIDTH;
    devMode.dmPelsHeight = WIN32KTEST_DEFAULT_HEIGHT;
    devMode.dmDisplayFrequency = WIN32KTEST_DEFAULT_REFRESH;
    devMode.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT |
                       DM_DISPLAYFREQUENCY | DM_DISPLAYFLAGS;

    memcpy(pdm, &devMode, sizeof(devMode));
    return sizeof(devMode);
}
