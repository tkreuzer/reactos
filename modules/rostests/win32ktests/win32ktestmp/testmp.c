/*
 * PROJECT:     ReactOS win32k tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Software-only XPDM video miniport
 */

#include <ntddk.h>
#include <dderror.h>
#define __BROKEN__
#include <miniport.h>
#include <video.h>
#include <devioctl.h>

#define TEST_WIDTH  640
#define TEST_HEIGHT 480
#define TEST_STRIDE (TEST_WIDTH * 4)

static VOID
TestGetModeInformation(PVIDEO_MODE_INFORMATION Mode)
{
    VideoPortZeroMemory(Mode, sizeof(*Mode));
    Mode->Length = sizeof(*Mode);
    Mode->ModeIndex = 0;
    Mode->VisScreenWidth = TEST_WIDTH;
    Mode->VisScreenHeight = TEST_HEIGHT;
    Mode->ScreenStride = TEST_STRIDE;
    Mode->NumberOfPlanes = 1;
    Mode->BitsPerPlane = 32;
    Mode->Frequency = 60;
    Mode->XMillimeter = 169;
    Mode->YMillimeter = 127;
    Mode->NumberRedBits = 8;
    Mode->NumberGreenBits = 8;
    Mode->NumberBlueBits = 8;
    Mode->RedMask = 0x00ff0000;
    Mode->GreenMask = 0x0000ff00;
    Mode->BlueMask = 0x000000ff;
    Mode->AttributeFlags = VIDEO_MODE_COLOR | VIDEO_MODE_GRAPHICS |
                           VIDEO_MODE_NO_OFF_SCREEN;
    Mode->VideoMemoryBitmapWidth = TEST_WIDTH;
    Mode->VideoMemoryBitmapHeight = TEST_HEIGHT;
}

static VP_STATUS NTAPI
TestFindAdapter(PVOID HwDeviceExtension,
                PVOID HwContext,
                PWSTR ArgumentString,
                PVIDEO_PORT_CONFIG_INFO ConfigInfo,
                PUCHAR Again)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwContext);
    UNREFERENCED_PARAMETER(ArgumentString);

    if (ConfigInfo->Length < sizeof(*ConfigInfo))
        return ERROR_INVALID_PARAMETER;

    *Again = FALSE;
    return NO_ERROR;
}

static BOOLEAN NTAPI
TestInitialize(PVOID HwDeviceExtension)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    return TRUE;
}

static BOOLEAN NTAPI
TestStartIO(PVOID HwDeviceExtension, PVIDEO_REQUEST_PACKET Request)
{
    PSTATUS_BLOCK Status = Request->StatusBlock;
    PVIDEO_NUM_MODES NumModes;
    ULONG Mode;

    UNREFERENCED_PARAMETER(HwDeviceExtension);

    Status->Status = NO_ERROR;
    Status->Information = 0;

    switch (Request->IoControlCode)
    {
        case IOCTL_VIDEO_QUERY_NUM_AVAIL_MODES:
            if (Request->OutputBufferLength < sizeof(*NumModes))
                goto BufferTooSmall;
            NumModes = Request->OutputBuffer;
            NumModes->NumModes = 1;
            NumModes->ModeInformationLength = sizeof(VIDEO_MODE_INFORMATION);
            Status->Information = sizeof(*NumModes);
            break;

        case IOCTL_VIDEO_QUERY_AVAIL_MODES:
        case IOCTL_VIDEO_QUERY_CURRENT_MODE:
            if (Request->OutputBufferLength < sizeof(VIDEO_MODE_INFORMATION))
                goto BufferTooSmall;
            TestGetModeInformation(Request->OutputBuffer);
            Status->Information = sizeof(VIDEO_MODE_INFORMATION);
            break;

        case IOCTL_VIDEO_SET_CURRENT_MODE:
            if (Request->InputBufferLength < sizeof(VIDEO_MODE))
                goto BufferTooSmall;
            Mode = ((PVIDEO_MODE)Request->InputBuffer)->RequestedMode;
            if ((Mode & ~(VIDEO_MODE_MAP_MEM_LINEAR | VIDEO_MODE_NO_ZERO_MEMORY)) != 0)
            {
                Status->Status = ERROR_INVALID_PARAMETER;
                break;
            }
            break;

        case IOCTL_VIDEO_RESET_DEVICE:
            break;

        case IOCTL_VIDEO_GET_CHILD_STATE:
            if (Request->OutputBufferLength < sizeof(ULONG))
                goto BufferTooSmall;
            *(PULONG)Request->OutputBuffer = VIDEO_CHILD_ACTIVE;
            Status->Information = sizeof(ULONG);
            break;

        default:
            Status->Status = ERROR_INVALID_FUNCTION;
            break;
    }

    return TRUE;

BufferTooSmall:
    Status->Status = ERROR_INSUFFICIENT_BUFFER;
    return TRUE;
}

