# Mutable global definitions by storage owner

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/globals.md)

Find a name here, then use [state ownership](state.md) to find who may change it.
The link is the **definition site**, not a claim of exclusive write access. For
example, the eight `aciCurCreditsNN` integers belong to one logical balance.
Names repeat where different files have private storage. A mutable pointer to
constant data still counts. A definition need not be live: compare the header
`gqObj` with the local in [xtInitApplication](../../../src/road.cpp#L573).

**Scope: 1,475 definitions.** Linux Debug, default CMake options, target `vangers`
and its in-tree library objects. To reproduce, export CMake compile commands,
build that target and take only entries whose object was built in a fresh build
(98 translation units here). Parse each with libclang using its defines, include
paths and standard, skipping function bodies. Walk translation unit, namespace
and linkage scopes; keep project variable definitions including file statics,
discard top-level const objects and arrays of const elements, deduplicate by
file, line and name. Cross-check externally visible data symbols with `nm -C`
on those objects. This is a source index, not the linker map: no declarations
alone, class members, function-local statics, other configurations, external
dependencies, tests or standalone tools. Regenerate counts when changing scope.

### Shared state outside the count

Function-local statics are not per instance. Examples from the same build:

- [`GetTargetName`](../../../src/terra/vmap.cpp#L142) resets on null, takes
  the first name as the path source and reuses one buffer for later names.
  [Terrain cache enumeration](../../../src/terra/vmap.cpp#L180) relies on this order.
- [`Object::direct_keyboard_control`](../../../src/3d/dynamics.cpp#L2898)
  has distinct forward and reverse delay counters shared across calls, not
  stored on the controlled vehicle.
- [`VangerUnit::Quant`](../../../src/units/mechos.cpp#L4836) keeps the pending
  send flag and server time query timestamp in the function. Replacing the
  active unit does not construct new copies of these values.

## Driver, camera and timing (103)

**[src/palette.cpp](../../../src/palette.cpp)** (10)

`offset`, `PAL_AMPL`, `PAL_BLUE`, `PAL_GREEN`, `PAL_MAX`, `PAL_RED`, `PAL_SPEED`, `PAL_TERRAIN`,
`PAL_WAVE_TERRAIN`, `palTr`

**[src/road.cpp](../../../src/road.cpp)** (90)

`_Timer_`, `actQuantFrame`, `AuxRqCounter`, `AVInotFound`, `AVInotFoundMSS`, `beebos`,
`camera_zoom_dirty`, `CO`, `ColorShow`, `COMPAS_RIGHT`, `curGMap`, `CurrentWorld`, `Dead`,
`debug_view`, `DepthShow`, `DIBLog`, `emode`, `ErrHExcept`, `ErrorVideoMss`, `ExclusiveLog`,
`FirstDraw`, `fps_frame`, `fps_start`, `fps_string`, `frame`, `gameDQuantFrame`,
`GameOverTrigger`, `GameQuantReturnValue`, `Geo`, `host_name`, `host_port`, `idOS`,
`inHighPriority`, `inTRall`, `IsMainMenu`, `loadingStatus`, `MainRqCounter`, `mapFName`,
`message_mode`, `MLQuantFrame`, `MMXsuppress`, `msg_buf`, `MuteLog`, `network_log`, `nVER`,
`page`, `palbuf`, `palbufA`, `palbufBlack`, `palbufC`, `palbufInt`, `palbufOrg`, `PalIterLock`,
`Pause`, `prev_frame_time`, `Quit`, `RAM16`, `realRNDVAL`, `Redraw`, `RNDVAL`, `roadFNTname`,
`setTimerLog`, `shotNum`, `ShowImageKeyFlag`, `ShowImageMouseFlag`, `SI`, `SkipCD`, `SkipShow`,
`speed_correction_enabled`, `StandLog`, `StartMainQuantFlag`, `stop_all_except_me`, `sysfont`,
`TimerMode`, `TotalDrawFlag`, `uvsQuantFrame`, `Verbose`, `view_lock`, `vSoundOFF`, `vSoundON`,
`winVideo`, `WorldPrm`, `XSIDE`, `XSIZE`, `YSIDE`, `YSIZE`, `zchatFNTname`, `zchatfont`,
`zoom_delta`, `zoom_threshold`

**[src/runtime.h](../../../src/runtime.h)** (3)

`GAME_TIME_COEFF`, `gqObj`, `RTO_GAME_QUANT_TIMER`

## Universe and dialogue (107)

**[src/uvs/diagen.cpp](../../../src/uvs/diagen.cpp)** (21)

`ArgData`, `checkStatus`, `ClearStatus`, `CmdData`, `dgAbortStatus`, `dgD`, `dgLevel`, `dgMood`,
`dgSyntaxError`, `enter_sStatus`, `eventOUT`, `FBox`, `isLoading`, `loadedVersion`, `MP_GAME`,
`oldVersion`, `Qcode`, `Query`, `singleRandAvailable`, `solidQ`, `wasRubeecated`

**[src/uvs/screen.cpp](../../../src/uvs/screen.cpp)** (10)

`ICON_CARAVAN`, `ICON_FLY_FARMER`, `ICON_GAMER`, `ICON_GSLAVE`, `ICON_KILLER`, `ICON_RANGER`,
`ICON_SLAVE`, `ICON_TABU`, `ICON_THIEF`, `scrTable`

**[src/uvs/univang.cpp](../../../src/uvs/univang.cpp)** (76)

`_pe_`, `_ps_`, `BIOS_NAMES`, `BunchTail`, `c_A_Number`, `c_All_Number`, `c_R_Number`,
`c_S_Number`, `ChainMap`, `ConTimer`, `currentVanger`, `cVngNumber`, `deleteETail`,
`DollyIndex`, `DollyTail`, `EscaveTail`, `ETail`, `GAME_RAITING`, `GamePoint`, `Gamer`,
`GamerResult`, `GCharItem`, `GeneralMapReload`, `GGamer`, `GGamerMechos`, `GItem`, `GMechos`,
`GTreasureItem`, `lastMechos`, `MAX_ITEM_TYPE`, `MAX_MECHOS_CONSTRACTOR`, `MAX_MECHOS_MAIN`,
`MAX_MECHOS_RAFFA`, `MAX_MECHOS_TYPE`, `MAX_PART_MACHOS`, `MAX_TABUTASK`, `PassageTail`,
`PrmFileName`, `PrmGameName`, `PrmNoneGame`, `PrmSignature`, `PrmTargetName`,
`PrmTargetWorkName`, `PrmWrongMsg`, `PrmWrongValue`, `RACE_WAIT`, `SpotTail`, `TabuTable`,
`TabuTaskTypeTail`, `uvsBunchNumber`, `uvsCurrentCycle`, `uvsCurrentWorldUnable`,
`uvsCurrentWorldUnableBefore`, `uvsEndHarvest`, `uvsFirstTime`, `uvsGamerWaitGame`,
`uvsGoodsON`, `uvsItemTable`, `uvsKronActive`, `uvsLastEscaveName`, `uvsLoadVersion`,
`uvsMechosTable`, `uvsNetworkChangeWorld`, `uvsPoponkaID`, `uvsPriceList`, `uvsQuantFlag`,
`uvsQuantity`, `uvsRandomWorld`, `uvsTabuTaskFlag`, `uvsTabuTaskX`, `uvsTabuTaskY`,
`uvsTownName`, `uvsUnikumeMechos`, `uvsVersion`, `WorldTable`, `WorldTail`

## Inventory and location interface (193)

**[src/actint/aci_scr.cpp](../../../src/actint/aci_scr.cpp)** (8)

`aciCurCredits00`, `acsBackupStr`, `acsFirstRedraw`, `acsFntTable`, `acsInputFlag`,
`acsInputTimer`, `acsScrD`, `acsSequenceCounter`

**[src/actint/actint.cpp](../../../src/actint/actint.cpp)** (52)

`aCellFrame`, `aCellSize`, `aci_CellSize`, `aci_curLocationID`, `aci_curLocationName`,
`aci_iScreenID`, `aci_iscrPal`, `aci_ivMapName`, `aci_SecondMatrixID`, `aci_tmp`, `aci_tmp_max`,
`aciBufRedrawFlag`, `aciColorSchemes`, `aciColSchemeLen`, `aciCurArmor`, `aciCurColorScheme`,
`aciCurCredits01`, `aciCurDominance`, `aciCurDvcResource`, `aciCurEnergy`, `aciCurFrame`,
`aciCurJumpCount`, `aciCurJumpImpulse`, `aciCurLoad`, `aciCurLuck`, `aciCurTime`,
`aciCurWpnResource`, `aciMaxArmor`, `aciMaxDvcResource`, `aciMaxEnergy`, `aciMaxJumpCount`,
`aciMaxJumpImpulse`, `aciMaxLoad`, `aciMaxWpnResource`, `aciMechMessiahEvent`,
`aciNumColSchemes`, `aciPickupDevices`, `aciPickupItems`, `aciPrevDominance`,
`aciPrevJumpCount`, `aciPrevLuck`, `aciProtractorEvent`, `aciTeleportEvent`, `aciTextColBright`,
`aciTextColBrightDelta`, `aciTextEndFlag`, `actIntPal`, `backupMatrix`, `curItemID`,
`curMatrixID`, `iCellSize`, `prevWorld`

**[src/actint/actintml.cpp](../../../src/actint/actintml.cpp)** (4)

`aciML_D`, `aciML_ShutdownCount`, `aciML_ToolzerON`, `aciML_ToolzerRadius`

**[src/actint/ascr_fnc.cpp](../../../src/actint/ascr_fnc.cpp)** (87)

`aciAutoRun`, `aciAutoSaveFlag`, `aciBadPhraseFlag`, `aciBreathFlag`, `aciCurAviIndex`,
`aciCurAviIndexDelta`, `aciCurCredits02`, `aciCurMechosID`, `aciCurRaceInfo`, `aciCurRaceType`,
`aciDgPostfix`, `aciDgPrefix`, `aciEndSpeech`, `aciEscaveDead`, `aciEscaveEmpty`,
`aciGamerColor`, `aciImgText`, `aciItmTextQueue`, `aciItmTextQueueCur`, `aciItmTextQueueSize`,
`aciKeyboardLocked`, `aciLoadLog`, `aciMapVngColors`, `aciMouseFlagL`, `aciMouseFlagR`,
`aciRacingFlag`, `aciShopMenuLog`, `aciSpeechBegLocked`, `aciSpeechEndLocked`, `aciSpeechMode`,
`aciSpeechSeq`, `aciSpeechStarted`, `aciSTR_AIR_RESERVE`, `aciSTR_AUTOSAVE`, `aciSTR_BROKEN`,
`aciSTR_BURST`, `aciSTR_Checkpoints`, `aciSTR_DAMAGE`, `aciSTR_DAY`, `aciSTR_DOMINANCE`,
`aciSTR_EMPTY_SLOT`, `aciSTR_ENERGY_SHIELD`, `aciSTR_IN_PACK`, `aciSTR_LOAD`, `aciSTR_LOSSES`,
`aciSTR_LUCK`, `aciSTR_MECHANIC_ARMOR`, `aciSTR_MINUTES`, `aciSTR_NO_CASH`, `aciSTR_OFF`,
`aciSTR_ON`, `aciSTR_PICKUP_ITEMS_OFF`, `aciSTR_PICKUP_WEAPONS_OFF`, `aciSTR_PRICE`,
`aciSTR_PutThis`, `aciSTR_RESTORING_SPEED`, `aciSTR_RESTRICTIONS`, `aciSTR_SECONDS`,
`aciSTR_SHOTS`, `aciSTR_SPIRAL_CAPACITY`, `aciSTR_STATISTICS`, `aciSTR_UNDEFINED_PRICE`,
`aciSTR_UNNAMED_SAVE`, `aciSTR_VELOCITY`, `aciSTR_Ware1`, `aciSTR_Ware2`, `aciSTR_WINS`,
`aciSTR_WORKING_TIME`, `aciTreeData`, `aciWorldIndex`, `aciXConv`, `aCosTable`, `acsAllocFlag`,
`acsCurrentSlotID`, `acsCurrentSlotNum`, `acsScreenID`, `actintActiveFlag`, `actIntLog`,
`actintLowResFlag`, `aIndArrowBML`, `aIndBackBML`, `aIndDataBML`, `aInitFlag`, `aScrFonts`,
`aScrFonts32`, `aSinTable`, `iShopItem`

**[src/actint/ascript.cpp](../../../src/actint/ascript.cpp)** (30)

`aBt`, `aciBM`, `aciBM_it`, `aciCurCredits03`, `aInd`, `aOptIDs`, `aScrDisp`, `bmlObj`, `cP`,
`curMatrix`, `curMode`, `curScheme`, `fnMnu`, `fnMnuItm`, `ibsObj`, `invItm`, `invMat`, `iPl`,
`iScreenFlag`, `locData`, `locSh`, `mlData`, `mlDataSet`, `mlEv`, `mlEvComm`, `mlEvSeq`,
`mlItm`, `upMenuFlag`, `wData`, `wMap`

**[src/actint/chtree.cpp](../../../src/actint/chtree.cpp)** (2)

`aciCurCredits04`, `aciXData`

**[src/actint/sscript.cpp](../../../src/actint/sscript.cpp)** (10)

`aciCurCredits05`, `acsEndBlockMode`, `acsEv`, `acsEvComm`, `acsFrameSeq`, `acsObj`,
`acsOptIDs`, `acsRes`, `acsScr`, `acsScriptMode`

## Screen, menus and input (265)

**[src/iscreen/controls.cpp](../../../src/iscreen/controls.cpp)** (1)

`iControlsObj`

**[src/iscreen/hfont.cpp](../../../src/iscreen/hfont.cpp)** (1)

`HFntSign`

**[src/iscreen/i_chat.cpp](../../../src/iscreen/i_chat.cpp)** (30)

`aciChatColors0`, `aciChatColors1`, `counterColor`, `counterColorI`, `cursorColor`,
`cursorColorI`, `cursorWidth`, `iChatBackLog`, `iChatButtons`, `iChatColors`, `iChatCursorFlag`,
`iChatCursorTimer`, `iChatExit`, `iChatFilter`, `iChatFilterID`, `iChatHistory`, `iChatInput`,
`iChatInputPrev`, `iChatMUTE`, `iChatON`, `iChatSkip`, `iChatWorlds`, `iScreenChat`,
`scrollBgColor`, `scrollBgColorI`, `scrollColor`, `scrollColorI`, `scrollSizeX`,
`selectionColor`, `selectionColorI`

**[src/iscreen/iextern.cpp](../../../src/iscreen/iextern.cpp)** (17)

`AVI_index`, `iControlsStr`, `iCurMultiGame`, `iHallPlaces`, `iLanguageIndex`, `iMemoryIndex`,
`iMP_Games`, `iNumPlayers`, `iPlaces`, `iPlayerRatings`, `iPlayers`, `iResults`, `iScrOpt`,
`iSoundIndex`, `iSoundVolume`, `iSoundVolumeMax`, `STR_NONE1`

**[src/iscreen/ikeys.cpp](../../../src/iscreen/ikeys.cpp)** (2)

`KeyBuf`, `KeyType`

**[src/iscreen/iml.cpp](../../../src/iscreen/iml.cpp)** (16)

`ActiveTerrain`, `CurrentTerrain`, `imlChannel`, `imlLocked`, `imlMode`, `imlPauseMode`,
`imlQueue`, `imlTable`, `MaxiLevel`, `maxRad`, `MiniLevel`, `ML_FRAME_DELTA`, `ML_FRAME_SIZE`,
`ML_FRAME_TERRAIN`, `xRad`, `yRad`

**[src/iscreen/iscr_fnc.cpp](../../../src/iscreen/iscr_fnc.cpp)** (120)

`aciCurCredits07`, `aMouseFrames`, `aMouseSize`, `aMouseSizeX`, `aMouseSizeY`, `CurPlayerName`,
`CurServerName`, `HFntTable`, `iAbortGameFlag`, `iAbortGameMode`, `iCDTrackLog`, `iCurHall`,
`iCurServer`, `iEndGameFlag`, `iEscaveTimer`, `iFirstInit`, `iFirstServerPtr`,
`iFirstServerSearch`, `iForcedExitFlag`, `iFrameCount`, `iFrameFlag`, `iMouseFrames`,
`iMouseLPressFlag`, `iMousePrevX`, `iMousePrevY`, `iMouseRPressFlag`, `iMouseSize`,
`iMouseSizeX`, `iMouseSizeY`, `iMouseX`, `iMouseY`, `iMultiFlag`, `iNumFonts`, `iPause`,
`iProxyPort`, `iProxyPortStrTerr`, `iProxyPortTerr`, `iProxyServer`, `iProxyServerStrTerr`,
`iProxyServerTerr`, `iProxyTerrFlag`, `iProxyUsage`, `iResBuf`, `iScreenActive`, `iScreenLog`,
`iScrFontTable`, `iscrPal`, `iServerPort`, `iSlotNumber`, `iStartupLog`, `iSTR_All`,
`iSTR_BACKGROUND`, `iSTR_Black`, `iSTR_Blue`, `iSTR_Camouflage`, `iSTR_Checkpoints_Number`,
`iSTR_CleanUp`, `iSTR_CLEAR_LOG`, `iSTR_COLOR_BLACK_CHAR`, `iSTR_COLOR_BLUE_CHAR`,
`iSTR_COLOR_CAMOUFLAGE_CHAR`, `iSTR_COLOR_GRAY_CHAR`, `iSTR_COLOR_GREEN_CHAR`,
`iSTR_COLOR_ORANGE_CHAR`, `iSTR_COLOR_PATROL_CHAR`, `iSTR_COLOR_RED_CHAR`,
`iSTR_COLOR_WHITE_CHAR`, `iSTR_COLOR_YELLOW_CHAR`, `iSTR_DefaultPassword`, `iSTR_EMPTY_SLOT`,
`iSTR_Gray`, `iSTR_Green`, `iSTR_LEAVE_CHAT`, `iSTR_MBytes`, `iSTR_MP_1st_part_delivery`,
`iSTR_MP_2nd_part_delivery`, `iSTR_MP_Deaths`, `iSTR_MP_Deaths_rate`, `iSTR_MP_DeathTimeMax`,
`iSTR_MP_DeathTimeMin`, `iSTR_MP_Kills`, `iSTR_MP_Kills_rate`, `iSTR_MP_Max_checkpoint_time`,
`iSTR_MP_Max_delivery_time`, `iSTR_MP_Mechos_assembled_in`, `iSTR_MP_Mechos_frame`,
`iSTR_MP_Min_checkpoint_time`, `iSTR_MP_Min_delivery_time`, `iSTR_MP_StolenWares`,
`iSTR_MP_Total_time`, `iSTR_MP_Ware01_Delivery`, `iSTR_MP_Ware02_Delivery`,
`iSTR_MP_Wares_lost`, `iSTR_MUTE_ALL`, `iSTR_NONE`, `iSTR_Orange`, `iSTR_Patrol`, `iSTR_Red`,
`iSTR_SpaceInUse`, `iSTR_White`, `iSTR_WORLD_ARK_A_ZNOY_CHAR`, `iSTR_WORLD_BOOZEENA_CHAR`,
`iSTR_WORLD_FOSTRAL_CHAR`, `iSTR_WORLD_GLORX_CHAR`, `iSTR_WORLD_HMOK_CHAR`,
`iSTR_WORLD_KHOX_CHAR`, `iSTR_WORLD_NECROSS_CHAR`, `iSTR_WORLD_NONE_CHAR`,
`iSTR_WORLD_THREALL_CHAR`, `iSTR_WORLD_WEEXOW_CHAR`, `iSTR_WORLD_XPLO_CHAR`, `iSTR_Yellow`,
`iTheEND`, `iVideoPath`, `iVideoPathDefault`, `MouseFrames`, `MouseSize`, `MouseSize2`,
`MouseSizeX`, `MouseSizeY`

**[src/iscreen/iscreen.cpp](../../../src/iscreen/iscreen.cpp)** (13)

`aciCurCredits06`, `BackupStr`, `CurEvComm`, `EventFlag`, `iEvLineID`, `iHeapOffs`, `iHeapSize`,
`iMemHeap`, `iScrDisp`, `iScreenLastInput`, `iScreenOffs`, `iScreenOffsDelta`,
`iScreenTargetOffs`

**[src/iscreen/iscript.cpp](../../../src/iscreen/iscript.cpp)** (23)

`curID_List`, `DefFont`, `DefLevel`, `DefSpace`, `iCurID`, `iCurObjType`, `iElAvi`, `iElBmp`,
`iElem`, `iElS_Str`, `iElScr`, `iElStr`, `iElTerr`, `iEv`, `iEvComm`, `iScr`, `iScrObj`, `iStk`,
`iTrig`, `ObjIDSize`, `ObjTable`, `OptIDs`, `text_obj`

**[src/iscreen/ivmap.cpp](../../../src/iscreen/ivmap.cpp)** (23)

`iBEGCOLOR`, `iclip_mask_y`, `iENDCOLOR`, `ilightCLR`, `ilightCLRmaterial`, `iMAP_POWER_Y`,
`imap_size_y`, `ioffset`, `iPAL_AMPL`, `iPAL_BLUE`, `iPAL_GREEN`, `iPAL_MAX`, `iPAL_RED`,
`iPAL_SPEED`, `iPAL_TERRAIN`, `iPAL_WAVE_TERRAIN`, `ipalbuf`, `ipalbufOrg`, `ipalCLR`,
`ishadowParent`, `iV_POWER`, `iV_SIZE`, `ivMap`

**[src/iscreen/script.cpp](../../../src/iscreen/script.cpp)** (7)

`BSCR_SIGN`, `INC_STR`, `script`, `sHeapOffs`, `sHeapSize`, `sMemHeap`, `StripChars`

**[src/xgamepad.cpp](../../../src/xgamepad.cpp)** (12)

`active_gamepad`, `active_gamepad_id`, `confirm_action_down`, `confirm_pressed`,
`cursor_remainder_x`, `cursor_remainder_y`, `focus_navigation_active`, `gamepad_initialized`,
`message_handler_registered`, `pause_action_down`, `previous_cursor_time`, `quant_registered`

## Live world and dispatchers (247)

**[src/units/effect.cpp](../../../src/units/effect.cpp)** (6)

`effectRNDVAL`, `SPScaleMap`, `SPTorXSize`, `SPTorYSize`, `SPViewX`, `SPViewY`

**[src/units/hobj.cpp](../../../src/units/hobj.cpp)** (79)

`actCurrentViewDolly`, `actCurrentViewObject`, `actCurrentViewStuff`, `ActD`, `aiCutDominance`,
`aiCutLuck`, `aiMessageBuffer`, `aiMessageData`, `aiMessageQueue`, `aiNumMessage`, `BackD`,
`BulletD`, `BulletUpdateFreq`, `ChangeWorldConstraction`, `ChangeWorldSkipQuant`, `ClefD`,
`CurrentWorldLightParam`, `DebrisD`, `DebrisUpdateFreq`, `DeltaWorldLightParam`, `EffD`,
`FarmerD`, `FirstColorPlace`, `FishD`, `GameBulletData`, `GameBulletNum`, `GameD`, `GameOverID`,
`GameOverText`, `GeneralLoadReleaseFlag`, `GeneralSystemSkip`, `GlobalFuryLevel`,
`GlobalStationID`, `HideTrack`, `HordeD`, `HordeSourceD`, `HordeUpdateFreq`, `InsectD`, `ItemD`,
`JumpBallUpdateFreq`, `JumpD`, `LastColorPlace`, `LocalNetEnvironment`, `LocalStationCounter`,
`LocalStationID`, `MapD`, `MaxOxigenBar`, `ModelD`, `NetGlobalTime`, `NetworkLoadEnable`,
`NewWorldX`, `NewWorldY`, `NumLocationData`, `NumLocationID`, `NumSkipLocation`,
`NumUnitMatrix`, `palbufSrc`, `PalCD`, `PassageBmpNum`, `PassageBmpPrev`, `PassageImageData`,
`ProtoCryptTable`, `ProtoCryptTableSize`, `PTrack_mask_y`, `RealNumLocation`,
`ShadowColorTable`, `SkipLocationName`, `stuff_ID_offsets`, `StuffUpdateFreq`,
`TerrainAlphaTable`, `TrackName`, `TurnSideX`, `TurnSideY`, `WorldBorderEnable`,
`WorldLightParam`, `WorldPalCurrent`, `WorldPalData`, `WorldPalNum`, `zGameBirthTime`

**[src/units/items.cpp](../../../src/units/items.cpp)** (13)

`BULLET_CONTROL_MODE_NAME`, `BULLET_ID_NAME`, `BULLET_SHOW_ID_NAME`, `BULLET_TARGET_MODE_NAME`,
`DevicetStorageID`, `GeneralMousePoint`, `GloryPlaceData`, `GloryPlaceNum`, `GloryRnd`,
`SkyFarmerWayTable`, `SkyFarmerWayTableSize`, `UsedCheckNum`, `WeaponWaitTime`

**[src/units/mechos.cpp](../../../src/units/mechos.cpp)** (99)

`A_vibration`, `AdvancedView`, `aiFactorData`, `aiGlobalEventData`, `aiHotBugAdd00`,
`aiHotBugAdd01`, `aiHotBugAdd02`, `aiHotBugAdd03`, `aiHotBugData00`, `aiHotBugData01`,
`aiHotBugData02`, `aiHotBugData03`, `aiNumGlobalEvent`, `aiReadEvent`, `aiStatusEmptyCount`,
`aiStatusEmptyTime`, `aiStatusEscaveEmpty`, `aiStatusIncubatorCount`,
`aiStatusIncubatorEmptyCount`, `aiStatusLastEscave`, `aiStatusPodishCount`,
`aiStatusPodishEmptyCount`, `aiStatusPrevY`, `aiWriteEvent`, `alpha_vibration`,
`AUTOMATIC_WORLD_INDEX`, `camera_drag`, `camera_dragi`, `camera_drags`, `camera_dragt`,
`camera_dragz`, `camera_mi`, `camera_mii`, `camera_mis`, `camera_mit`, `camera_miz`,
`camera_moving_log`, `camera_moving_xy_enable`, `camera_moving_z_enable`,
`camera_rotate_enable`, `camera_s`, `camera_slope_enable`, `camera_slope_min`, `camera_t`,
`camera_turn_impulse`, `camera_vi`, `camera_vibration_x`, `camera_vibration_y`, `camera_vmax`,
`camera_vs`, `camera_vs_min`, `camera_vt`, `camera_vt_min`, `camera_vx`, `camera_vy`,
`camera_vz`, `camera_vz_min`, `camera_x`, `camera_X_prev`, `camera_y`, `camera_Y_prev`,
`camera_z`, `camera_zmax`, `camera_zmin`, `ChangeArmor`, `ChangeEnergy`, `CHECK_BSIGN_DATA`,
`CHECK_BSIGN_INDEX`, `CompasObj`, `DbgCheckEnable`, `max_time_vibration`, `MaxKillTime`,
`MaxLifeTime`, `MinKillTime`, `MinLifeTime`, `NetworkEscaveName`, `NumHumanModel`,
`oscillar_vibration`, `PrevKillTime`, `PrevLifeTime`, `RaceTxtBuff`, `RudderAngleTable`,
`RudderLenTable`, `SkyQuake`, `SkyQuake2`, `SkyQuake3`, `SkyQuakeEnable`, `SkyQuakeEnable2`,
`SkyQuakeEnable3`, `SpeedAngleTable`, `SpeedLenTable`, `StartGameTime`, `stop_camera`,
`time_vibration`, `TotalVangerSpeed`, `UnitGlobalTime`, `UnitMatrixData`, `vInsectTarget`,
`vSetVangerFlag`

**[src/units/moveland.cpp](../../../src/units/moveland.cpp)** (28)

`aciGroundPressingEnabled`, `AltProtectedTable`, `DestroyMechosTable`, `DestroyMoleTable`,
`DestroyTerrainTable`, `DngTableSize`, `DollyPoint`, `Mask_for_crash`, `ML_FRAME_DELTA`,
`ML_FRAME_SIZE`, `ML_FRAME_TERRAIN`, `MLCTableSize`, `MLobjBug`, `MLobjExp`, `MLTable`,
`MLTableSize`, `MLTnt`, `MLTntName`, `NumDestroyRadius`, `NumDestroyRadiusTable`,
`RadiusDestroyX`, `RadiusDestroyY`, `SignBuf`, `SmoothTerrainMask`, `SnsTableSize`,
`TntTableSize`, `VLCsign`, `VLfilenames`

**[src/units/sensor.cpp](../../../src/units/sensor.cpp)** (22)

`DangerObjectData`, `DangerSortedData`, `EnterCenterData`, `KeySensorData`, `KeySensorSorted`,
`LocationData`, `NumAddDanger`, `NumEnterCenter`, `NumKeySensor`, `NumLocation`,
`SensorObjectData`, `SensorSortedData`, `sensorStaticFrame`, `ThreallMessageProcess`,
`TimeSecretData0`, `TimeSecretData1`, `TimeSecretEnable`, `TimeSecretName`, `TimeSecretType`,
`TntCloneName`, `TntObjectData`, `TntSortedData`

## Terrain and map storage (58)

**[src/terra/land.cpp](../../../src/terra/land.cpp)** (23)

`BEGCOLOR`, `ENDCOLOR`, `FloodLEVEL`, `LandBounded`, `lightCLR`, `lightCLRmaterial`, `maxRad`,
`MESH`, `MINSQUARE`, `palCLR`, `part_map_size`, `part_map_size_y`, `POWER`, `QUANT`,
`shadowParent`, `TunnelProof`, `VisiRegR`, `waterBuf`, `WPART_POWER`, `xRad`, `yRad`,
`zMod_cycle`, `zMod_flood_level_delta`

**[src/terra/perpslop.cpp](../../../src/terra/perpslop.cpp)** (8)

`Nclips`, `PerpMapSkipFactor`, `PerpMapSkipFactor0`, `PerpScreenSkipFactor`,
`PerpScreenSkipFactor0`, `SlopeQualityFactor`, `SlopModeTriggerAngle`, `sTables`

**[src/terra/slopskip.cpp](../../../src/terra/slopskip.cpp)** (4)

`ParaMapSkipFactor`, `ParaMapSkipFactor0`, `ParaScreenSkipFactor`, `ParaScreenSkipFactor0`

**[src/terra/splay.cpp](../../../src/terra/splay.cpp)** (4)

`decomp_tree1`, `decomp_tree3`, `decomp_tree_char1`, `decomp_tree_char3`

**[src/terra/vmap.cpp](../../../src/terra/vmap.cpp)** (19)

`clip_mask_y`, `FloodLvl`, `iniName`, `KeepON`, `LineTable`, `LineTableLenght`, `LockSuccess`,
`MainQuantToggle`, `MAP_POWER_Y`, `map_size_y`, `net_size`, `PART_MAX`, `path_to_world`,
`preViewY`, `SkipLineTable`, `TOR_YSIZE`, `V_POWER`, `V_SIZE`, `vMap`

## Dynamics and 3D rendering (291)

**[src/3d/3d_math.cpp](../../../src/3d/3d_math.cpp)** (9)

`ArcCosTable`, `ArcTanTable`, `cos_table`, `div_table_short`, `mul_table`, `next`,
`power_table`, `SqrtTable`, `tables_are_made`

**[src/3d/3dgraph.cpp](../../../src/3d/3dgraph.cpp)** (69)

`A_g2s`, `A_g2sZ`, `A_s2g`, `CentrX`, `CentrY`, `CentrZ`, `cosTurn`, `cosTurnFlt`, `cosTurnInv`,
`cosTurnInvFlt`, `CurrShadowDirection`, `draw_mode`, `flush_sx`, `flush_sy`, `flush_x`,
`flush_y`, `focus`, `focus_flt`, `Ha`, `Hb`, `Hc`, `Light`, `load_heap`, `max_z_poly`,
`min_z_poly`, `ModulatedNORMAL`, `n_power`, `Oc`, `poly_cnt`, `poly_number`, `poly_save`,
`PRECISION_8`, `quant_heap`, `Refl`, `ScaleMap`, `ScaleMapFlt`, `ScaleMapInv`, `ScaleMapInvFlt`,
`ScreenCX`, `ScreenCY`, `sinTurn`, `sinTurnFlt`, `sinTurnInv`, `sinTurnInvFlt`, `SlopeAngle`,
`TurnAngle`, `TurnSecX`, `TurnSecY`, `u_cut_left`, `u_cut_right`, `UcutLeft`, `UcutRight`,
`v_cut_down`, `v_cut_up`, `Va`, `Vb`, `Vc`, `VcutDown`, `VcutUp`, `View`, `ViewX`, `ViewY`,
`ViewZ`, `x_prec`, `Xmax2`, `Ymax2`, `z_list_curr`, `z_list_max`, `z_list_min`

**[src/3d/dynamics.cpp](../../../src/3d/dynamics.cpp)** (174)

`A_g2l_old`, `correction_tau`, `correction_V0`, `density`, `dt0`, `dt_debris`, `dt_impulse`,
`dZ_max`, `elastic_restriction`, `elastic_time_scale_factor`, `entry_scan_code`,
`f_archimedean_debris`, `f_brake_max`, `F_global`, `f_spring_impulse`, `f_traction_impulse`,
`field_max_distance`, `field_rotator`, `field_rotator_moment`, `field_tractor_xy`,
`field_tractor_z`, `fish_test`, `g`, `g_cnt`, `g_dz_sum`, `g_x_sum`, `g_y_sum`, `g_z_sum`,
`global_air_speed_factor`, `global_mobility_factor`, `global_speed_factor`,
`global_underground_speed_factor`, `global_water_speed_factor`, `gN`, `gSx`, `gSx2`, `gSxz`,
`gSy`, `gSy2`, `gSyz`, `gSz`, `heli_rudder_decr`, `heli_traction_decr`, `heli_x_convert`,
`heli_y_convert`, `heli_z_offset`, `helicopter_ampl`, `helicopter_circle_dphi`,
`helicopter_circle_radius_x`, `helicopter_circle_radius_y`, `helicopter_dphi`,
`helicopter_height_decr`, `helicopter_height_incr`, `horizontal_impulse_factor`,
`impulse_of_jumpballs_creation`, `impulse_of_stuffs_throwing`, `impulse_of_tuns_explosion`,
`k_archimedean_fish`, `k_border_field`, `k_destroy_level`, `k_distance_to_force`,
`k_elastic_db_coll`, `k_elastic_fish`, `k_elastic_insect`, `k_elastic_mole`, `k_elastic_spring`,
`k_elastic_spring_debris`, `k_elastic_spring_jumpball`, `k_elastic_wheel`, `k_elastic_xy`,
`k_elastic_xy_fish`, `k_friction_impulse`, `k_friction_spring`, `k_friction_spring_debris`,
`k_friction_wheel_x`, `k_friction_wheel_x_back`, `k_friction_wheel_y`, `k_friction_wheel_z`,
`K_global`, `k_helicopter_rotate`, `k_helicopter_strife`, `k_helicopter_thrust`, `K_insect`,
`K_mole`, `k_mole_rudder`, `k_rudder_fish`, `K_spring_impulse`, `k_traction_fish`,
`k_traction_insect`, `k_traction_turbo`, `k_wheel`, `max_helicopter_height`,
`max_helicopter_time`, `max_jump_power`, `MIN_WALL_DELTA`, `modulation_power`,
`mole_emerging_fz`, `mole_submerging_fz`, `movement_detection_threshould`, `non_loaded_space`,
`normal_threshould`, `num_calls_analysis`, `num_calls_analysis_debris`, `num_skip_updates`,
`number_of_passed_events`, `R_old`, `rolling_scale`, `rudder_k_decr`, `rudder_max`,
`rudder_step`, `scale_general`, `side_impulse_delay`, `side_impulse_duration`, `skyfarmer_Fy`,
`skyfarmer_kFz`, `skyfarmer_kKy`, `skyfarmer_kKz`, `skyfarmer_scale_decr`,
`skyfarmer_scale_incr`, `skyfarmer_test`, `skyfarmer_z`, `speed_correction_factor`,
`speed_correction_tau`, `STANDART_FRAME_RATE`, `stop_flag`,
`strong_double_collision_threshould`, `strong_ground_collision_threshould`, `stuff_delta_phase`,
`stuff_modulation`, `stuff_z_offset`, `terra_moving_tool`, `terrain_analysis_flag`,
`traction_decrement`, `traction_increment`, `train_field_rotator`, `train_field_rotator_moment`,
`train_field_tractor_xy`, `train_field_tractor_z`, `V_abs_min`, `V_abs_stop`, `V_drag_coll`,
`V_drag_float`, `V_drag_free`, `V_drag_friction`, `V_drag_helicopter`, `V_drag_insect`,
`V_drag_mole`, `V_drag_skyfarmer`, `V_drag_speed`, `V_drag_spring`, `V_drag_spring_debris`,
`V_drag_spring_jumpball`, `V_drag_stuff`, `V_drag_swamp`, `V_drag_wheel`, `V_drag_wheel_speed`,
`V_drag_z`, `V_explosion`, `vertical_impulse_factor`, `W_abs_min`, `W_abs_stop`, `W_drag_coll`,
`W_drag_float`, `W_drag_free`, `W_drag_friction`, `W_drag_helicopter`, `W_drag_insect`,
`W_drag_skyfarmer`, `W_drag_speed`, `W_drag_spring`, `W_drag_spring_debris`, `W_drag_wheel`,
`W_explosion`, `y_border_field`

**[src/3d/optimize.cpp](../../../src/3d/optimize.cpp)** (39)

`A_convert`, `A_convert_8`, `COLORS_VALUE_TABLE`, `convert_offset`, `draw_buffer`,
`draw_color_table`, `draw_dbuf`, `draw_dx`, `draw_dy`, `draw_k_xscr_x`, `draw_k_xscr_x_2`,
`draw_k_xscr_y`, `draw_k_xscr_y_2`, `draw_lt`, `draw_mbuf`, `draw_offset`, `draw_shift`,
`draw_size`, `draw_state`, `draw_vbuf`, `draw_x_bmp_corner_16`, `draw_x_scr`, `draw_x_size`,
`draw_y_bmp_corner_16`, `draw_y_scr`, `dz_between_water_and_mask_levels`, `dz_shadow`,
`ground_pressing_z_offset`, `light_modulation`, `low_image_line`, `low_shadow_line`,
`ScaleMapInvTurned`, `ScaleMapTurned`, `ScreenSHADOWDEEP`, `SHADOWDEEP_3D`, `sLast`,
`z_global_offset`, `z_low_level`, `z_low_level_water`

## Effects and lighting (20)

**[src/dast/poly3d.cpp](../../../src/dast/poly3d.cpp)** (4)

`dastResource`, `dastResSign`, `MOVER_ON`, `pf`

**[src/particle/bmp2scr.cpp](../../../src/particle/bmp2scr.cpp)** (1)

`z_level`

**[src/particle/deform.cpp](../../../src/particle/deform.cpp)** (1)

`DeformMask`

**[src/particle/df.cpp](../../../src/particle/df.cpp)** (2)

`FireColorTable`, `WaterColorTable`

**[src/particle/light.cpp](../../../src/particle/light.cpp)** (5)

`BRIGHTNESS`, `FrameCount`, `invisible_table`, `light_table_pal`, `light_table_pal_size`

**[src/particle/particle.cpp](../../../src/particle/particle.cpp)** (3)

`BogusRNDVAL`, `ParticlePaletteTableDust`, `ParticlePaletteTableSmog`

**[src/particle/partmap.cpp](../../../src/particle/partmap.cpp)** (3)

`FirePaletteTable`, `ParticleMapProcessMaskArray`, `ParticleMapProcessMaskTotal`

**[src/particle/pmaptype.cpp](../../../src/particle/pmaptype.cpp)** (1)

`ParticleMapProcessTypeArray`

## Audio (33)

**[src/sound/music.cpp](../../../src/sound/music.cpp)** (2)

`curTrack`, `volume`

**[src/sound/sound.cpp](../../../src/sound/sound.cpp)** (31)

`activeWTRACK`, `BackgroundSound`, `CurrentMotorFileType`, `CurrentMotorFrequency`,
`CurrentMotorFrequencyMode`, `DeltaVolume`, `EffectInFrequence`, `EffectInUse`,
`EffectInUsePriory`, `EngineNoise`, `lastSoundFlag`, `lastTimeCD`, `LastTrack`, `LocalVolume`,
`MusicON`, `NumBackgroundsEff`, `preViewZ`, `SlowOn`, `sndBackgroundMax`, `SndData`,
`SndMotorFileName`, `sndScratchMax`, `sndStepMax`, `SoundFlag`, `soundVolume`, `SoundVolumeCD`,
`soundVolumecurrent`, `SoundVolumePanning`, `SpeechForce`, `TimeCD`, `TrackCDTime`

## Client transport and sessions (70)

**[src/network.cpp](../../../src/network.cpp)** (57)

`avaible_servers`, `average_lag`, `current_server_addr`, `delay_time`, `delay_time_counter`,
`delay_time_counter_global`, `delay_time_global`, `enable_send`, `enable_transferring`,
`events_in`, `events_out`, `game_birth_time_offset`, `global_clock_tau`, `global_unsent_size`,
`lag_averaging_t0`, `main_socket`, `mem_test_list`, `message_dispatcher`, `my_player_body`,
`my_player_data`, `my_server_data`, `n_received_bytes`, `n_received_bytes_global`,
`n_received_events`, `n_received_events_global`, `n_sended_bytes`, `n_sended_bytes_global`,
`n_sended_events`, `n_sended_events_global`, `NetRnd`, `network_analysis_buffer`,
`network_clock`, `network_clock_global`, `network_frame`, `network_frame_global`,
`network_last_connect_error`, `network_log_file`, `network_log_last_flush`,
`network_log_last_world`, `network_log_skipped_update_count`,
`network_log_skipped_update_last_ms`, `network_snapshot_state`, `network_snapshot_world`,
`NetworkON`, `non_blocking_mode`, `now_unsent_size`, `number_of_reconnection_attempt`,
`object_ID_offsets`, `players_list`, `response_time`, `set_world_status`,
`time_synchronization_sigma`, `total_players_data_list_query_last_time`,
`total_players_data_list_query_pending`, `z_create_object_queue`, `z_my_server_data`,
`zserver_version`

**[src/xsocket.cpp](../../../src/xsocket.cpp)** (7)

`XSocketCancelled`, `XSocketInitializationOK`, `XSocketLastErrorCode`, `XSocketLastErrorString`,
`XSocketLocalHostAddress`, `XSocketLocalHostExternalAddress`, `XSocketWaitCallbackFn`

**[src/zmod_client.cpp](../../../src/zmod_client.cpp)** (6)

`z_time`, `z_time_all`, `z_time_avg`, `z_time_cnt`, `z_time_start`, `z_time_tic`

## Settings (2)

**[src/settings/settings_io.cpp](../../../src/settings/settings_io.cpp)** (2)

`backup_file_sequence`, `temporary_file_sequence`

## Runtime and platform libraries (86)

**[lib/xgraph/xfont.cpp](../../../lib/xgraph/xfont.cpp)** (3)

`XGR_FontTable`, `XSysFontData0`, `XSysFontData1`

**[lib/xgraph/xgraph.cpp](../../../lib/xgraph/xgraph.cpp)** (26)

`UI_OR_GAME`, `XGR_COLOR_MASK_B`, `XGR_COLOR_MASK_G`, `XGR_COLOR_MASK_R`, `XGR_FULL_SCREEN`,
`XGR_HighColorMode`, `XGR_InitFlag`, `XGR_MASK_B`, `XGR_MASK_G`, `XGR_MASK_R`,
`XGR_MouseDefFrame`, `XGR_MouseDefFrameHC`, `XGR_MouseObj`, `XGR_MouseOffsX`, `XGR_MouseOffsY`,
`XGR_Obj`, `XGR_SHIFT_B`, `XGR_SHIFT_G`, `XGR_SHIFT_R`, `XGR_SysMsgFlag`, `XGR_TextOutFnc`,
`XGR_TextXFnc`, `XGR_TextYFnc`, `XGraphWndID`, `xgrScreenSizeX`, `xgrScreenSizeY`

**[lib/xgraph/xside.cpp](../../../lib/xgraph/xside.cpp)** (5)

`activeSides`, `currentIScreenId`, `currentRto`, `HDLeftSideTexture`, `HDRightSideTexture`

**[lib/xsound/avi.cpp](../../../lib/xsound/avi.cpp)** (1)

`aviXList`

**[lib/xsound/xsound.cpp](../../../lib/xsound/xsound.cpp)** (6)

`channels`, `clunk_object`, `context`, `g_freq`, `XSoundError`, `XSoundInitFlag`

**[lib/xtool/lang.cpp](../../../lib/xtool/lang.cpp)** (1)

`_lang`

**[lib/xtool/xbuffer/xbcnvin.cpp](../../../lib/xtool/xbuffer/xbcnvin.cpp)** (1)

`_ConvertBuffer`

**[lib/xtool/xerrhead.cpp](../../../lib/xtool/xerrhead.cpp)** (1)

`ErrH`

**[lib/xtool/xmsgbuffer/xmsgbuf.cpp](../../../lib/xtool/xmsgbuffer/xmsgbuf.cpp)** (1)

`XMsgBuf`

**[lib/xtool/xstream/xsrdwr.cpp](../../../lib/xtool/xstream/xsrdwr.cpp)** (7)

`xsRdWrResolution`, `xsReadBytes`, `xsReadBytesDelta`, `xsReadHandler`, `xsWriteBytes`,
`xsWriteBytesDelta`, `xsWriteHandler`

**[lib/xtool/xstream/xsserv.cpp](../../../lib/xtool/xstream/xsserv.cpp)** (1)

`sizeMSG`

**[lib/xtool/xtcore.cpp](../../../lib/xtool/xtcore.cpp)** (31)

`__internal_argc`, `__internal_argv`, `autoconnect`, `autoconnectGameID`, `autoconnectHost`,
`autoconnectJoinGame`, `autoconnectPort`, `hXConInput`, `hXConOutput`, `press_handler`,
`SkipIntro`, `unpress_handler`, `XAppHinst`, `XAppMode`, `XGR_hWnd`, `XObj`, `XRObjFirst`,
`XRObjLast`, `XRObjTable`, `XRObjTableSize`, `XSysFinitLst`, `XSysHandlerLst`, `XSysQuantLst`,
`xtAudioPauseHandler`, `XTCORE_FRAME_DELTA`, `XTCORE_FRAME_NORMAL`, `xtExitRequested`,
`xtFrameCount`, `XToolClassName`, `XToolWndName`, `xtSysQuantDisabled`

**[lib/xtool/xutil/xclock.cpp](../../../lib/xtool/xutil/xclock.cpp)** (2)

`beg_tick`, `tick_per_sec`
