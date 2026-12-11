# win32ktestmp

This is a software-only XPDM miniport for `win32ktestdd.dll`. The supplied INF
matches `ROOT\WIN32KTESTMP`; stage it together with `win32ktestmp.sys` and
`win32ktestdd.dll`, then create and install a root-enumerated Display device
using SetupAPI. Installation alone does not attach it to the desktop. Windows
Vista additionally requires a compatible XPDM display configuration and
appropriate driver signing policy; this package has no signature or catalog.
Build `win32ktestmp_package` to stage the drivers, INF and harness together in this
directory's build-tree `package` subdirectory. ReactOS test media and
`ROSTESTS_INSTALL` also place them together.

The adapter exposes one 640x480, 32-bit RGB mode and one monitor without EDID.
It has no hardware, scanout, acceleration, palette, framebuffer, or configurable
modes. Video-memory map and unmap IOCTLs are unsupported; the display driver
must use its own software surface.

Dynamic installation, desktop attachment, removal and reload have not been
verified on either OS. In particular, ReactOS currently leaves
`VideoPnpNotifyCallout` unimplemented, and its video port forwards
`IRP_MN_REMOVE_DEVICE` without detaching or deleting the adapter FDO; its
unload routine is empty. Win32k also deliberately does not unload display
driver images because reloading them currently fails. The miniport cannot
correct these lifecycle blockers. Do not assume hot attachment, clean removal,
or unload/reinstall works there.
