  FILE FREEFORM = A1E235DE-E825-4591-9623-C43175811826 {
    SECTION UI = "SecParti.cfg"
    SECTION RAW = kunzitePkg/Private/RawFiles/SecParti.cfg
  }

  FILE FREEFORM = 21E9BDD9-6C3F-4F10-84A5-BBEC322741F1 {
    SECTION UI = "uefipil.cfg"
    SECTION RAW = kunzitePkg/Private/RawFiles/uefipil.cfg
  }

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  FILE FREEFORM = DEDCD352-CC56-42C0-B0C8-DA7239E8A8D0 {
    SECTION UI = "Panel_p17_35_0F_0b_amoled_dsc_vid.xml"
    SECTION RAW = kunzitePkg/Private/RawFiles/Panel_p17_35_0F_0b_amoled_dsc_vid.xml
  }

  FILE FREEFORM = 96F81B04-FE66-11EF-B991-4724C72A2317 {
    SECTION UI = "Panel_p17_41_02_0a_amoled_dsc_vid.xml"
    SECTION RAW = kunzitePkg/Private/RawFiles/Panel_p17_41_02_0a_amoled_dsc_vid.xml
  }

  FILE FREEFORM = B246B262-E98C-4626-A83A-C60E831FBEA3 {
    SECTION UI = "Panel_p17_41_0F_0c_amoled_dsc_vid.xml"
    SECTION RAW = kunzitePkg/Private/RawFiles/Panel_p17_41_0F_0c_amoled_dsc_vid.xml
  }

  FILE FREEFORM = 6F25F0D4-2EEB-4121-AE1E-E11B0C4DE9BD {
    SECTION UI = "Panel_p17_dummy_amoled_dsc_vid.xml"
    SECTION RAW = kunzitePkg/Private/RawFiles/Panel_p17_dummy_amoled_dsc_vid.xml
  }
!endif

  FILE FREEFORM = 45FE4B7C-150C-45DA-A021-4BEB2048EC6F {
    SECTION UI = "QcomChargerCfg.cfg"
    SECTION RAW = kunzitePkg/Private/RawFiles/QcomChargerCfg.cfg
  }
