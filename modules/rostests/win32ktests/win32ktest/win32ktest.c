/*
 * PROJECT:     ReactOS win32k tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     User-mode win32ktest miniport/display driver harness
 */

#if !defined(WINVER) || WINVER < 0x0600
#undef WINVER
#define WINVER 0x0600
#endif
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0600
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <initguid.h>
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devguid.h>
#include <stdio.h>
#include <wchar.h>

#define WIN32KTEST_HARDWARE_ID L"Root\\WIN32KTESTMP"
#define WIN32KTEST_ESCAPE 0x10000
#define WIN32KTEST_ESCAPE_RESULT 0x1234

static BOOL
GetInfPath(WCHAR *Path, DWORD PathCount)
{
    WCHAR ModulePath[MAX_PATH];
    WCHAR *Slash;
    DWORD Length;

    Length = GetModuleFileNameW(NULL, ModulePath, ARRAYSIZE(ModulePath));
    if (Length == 0 || Length >= ARRAYSIZE(ModulePath))
    {
        printf("ERROR: GetModuleFileNameW failed (error %lu).\n", GetLastError());
        return FALSE;
    }

    Slash = wcsrchr(ModulePath, L'\\');
    if (Slash == NULL)
    {
        printf("ERROR: Cannot find the harness directory in its module path.\n");
        return FALSE;
    }
    Slash[1] = L'\0';

    Length = GetFullPathNameW(ModulePath, PathCount, Path, NULL);
    if (Length == 0 || Length >= PathCount)
    {
        printf("ERROR: Cannot resolve the harness directory (error %lu).\n", GetLastError());
        return FALSE;
    }

    Length = (DWORD)wcslen(Path);
    if (Length != 0 && Path[Length - 1] != L'\\')
    {
        if (Length + 1 >= PathCount)
        {
            printf("ERROR: The INF path is too long.\n");
            return FALSE;
        }
        Path[Length++] = L'\\';
        Path[Length] = L'\0';
    }

    if (Length + ARRAYSIZE(L"win32ktestmp.inf") > PathCount)
    {
        printf("ERROR: The INF path is too long.\n");
        return FALSE;
    }
    wcscpy(Path + Length, L"win32ktestmp.inf");

    if (GetFileAttributesW(Path) == INVALID_FILE_ATTRIBUTES)
    {
        printf("ERROR: Cannot access INF file '%ls' (error %lu).\n", Path, GetLastError());
        return FALSE;
    }

    return TRUE;
}

static BOOL
CheckReactOSMarker(BOOL *ReactOS)
{
    HKEY Key;
    LONG Result;

    *ReactOS = FALSE;
    Result = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ReactOS", 0,
                           KEY_QUERY_VALUE, &Key);
    if (Result == ERROR_SUCCESS)
    {
        RegCloseKey(Key);
        *ReactOS = TRUE;
        return TRUE;
    }
    if (Result == ERROR_FILE_NOT_FOUND || Result == ERROR_PATH_NOT_FOUND)
        return TRUE;

    printf("ERROR: Could not safely determine whether this is ReactOS "
           "(registry error %ld); refusing to create a device.\n", Result);
    return FALSE;
}