static VP_STATUS NTAPI
TestSetPowerState(PVOID HwDeviceExtension, ULONG HwId,
                  PVIDEO_POWER_MANAGEMENT VideoPowerControl)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwId);
    UNREFERENCED_PARAMETER(VideoPowerControl);
    return NO_ERROR;
}

static VP_STATUS NTAPI
TestGetPowerState(PVOID HwDeviceExtension, ULONG HwId,
                  PVIDEO_POWER_MANAGEMENT VideoPowerControl)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(HwId);
    UNREFERENCED_PARAMETER(VideoPowerControl);
    return ERROR_DEVICE_REINITIALIZATION_NEEDED;
}

static VP_STATUS NTAPI
TestGetChildDescriptor(PVOID HwDeviceExtension,
                       PVIDEO_CHILD_ENUM_INFO ChildEnumInfo,
                       PVIDEO_CHILD_TYPE VideoChildType,
                       PUCHAR ChildDescriptor,
                       PULONG UId,
                       PULONG Unused)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);

    if (ChildEnumInfo->Size < sizeof(*ChildEnumInfo))
        return VIDEO_ENUM_NO_MORE_DEVICES;
    if (ChildEnumInfo->ChildIndex == 0)
        return VIDEO_ENUM_INVALID_DEVICE;
    if (ChildEnumInfo->ChildIndex == DISPLAY_ADAPTER_HW_ID)
    {
        *VideoChildType = VideoChip;
        *UId = DISPLAY_ADAPTER_HW_ID;
        *Unused = 0;
        return VIDEO_ENUM_MORE_DEVICES;
    }
    if (ChildEnumInfo->ChildIndex != 1)
        return VIDEO_ENUM_NO_MORE_DEVICES;

    *VideoChildType = Monitor;
    *UId = 1;
    *Unused = 0;
    if (ChildDescriptor && ChildEnumInfo->ChildDescriptorSize)
        VideoPortZeroMemory(ChildDescriptor, ChildEnumInfo->ChildDescriptorSize);
    return VIDEO_ENUM_MORE_DEVICES;
}

ULONG NTAPI
DriverEntry(PVOID Context1, PVOID Context2)
{
    VIDEO_HW_INITIALIZATION_DATA InitData;

    VideoPortZeroMemory(&InitData, sizeof(InitData));
    InitData.HwInitDataSize = sizeof(InitData);
    InitData.HwDeviceExtensionSize = sizeof(UCHAR);
    InitData.HwFindAdapter = TestFindAdapter;
    InitData.HwInitialize = TestInitialize;
    InitData.HwStartIO = TestStartIO;
    InitData.HwSetPowerState = TestSetPowerState;
    InitData.HwGetPowerState = TestGetPowerState;
    InitData.HwGetVideoChildDescriptor = TestGetChildDescriptor;
    return VideoPortInitialize(Context1, Context2, &InitData, NULL);
}