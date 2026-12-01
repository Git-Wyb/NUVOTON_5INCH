
usbser.sys is required for USB Virtual COM device.[USB 虚拟 COM 设备需要 usbser.sys。]
It is included by windows operation system and could be found at \WINDOWS\system32\drivers
or \i386\driver.cab
[它包含在 Windows 操作系统中，可在 \WINDOWS\system32\drivers 或 \i386\driver.cab 中找到。]

To install the VCOM driver, user must find usbser.sys on their OS first and copy it to the same directory with Nuvoton CDC INF file. Finally install the driver manually when windows request to install the VCOM device driver.
[要安装 VCOM 驱动程序，用户必须先在操作系统中找到 usbser.sys，并将其复制到与 Nuvoton CDC INF 文件相同的目录中。最后，当 Windows 提示安装 VCOM 设备驱动程序时，手动安装该驱动程序。]