static BOOL
CheckForExistingTestDevice(BOOL *Found)
{
    HDEVINFO DeviceInfoSet;
    SP_DEVINFO_DATA DeviceInfoData;
    WCHAR InstanceId[MAX_DEVICE_ID_LEN];
    DWORD Index;
    BOOL Complete = FALSE;

    *Found = FALSE;
    DeviceInfoSet = SetupDiGetClassDevsW(NULL, NULL, NULL, DIGCF_ALLCLASSES);
    if (DeviceInfoSet == INVALID_HANDLE_VALUE)
    {
        printf("ERROR: Cannot check for an existing test device "
               "(error %lu); refusing to install.\n", GetLastError());
        return FALSE;
    }

    for (Index = 0; ; ++Index)
    {
        DWORD RequiredSize = 0;
        DWORD PropertyType = 0;
        PBYTE HardwareIds = NULL;
        WCHAR *Id;
        BOOL HasProperty;
        DWORD Error;

        Error = ERROR_SUCCESS;
        ZeroMemory(&DeviceInfoData, sizeof(DeviceInfoData));
        DeviceInfoData.cbSize = sizeof(DeviceInfoData);
        if (!SetupDiEnumDeviceInfo(DeviceInfoSet, Index, &DeviceInfoData))
        {
            Error = GetLastError();
            if (Error == ERROR_NO_MORE_ITEMS)
                Complete = TRUE;
            else
                printf("ERROR: Device enumeration failed during the "
                       "pre-install safety check (error %lu).\n", Error);
            break;
        }

        if (!SetupDiGetDeviceInstanceIdW(DeviceInfoSet, &DeviceInfoData,
                                         InstanceId, ARRAYSIZE(InstanceId), NULL))
        {
            Error = GetLastError();
            printf("ERROR: Could not identify an existing device during the "
                   "pre-install safety check (error %lu); refusing to install.\n",
                   Error);
            break;
        }

        if (_wcsnicmp(InstanceId, WIN32KTEST_HARDWARE_ID,
                      ARRAYSIZE(WIN32KTEST_HARDWARE_ID) - 1) == 0 &&
            (InstanceId[ARRAYSIZE(WIN32KTEST_HARDWARE_ID) - 1] == L'\0' ||
             InstanceId[ARRAYSIZE(WIN32KTEST_HARDWARE_ID) - 1] == L'\\'))
        {
            *Found = TRUE;
            Complete = TRUE;
            break;
        }

        HasProperty = SetupDiGetDeviceRegistryPropertyW(
            DeviceInfoSet, &DeviceInfoData, SPDRP_HARDWAREID,
            &PropertyType, NULL, 0, &RequiredSize);
        Error = GetLastError();
        if (!HasProperty && Error == ERROR_INVALID_DATA)
            continue;
        if (HasProperty || Error != ERROR_INSUFFICIENT_BUFFER ||
            RequiredSize < sizeof(WCHAR) ||
            (RequiredSize % sizeof(WCHAR)) != 0)
        {
            printf("ERROR: Could not safely inspect existing device hardware "
                   "IDs (error %lu); refusing to install.\n", Error);
            break;
        }

        HardwareIds = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, RequiredSize);
        if (HardwareIds == NULL)
        {
            printf("ERROR: Out of memory during the pre-install safety check; "
                   "refusing to install.\n");
            break;
        }

        if (!SetupDiGetDeviceRegistryPropertyW(
                DeviceInfoSet, &DeviceInfoData, SPDRP_HARDWAREID,
                &PropertyType, HardwareIds, RequiredSize, NULL) ||
            PropertyType != REG_MULTI_SZ)
        {
            Error = PropertyType == REG_MULTI_SZ ? GetLastError() : ERROR_INVALID_DATA;
            HeapFree(GetProcessHeap(), 0, HardwareIds);
            printf("ERROR: Could not safely read existing device hardware "
                   "IDs (error %lu); refusing to install.\n", Error);
            break;
        }

        Error = ERROR_SUCCESS;
        Id = (WCHAR *)HardwareIds;
        while ((BYTE *)Id < HardwareIds + RequiredSize && *Id != L'\0')
        {
            size_t Remaining =
                (size_t)((HardwareIds + RequiredSize - (BYTE *)Id) / sizeof(WCHAR));
            size_t Length;

            for (Length = 0; Length < Remaining && Id[Length] != L'\0'; ++Length)
                ;
            if (Length == Remaining)
            {
                Error = ERROR_INVALID_DATA;
                break;
            }

            if (_wcsicmp(Id, WIN32KTEST_HARDWARE_ID) == 0)
            {
                *Found = TRUE;
                break;
            }
            Id += Length + 1;
        }

        HeapFree(GetProcessHeap(), 0, HardwareIds);
        if (Error == ERROR_INVALID_DATA)
        {
            printf("ERROR: Malformed device hardware IDs found during the "
                   "pre-install safety check; refusing to install.\n");
            break;
        }
        if (*Found)
        {
            Complete = TRUE;
            break;
        }
    }

    SetupDiDestroyDeviceInfoList(DeviceInfoSet);
    return Complete;
}

