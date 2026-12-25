APRIORI DXE {
  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf
!if $(USE_CUSTOM_DISPLAY_DRIVER) == 0
  INF SiliciumPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif
  INF QcomPkg/Drivers/IortDtDxe/IortDtDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/EnvDxe/EnvDxe.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/SmemDxe/SmemDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/DALSYSDxe/DALSYSDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/HWIODxe/HWIODxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ChipInfoDxe/ChipInfoDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/PlatformInfoDxe/PlatformInfoDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/HALIOMMUDxe/HALIOMMUDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ULogDxe/ULogDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/IPCCDxe/IPCCDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/GLinkDxe/GLinkDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/CmdDbDxe/CmdDbDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/PwrUtilsDxe/PwrUtilsDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/NpaDxe/NpaDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/RpmhDxe/RpmhDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/VcsDxe/VcsDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ClockDxe/ClockDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ICBDxe/ICBDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ShmBridgeDxe/ShmBridgeDxeLA.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/TzDxe/ScmDxeLA.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/TLMMDxe/TLMMDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/I2CDxe/I2CDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/SPMIDxe/SPMIDxe.inf

  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf

  # PmicDxeLa requires gEfiAcpiSdtProtocolGuid in the kunzite firmware.
  INF MdeModulePkg/Universal/Acpi/AcpiTableDxe/AcpiTableDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/PmicDxe/PmicDxeLa.inf

  INF MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf
  INF MdeModulePkg/Universal/Disk/PartitionDxe/PartitionDxe.inf
  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/SdccDxe/SdccDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UFSDxe/UFSDxe.inf


  INF FatPkg/EnhancedFatDxe/Fat.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/TzDxe/TzDxeLA.inf

  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/DDRInfoDxe/DDRInfoDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/FeatureEnablerDxe/FeatureEnablerDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF kunzitePkg/Private/QcomPkg/Drivers/DisplayDxe/DisplayDxe.inf
!endif

  INF kunzitePkg/Private/QcomPkg/Drivers/PILProxyDxe/PILProxyDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/PILDxe/PILDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/SPSSDxe/SPSSDxe.inf

  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf
  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf
  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/SPIDxe/SPIDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/PmicGlinkDxe/PmicGlinkDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UsbPwrCtrlDxe/UsbPwrCtrlDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/QcomChargerDxe/QcomChargerDxeLA.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ChargerExDxe/ChargerExDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/XhciPciEmulationDxe/XhciPciEmulationDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/XhciDxe/XhciDxe.inf

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/UsbMsdDxe/UsbMsdDxe.inf

  INF kunzitePkg/Private/QcomPkg/Drivers/UsbDeviceDxe/UsbDeviceDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UsbConfigDxe/UsbConfigDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UsbInitDxe/UsbInitDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/TsensDxe/TsensDxe.inf
!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF kunzitePkg/Private/QcomPkg/Drivers/CPRDxe/CPRDxe.inf
!endif
  INF kunzitePkg/Private/QcomPkg/Drivers/GpiDxe/GpiDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/UCDxe/UCDxe.inf
  INF kunzitePkg/Private/QcomPkg/Drivers/RNGDxe/RngDxe.inf

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF MdeModulePkg/Universal/Console/GraphicsConsoleDxe/GraphicsConsoleDxe.inf
}
