# win32ktest user-mode harness

Run `win32ktest.exe` elevated with `win32ktestmp.inf`, `win32ktestmp.sys`, and
`win32ktestdd.dll` beside it. The harness creates a uniquely identified
root-enumerated Display devnode, selects the driver from that full INF path,
enumerates the resulting display, and checks escape `0x10000` for result
`0x1234`. Before creating anything, it scans all devnodes and refuses
to run if the instance ID or hardware IDs already match `ROOT\WIN32KTESTMP`.
Installation is directed at the newly created devnode; it does not use the
hardware-ID-wide `UpdateDriverForPlugAndPlayDevices` API.

It does not call display-configuration APIs. It releases its DC before
requesting removal of only its own devnode, and leaves the device installed if
the DC cannot be released, its instance ID cannot be verified, or it is
attached to the desktop. It reports restart requirements and teardown errors.
It checks whether the devnode disappears. The staged OEM driver package may
remain installed.

ReactOS is detected through `HKLM\SOFTWARE\ReactOS`; registry errors other than
the marker being absent abort before device creation. Detected ReactOS runs fail
before creating a devnode because current win32k cannot hot-add a PDEV and
videoprt does not implement complete PnP removal.

The harness reports reboot status separately and never infers image unload from
a stopped service or pending reboot. It does not independently verify unload of
both `win32ktestmp.sys` and `win32ktestdd.dll`, so even a successful escape and
devnode removal is reported as failure rather than PASS. Vista installations
may also be blocked by driver-signing policy or display-driver compatibility.