static BOOL
FindInstalledDisplay(const WCHAR *InstanceId, WCHAR *DeviceName, DWORD DeviceNameCount)
{
    DISPLAY_DEVICEW Display;
    DWORD Index;

    for (Index = 0; ; ++Index)
    {
        ZeroMemory(&Display, sizeof(Display));
        Display.cb = sizeof(Display);
        if (!EnumDisplayDevicesW(NULL, Index, &Display, 0))
            break;

        if (Display.DeviceID[0] != L'\0' &&
            _wcsicmp(Display.DeviceID, InstanceId) == 0)
        {
            if (wcslen(Display.DeviceName) >= DeviceNameCount)
                return FALSE;
            wcscpy(DeviceName, Display.DeviceName);
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL
InstallSelectedDevice(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData)
{
    static const DI_FUNCTION InstallSteps[] =
    {
        DIF_SELECTBESTCOMPATDRV,
        DIF_ALLOW_INSTALL,
        DIF_NEWDEVICEWIZARD_PREANALYZE,
        DIF_NEWDEVICEWIZARD_POSTANALYZE,
        DIF_INSTALLDEVICEFILES,
        DIF_REGISTER_COINSTALLERS,
        DIF_INSTALLINTERFACES,
        DIF_INSTALLDEVICE,
        DIF_NEWDEVICEWIZARD_FINISHINSTALL,
        DIF_DESTROYPRIVATEDATA
    };
    DWORD Index;

    for (Index = 0; Index < ARRAYSIZE(InstallSteps); ++Index)
    {
        if (!SetupDiCallClassInstaller(InstallSteps[Index],
                                       DeviceInfoSet, DeviceInfoData))
        {
            DWORD Error = GetLastError();
            printf("ERROR: SetupDiCallClassInstaller(%u) failed "
                   "(error %lu / 0x%08lx).\n",
                   InstallSteps[Index], Error, Error);
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL
GetRebootRequirement(HDEVINFO DeviceInfoSet,
                     PSP_DEVINFO_DATA DeviceInfoData,
                     BOOL *RebootRequired)
{
    SP_DEVINSTALL_PARAMS_W Params;

    ZeroMemory(&Params, sizeof(Params));
    Params.cbSize = sizeof(Params);
    if (!SetupDiGetDeviceInstallParamsW(DeviceInfoSet, DeviceInfoData, &Params))
        return FALSE;

    *RebootRequired =
        (Params.Flags & (DI_NEEDRESTART | DI_NEEDREBOOT)) != 0;
    return TRUE;
}

static BOOL
VerifyDeviceRemoved(const WCHAR *InstanceId)
{
    DEVINST DeviceInstance;
    CONFIGRET Result;

    Result = CM_Locate_DevNodeW(&DeviceInstance, (DEVINSTID_W)InstanceId,
                                CM_LOCATE_DEVNODE_PHANTOM);
    if (Result == CR_NO_SUCH_DEVNODE)
    {
        printf("Devnode removal: confirmed absent from the PnP tree.\n");
        return TRUE;
    }

    if (Result == CR_SUCCESS)
        printf("TEARDOWN ERROR: The created devnode is still present in the "
               "PnP tree.\n");
    else
        printf("TEARDOWN ERROR: Could not verify devnode removal "
               "(Configuration Manager error 0x%lx).\n", Result);
    return FALSE;
}

static BOOL
DeviceIsAttachedToDesktop(const WCHAR *InstanceId)
{
    DISPLAY_DEVICEW Display;
    DWORD Index;

    for (Index = 0; ; ++Index)
    {
        ZeroMemory(&Display, sizeof(Display));
        Display.cb = sizeof(Display);
        if (!EnumDisplayDevicesW(NULL, Index, &Display, 0))
            break;

        if (Display.DeviceID[0] != L'\0' &&
            _wcsicmp(Display.DeviceID, InstanceId) == 0)
        {
            return (Display.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) != 0;
        }
    }

    return FALSE;
}

int
main(void)
{
    HDEVINFO DeviceInfoSet = INVALID_HANDLE_VALUE;
    SP_DEVINFO_DATA DeviceInfoData;
    SP_DEVINSTALL_PARAMS_W InstallParams;
    SP_REMOVEDEVICE_PARAMS RemoveParams;
    WCHAR InfPath[MAX_PATH];
    WCHAR InstanceId[MAX_DEVICE_ID_LEN];
    WCHAR DisplayName[CCHDEVICENAME];
    WCHAR HardwareIds[] = WIN32KTEST_HARDWARE_ID L"\0";
    HDC Dc = NULL;
    BOOL DeviceCreated = FALSE;
    BOOL DeviceRegistered = FALSE;
    BOOL DriverInfoListBuilt = FALSE;
    BOOL InstanceIdKnown = FALSE;
    BOOL RemovalSafe = TRUE;
    BOOL InstallRebootKnown = FALSE;
    BOOL RemoveRebootKnown = FALSE;
    BOOL InstallRebootRequired = FALSE;
    BOOL RemoveRebootRequired = FALSE;
    BOOL DeviceRemovalConfirmed = FALSE;
    BOOL ExistingTestDevice = FALSE;
    BOOL TestPassed = FALSE;
    BOOL ReactOS = FALSE;
    DWORD Error;
    int ExitCode = 1;
    int EscapeResult;

    printf("win32ktest user-mode display harness\n");
    if (!CheckReactOSMarker(&ReactOS))
        return 1;
    if (ReactOS)
    {
        printf("ReactOS limitation: win32k cannot hot-add this PDEV and videoprt "
               "does not implement complete PnP removal. Refusing to create "
               "any devnode; this run is explicitly a failure.\n");
        return 1;
    }

    if (!GetInfPath(InfPath, ARRAYSIZE(InfPath)))
        return 1;
    printf("Using INF: %ls\n", InfPath);

    if (!CheckForExistingTestDevice(&ExistingTestDevice))
        goto Cleanup;
    if (ExistingTestDevice)
    {
        printf("ERROR: A preexisting device with hardware ID '%ls' was found; "
               "refusing to create or update any matching device.\n",
               WIN32KTEST_HARDWARE_ID);
        goto Cleanup;
    }

    DeviceInfoSet = SetupDiCreateDeviceInfoList(&GUID_DEVCLASS_DISPLAY, NULL);
    if (DeviceInfoSet == INVALID_HANDLE_VALUE)
    {
        printf("ERROR: SetupDiCreateDeviceInfoList failed (error %lu).\n", GetLastError());
        goto Cleanup;
    }

    ZeroMemory(&DeviceInfoData, sizeof(DeviceInfoData));
    DeviceInfoData.cbSize = sizeof(DeviceInfoData);
    if (!SetupDiCreateDeviceInfoW(DeviceInfoSet,
                                  L"WIN32KTESTMP",
                                  &GUID_DEVCLASS_DISPLAY,
                                  L"win32ktest temporary display",
                                  NULL,
                                  DICD_GENERATE_ID,
                                  &DeviceInfoData))
    {
        printf("ERROR: Could not create a unique root-enumerated device "
               "(error %lu).\n", GetLastError());
        goto Cleanup;
    }
    DeviceCreated = TRUE;

    if (SetupDiGetDeviceInstanceIdW(DeviceInfoSet, &DeviceInfoData,
                                    InstanceId, ARRAYSIZE(InstanceId), NULL))
    {
        InstanceIdKnown = TRUE;
        printf("Created device: %ls\n", InstanceId);
    }
    else
    {
        printf("ERROR: Could not retrieve the created device instance ID "
               "(error %lu).\n", GetLastError());
        goto Cleanup;
    }

    if (!SetupDiSetDeviceRegistryPropertyW(DeviceInfoSet,
                                           &DeviceInfoData,
                                           SPDRP_HARDWAREID,
                                           (PBYTE)HardwareIds,
                                           sizeof(HardwareIds)))
    {
        printf("ERROR: Could not set the device hardware ID (error %lu).\n",
               GetLastError());
        goto Cleanup;
    }

    if (!SetupDiRegisterDeviceInfo(DeviceInfoSet, &DeviceInfoData, 0,
                                   NULL, NULL, NULL))
    {
        printf("ERROR: Could not register the test device (error %lu).\n",
               GetLastError());
        goto Cleanup;
    }
    DeviceRegistered = TRUE;
    ZeroMemory(&InstallParams, sizeof(InstallParams));
    InstallParams.cbSize = sizeof(InstallParams);
    if (!SetupDiGetDeviceInstallParamsW(DeviceInfoSet, &DeviceInfoData,
                                        &InstallParams))
    {
        printf("ERROR: SetupDiGetDeviceInstallParams failed (error %lu).\n",
               GetLastError());
        goto Cleanup;
    }

    InstallParams.Flags |= DI_ENUMSINGLEINF;
    if (wcslen(InfPath) >= ARRAYSIZE(InstallParams.DriverPath))
    {
        printf("ERROR: INF path exceeds SetupAPI's driver path limit.\n");
        goto Cleanup;
    }
    wcscpy(InstallParams.DriverPath, InfPath);
    if (!SetupDiSetDeviceInstallParamsW(DeviceInfoSet, &DeviceInfoData,
                                        &InstallParams))
    {
        printf("ERROR: Could not select the supplied INF (error %lu).\n",
               GetLastError());
        goto Cleanup;
    }

    if (!SetupDiBuildDriverInfoList(DeviceInfoSet, &DeviceInfoData,
                                    SPDIT_COMPATDRIVER))
    {
        printf("ERROR: No compatible driver could be built from the INF "
               "(error %lu).\n", GetLastError());
        goto Cleanup;
    }
    DriverInfoListBuilt = TRUE;

    if (!InstallSelectedDevice(DeviceInfoSet, &DeviceInfoData))
        goto Cleanup;

    InstallRebootKnown = GetRebootRequirement(DeviceInfoSet, &DeviceInfoData,
                                               &InstallRebootRequired);
    if (!InstallRebootKnown)
    {
        Error = GetLastError();
        printf("ERROR: Could not determine whether installation requires a "
               "reboot (error %lu / 0x%08lx).\n", Error, Error);
        goto Cleanup;
    }
    printf("Driver installation completed; installation reboot requirement: %s.\n",
           InstallRebootRequired ? "YES" : "not reported");

    if (!FindInstalledDisplay(InstanceId, DisplayName, ARRAYSIZE(DisplayName)))
    {
        printf("ERROR: The created device was not enumerated as a display "
               "adapter; the harness did not call a display-setting API.\n");
        goto Cleanup;
    }
    printf("Enumerated display: %ls\n", DisplayName);

    Dc = CreateDCW(L"DISPLAY", DisplayName, NULL, NULL);
    if (Dc == NULL)
    {
        printf("ERROR: CreateDCW failed (error %lu).\n", GetLastError());
        goto Cleanup;
    }

    EscapeResult = ExtEscape(Dc, WIN32KTEST_ESCAPE, 0, NULL, 0, NULL);
    if (EscapeResult != WIN32KTEST_ESCAPE_RESULT)
    {
        printf("ERROR: ExtEscape(0x%lx) returned 0x%x; expected 0x%x.\n",
               (unsigned long)WIN32KTEST_ESCAPE, EscapeResult,
               WIN32KTEST_ESCAPE_RESULT);
        goto Cleanup;
    }

    printf("ExtEscape(0x%lx) returned expected value 0x%x.\n",
           (unsigned long)WIN32KTEST_ESCAPE, EscapeResult);
    TestPassed = TRUE;

Cleanup:
    if (Dc != NULL && !DeleteDC(Dc))
    {
        printf("ERROR: DeleteDC failed (error %lu); refusing device removal "
               "while a DC may still be open.\n", GetLastError());
        Dc = NULL;
        TestPassed = FALSE;
        RemovalSafe = FALSE;
    }
    Dc = NULL;

    if (DeviceCreated && !DeviceRegistered)
    {
        printf("TEARDOWN: Device registration did not complete; destroying "
               "the SetupAPI info set without issuing DIF_REMOVE.\n");
        TestPassed = FALSE;
    }

    if (DeviceRegistered)
    {
        if (!RemovalSafe)
        {
            printf("TEARDOWN ERROR: Device left installed because the DC "
                   "could not be released.\n");
            TestPassed = FALSE;
        }
        else if (!InstanceIdKnown)
        {
            printf("TEARDOWN ERROR: Device left installed because its instance "
                   "ID could not be verified.\n");
            TestPassed = FALSE;
        }
        else if (DeviceIsAttachedToDesktop(InstanceId))
        {
            printf("TEARDOWN ERROR: The test display is attached to the "
                   "desktop; it was left installed to avoid disrupting the "
                   "active display.\n");
            TestPassed = FALSE;
        }
        else
        {
            ZeroMemory(&RemoveParams, sizeof(RemoveParams));
            RemoveParams.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            RemoveParams.ClassInstallHeader.InstallFunction = DIF_REMOVE;
            RemoveParams.Scope = DI_REMOVEDEVICE_GLOBAL;
            RemoveParams.HwProfile = 0;

            if (!SetupDiSetClassInstallParamsW(
                    DeviceInfoSet, &DeviceInfoData,
                    (PSP_CLASSINSTALL_HEADER)&RemoveParams,
                    sizeof(RemoveParams)))
            {
                Error = GetLastError();
                printf("TEARDOWN ERROR: Could not configure removal of only "
                       "the created device (error %lu / 0x%08lx).\n",
                       Error, Error);
                TestPassed = FALSE;
            }
            else if (!SetupDiCallClassInstaller(DIF_REMOVE, DeviceInfoSet,
                                                &DeviceInfoData))
            {
                Error = GetLastError();
                printf("TEARDOWN ERROR: Removal of the created device failed "
                       "(error %lu / 0x%08lx); it may remain installed.\n",
                       Error, Error);
                TestPassed = FALSE;
            }
            else
            {
                printf("Removal requested for the device created by this run "
                       "only.\n");
                DeviceRemovalConfirmed = VerifyDeviceRemoved(InstanceId);
                if (!DeviceRemovalConfirmed)
                    TestPassed = FALSE;
            }

            if (GetRebootRequirement(DeviceInfoSet, &DeviceInfoData,
                                     &RemoveRebootRequired))
            {
                RemoveRebootKnown = TRUE;
                printf("Teardown reboot requirement: %s.\n",
                       RemoveRebootRequired ? "YES" : "not reported");
            }
            else
            {
                Error = GetLastError();
                RemoveRebootKnown = FALSE;
                printf("WARNING: Could not determine whether teardown requires "
                       "a reboot (error %lu / 0x%08lx).\n", Error, Error);
            }
        }
    }

    if (DeviceCreated && DeviceRegistered)
    {
        if (InstallRebootKnown)
            printf("Installation reboot requirement: %s.\n",
                   InstallRebootRequired ? "YES" : "not reported");
        else
            printf("Installation reboot requirement: UNKNOWN.\n");
    }

    if (TestPassed &&
        (!InstallRebootKnown || InstallRebootRequired ||
         !RemoveRebootKnown || RemoveRebootRequired ||
         !DeviceRemovalConfirmed))
    {
        printf("FAIL: PASS requires no pending reboot, confirmed devnode "
               "removal, and verified driver-image unload.\n");
        TestPassed = FALSE;
    }

    if (TestPassed)
    {
        printf("FAIL: Actual unload of both win32ktestmp.sys and "
               "win32ktestdd.dll was not verified; no PASS is reported.\n");
        TestPassed = FALSE;
    }
    else
    {
        printf("FAIL: harness did not complete successfully. Check teardown "
               "and reboot messages above.\n");
    }

    if (DeviceInfoSet != INVALID_HANDLE_VALUE)
    {
        if (DriverInfoListBuilt)
            SetupDiDestroyDriverInfoList(DeviceInfoSet, &DeviceInfoData,
                                         SPDIT_COMPATDRIVER);
        SetupDiDestroyDeviceInfoList(DeviceInfoSet);
    }

    return ExitCode;
}
