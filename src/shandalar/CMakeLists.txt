include("${SHANDALAR_SRC_ROOT}/magic/duel_sources.cmake")

# The adventure/duel still uses the original bitmap, font, database, and sound
# helpers. Keep those utilities without pulling in the original deckbuilder
# or card renderers.
add_library(shandalar_ui_support STATIC
  ../deckdll/src/buttonclass.c
  ../deckdll/src/card_db.c
  ../deckdll/src/drm.c
  ../deckdll/src/magsnd_sdl_adapter.c
  ../deckdll/src/shared_resources.c
  ../drawcardlib/src/drawing.c
)
target_include_directories(shandalar_ui_support PUBLIC "${SHANDALAR_SRC_ROOT}")
target_compile_definitions(shandalar_ui_support PRIVATE
  MODERN_FIXES
  create_fonts=deckdll_create_fonts
  destroy_create_fonts_resources=deckdll_destroy_create_fonts_resources
  is_card_available_in_installed_expansion=shandalar_support_card_available
  card_coded=shandalar_support_card_coded
)
target_link_libraries(shandalar_ui_support PUBLIC drawcard_modded magsnd_static)

set(shandalar_version_header
  "${CMAKE_CURRENT_BINARY_DIR}/generated/shandalar_build_version.h"
)
add_custom_target(shandalar_version_header_target
  COMMAND "${CMAKE_COMMAND}"
          "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
          "-DOUTPUT_FILE=${shandalar_version_header}"
          -P "${CMAKE_SOURCE_DIR}/cmake/GenerateGitVersion.cmake"
  BYPRODUCTS "${shandalar_version_header}"
  VERBATIM
)

add_library(adventure_protobuf STATIC
  save/adventure.pb.c
  save/file.c
  save/nanopb/pb_common.c
  save/nanopb/pb_decode.c
  save/nanopb/pb_encode.c
)
target_compile_definitions(adventure_protobuf PUBLIC PB_FIELD_32BIT)
target_include_directories(adventure_protobuf PUBLIC save/nanopb PRIVATE "${SHANDALAR_SRC_ROOT}")

add_library(shandalar_duel_engine STATIC
  src/shandalar.c
  src/adventure_input.c
  src/adventure_card_art.c
  src/adventure_main_menu.c
  src/adventure_new_game.c
  src/card_pool.c
  src/campaign_card_pool.c
  src/adventure_save.c
  save/state.c
  src/adventure_sound.c
  src/adventure_ui.c
  src/world_generation.c
  src/opt57_shandalar_core.c
  src/opt57_shandalar_only.c
  src/opt57_shandalar_ui_fx.c
  src/openingMenu.c
  src/adventureWorldUi.c
  src/world_lair_monster_slots.c
  src/world_lair_monster_encounter.c
  src/visitLocation.c
  src/dungeonEncounter.c
  src/adventureStats.c
  src/mapScreen.c
  src/cityInfoScreen.c
  src/dungeonCluesScreen.c
  src/hintText.c
  src/adventureListPicker.c
  src/iniFile.c
  src/magic_runtime.c
  src/android_host.c
  src/touch_input.c
  src/game_report.c
  src/big_stack.c
  src/modded_card_rendering.c
  src/manalinkeh_host_abi.c
  src/manalinkeh_host_bridge.c
  src/shandalar_global_strings.c
  ${SHANDALAR_MAGIC_DUEL_SOURCES}
  ../magic/src/global_duel_ui_ids.c
  ../magic/src/global_other.c
  ../magic/src/global_state.c
  ../magic/src/global_strings.c
  ../magic/src/shared_startup.c
  ../magic/src/carddata.c
  ../magic/src/duel_host.c
)
if(SHANDALAR_ONLINE_SPIKE)
  target_sources(shandalar_duel_engine PRIVATE
    ../magic/src/online_spike.c
    ../platform/online_link.c
  )
  if(APPLE)
    target_sources(shandalar_duel_engine PRIVATE ../platform/online_ws_apple.m)
    set_source_files_properties(../platform/online_ws_apple.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(shandalar_duel_engine PRIVATE "-framework Foundation")
  elseif(ANDROID)
    target_sources(shandalar_duel_engine PRIVATE ../platform/online_ws_android.c)
  endif()
  # The address the app starts with; without one, players enter it in the game.
  # Kept out of the source: whoever has it can open rooms on that relay.
  set(SHANDALAR_ONLINE_RELAY "" CACHE STRING "wss:// address of the relay (relay/) for online duels")
  target_compile_definitions(shandalar_duel_engine PRIVATE SHANDALAR_ONLINE_SPIKE)
  # On the one file that uses it, so changing it does not rebuild the engine.
  set_source_files_properties(../magic/src/online_spike.c PROPERTIES
    COMPILE_DEFINITIONS "SHANDALAR_ONLINE_RELAY=\"${SHANDALAR_ONLINE_RELAY}\"")
  target_link_libraries(shandalar_duel_engine PRIVATE shandalar_miniz SDL3::SDL3)
endif()

# What the adventure and Magic Duel each compile for themselves.
set(shandalar_host_sources
  src/sdl_main.c
  src/adventure_imgui.cpp
  src/duel_display.c
  src/settings_ui.cpp
  src/ui_theme.cpp
)
# On Android SDL's activity loads the game as a shared library.
if(ANDROID)
  add_library(shandalar SHARED ${shandalar_host_sources})
  # Passed in by the activity; the build machine's folder means nothing there.
  set(SHANDALAR_DEFAULT_ASSET_ROOT ".")
else()
  add_executable(shandalar ${shandalar_host_sources})
  set(SHANDALAR_DEFAULT_ASSET_ROOT "${SHANDALAR_MODDED_ASSET_DIR}")
endif()
target_link_libraries(shandalar PRIVATE shandalar_duel_engine)
target_include_directories(shandalar PRIVATE "${SHANDALAR_SRC_ROOT}/magic/src")
if(WIN32 AND NOT EMSCRIPTEN)
  set_target_properties(shandalar PROPERTIES
    WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>"
  )
  # Enter the SDL host's main(), not the embedded legacy WinMain().
  if(MSVC)
    target_link_options(shandalar PRIVATE /ENTRY:mainCRTStartup)
  else()
    target_link_options(shandalar PRIVATE "-Wl,--entry,mainCRTStartup")
  endif()
  set(shandalar_icon_resource "${CMAKE_CURRENT_BINARY_DIR}/shandalar_icon.rc")
  file(GENERATE OUTPUT "${shandalar_icon_resource}"
    CONTENT "1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/shandalar.ico\"\n"
  )
  set(shandalar_icon_object "${CMAKE_CURRENT_BINARY_DIR}/shandalar_icon.res")
  add_custom_command(OUTPUT "${shandalar_icon_object}"
    COMMAND "${CMAKE_RC_COMPILER}" /nologo /fo "${shandalar_icon_object}" "${shandalar_icon_resource}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shandalar.ico"
    VERBATIM
  )
  add_custom_target(shandalar_icon DEPENDS "${shandalar_icon_object}")
  add_dependencies(shandalar shandalar_icon)
  set_source_files_properties("${shandalar_icon_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
  target_sources(shandalar PRIVATE "${shandalar_icon_object}")
endif()
add_dependencies(shandalar_duel_engine shandalar_version_header_target)

target_compile_definitions(shandalar_duel_engine PUBLIC
  MODERN_FIXES
  SHANDALAR
  SHANDALAR_NATIVE_ASSET_ROOT="${SHANDALAR_DEFAULT_ASSET_ROOT}"
  LoadPcxIntoPageNoPalette=ShandalarLoadPcxIntoPageNoPalette
)
if(MSVC)
  target_compile_options(shandalar_duel_engine PRIVATE
    /Gy
    "/FI${SHANDALAR_SRC_ROOT}/manalinkeh/mok_manalink_redirects.h"
  )
else()
  target_compile_options(shandalar_duel_engine PRIVATE
    "SHELL:-include ${SHANDALAR_SRC_ROOT}/manalinkeh/mok_manalink_redirects.h"
  )
endif()
# Non-Windows libcs lack MSVC's extras (_itoa, _stricmp, ...).
if(NOT WIN32)
  target_compile_options(shandalar_duel_engine PRIVATE
    "SHELL:-include platform/legacy_io.h"
  )
endif()
target_include_directories(shandalar_duel_engine PUBLIC
  "${SHANDALAR_SRC_ROOT}"
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_include_directories(shandalar_duel_engine BEFORE PUBLIC
  "${SHANDALAR_SRC_ROOT}/magic/compat"
)
target_link_libraries(shandalar_duel_engine PUBLIC
  adventure_protobuf
  manalinkeh_static
  deckdll_modded
  cardart_modded
  drawcard_modded
  shandalar_ui_support
  facemaker_legacy_ui
  deck_imgui_interaction
  legacy_win32_imgui_bridge
  magsnd_static
  statwin_static
  SDL3::SDL3
  SDL3_ttf::SDL3_ttf
)
if(TARGET shandalar_llvm_coverage)
  # PUBLIC so the profile runtime reaches the duel_card_tests/shandalar links.
  target_link_libraries(shandalar_duel_engine PUBLIC shandalar_llvm_coverage)
  target_link_libraries(shandalar_ui_support PRIVATE shandalar_llvm_coverage)
endif()
if(MSVC)
  target_link_options(shandalar PRIVATE /errorlimit:0 /OPT:REF)
endif()

if(EMSCRIPTEN)
  set_target_properties(shandalar PROPERTIES SUFFIX ".html")
  target_link_options(shandalar PRIVATE
    "-Wl,--fatal-warnings"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sFORCE_FILESYSTEM=1"
    "-sMAXIMUM_MEMORY=1GB"
    "-sSTACK_SIZE=1MB"
    "-sASYNCIFY=1"
    # Experimentally, duel UI suspension needs this much Asyncify stack.
    "-sASYNCIFY_STACK_SIZE=262144"
    "-sEXIT_RUNTIME=1"
    "-sFETCH=1"
    "-lidbfs.js"
  )
  if(SHANDALAR_MODDED_ASSET_DIR)
    set(shandalar_opening_preload_assets
      advButtons.txt
      MENUBAK.PIC
      AdvStrings.txt
      FaceButtons.txt
      FaceData.txt   
      uistrings.txt
      advblocks.txt
      hints.txt
      concise.csv
      TT0127M_.TTF
      TT0298M_.TTF
      TT0300M_.TTF
      TT0530M_.TTF
      TT0085M_.TTF
      TT0299M_.TTF
      Magis___.TTF
      Magim___.TTF
      fonts.cv
      DuelArt/Duel.dat
      duelpalall.tr
      duel.plogpal
      cards.dat
      sound/kwalkl.wav
      sound/kwalkr.wav
      sound/bwalkl.wav
      sound/bwalkr.wav
      sound/gwalkl.wav
      sound/gwalkr.wav
      sound/rwalkl.wav
      sound/rwalkr.wav
      sound/wwalkl.wav
      sound/wwalkr.wav
      sound/kbird1.wav
      sound/bbird1.wav
      sound/gbird1.wav
      sound/rbird1.wav
      sound/wbird1.wav
      todpal.tr
      advfac64.pic
      dbox.spr
      begin.spr
    )
    include("${SHANDALAR_SRC_ROOT}/deck/DeckModdedStartupAssets.cmake")
    if(EXISTS "${SHANDALAR_MODDED_ASSET_DIR}/Shandalar.ini")
      list(APPEND shandalar_opening_preload_assets Shandalar.ini)
    endif()
    if(EXISTS "${SHANDALAR_MODDED_ASSET_DIR}/printings.bin")
      list(APPEND shandalar_opening_preload_assets printings.bin)
    endif()
    list(APPEND shandalar_opening_preload_assets
      ${deck_modded_startup_assets}
      rarity.dat
      Deckbuilder.csv
      MENUS.TXT
      menusx1.txt
      CUECARDS.TXT
      MP_UIStrings.txt
      Legacy.csv
      Rarity.csv
      prompts.txt
      Text.res
    )
    # Keep every eagerly loaded renderer frame in the shared deck manifest.
    # Adventure art, music, portraits, and resolution-specific sprites use
    # legacy_io's on-demand fetching rather than enlarging the startup bundle.
    # Windows source paths are case-insensitive; the browser VFS isn't. Avoid
    # packaging the same file twice under different directory/file spellings.
    set(shandalar_unique_preload_assets "")
    set(shandalar_preload_keys "")
    foreach(shandalar_asset IN LISTS shandalar_opening_preload_assets)
      string(TOLOWER "${shandalar_asset}" shandalar_asset_key)
      if(NOT shandalar_asset_key MATCHES "(^|/)(thumbs\\.db|desktop\\.ini)$|\\.(exe|dll|pdb|bat|cmd)$"
          AND NOT shandalar_asset_key IN_LIST shandalar_preload_keys)
        list(APPEND shandalar_preload_keys "${shandalar_asset_key}")
        list(APPEND shandalar_unique_preload_assets "${shandalar_asset}")
      endif()
    endforeach()
    set(shandalar_opening_preload_assets ${shandalar_unique_preload_assets})
    download_assets(assets "${SHANDALAR_MODDED_ASSET_DIR}" ${shandalar_opening_preload_assets})
    set(shandalar_preload_response "")
    foreach(shandalar_preload_entry IN LISTS shandalar_opening_preload_assets)
      set_property(TARGET shandalar APPEND PROPERTY LINK_DEPENDS
        "${SHANDALAR_MODDED_ASSET_DIR}/${shandalar_preload_entry}")
      string(APPEND shandalar_preload_response
        "--preload-file\n\"${SHANDALAR_MODDED_ASSET_DIR}/${shandalar_preload_entry}@/assets/${shandalar_preload_entry}\"\n"
      )
    endforeach()
    set(shandalar_preload_response_file "${CMAKE_CURRENT_BINARY_DIR}/shandalar-preload.rsp")
    file(GENERATE OUTPUT "${shandalar_preload_response_file}" CONTENT "${shandalar_preload_response}")
    set_property(TARGET shandalar APPEND PROPERTY LINK_DEPENDS "${shandalar_preload_response_file}")
    target_link_options(shandalar PRIVATE "@${shandalar_preload_response_file}")
  endif()
endif()

if(NOT ANDROID AND NOT IOS)
  install(TARGETS shandalar RUNTIME DESTINATION .)
endif()

# Magic Duel: Magic.exe's original shell (start screen, Solo Duel, Gauntlet,
# Sealed Deck, screen names) on the same duel engine, without the adventure.
include("${SHANDALAR_SRC_ROOT}/magic/shell_sources.cmake")
if(ANDROID)
  add_library(magic-duel SHARED)
else()
  add_executable(magic-duel)
endif()
target_sources(magic-duel PRIVATE
  ${shandalar_host_sources}
  src/magic_shell_host.c
  src/deck_cards.c
  src/decks_share.cpp
  src/decks_ui.cpp
  ../deckdll/src/checks.c
  ${SHANDALAR_MAGIC_SHELL_SOURCES}
  ../magic/src/magic_shell_port.c
  ../magic/src/magic_shell_resources.c
)
target_compile_definitions(magic-duel PRIVATE SHANDALAR_STANDALONE_DUEL MAGIC_SHELL_PORT)
if(SHANDALAR_ONLINE_SPIKE)
  target_sources(magic-duel PRIVATE src/online_ui.cpp)
  target_compile_definitions(magic-duel PRIVATE SHANDALAR_ONLINE_SPIKE)
endif()
target_link_libraries(magic-duel PRIVATE shandalar_duel_engine shandalar_miniz)
target_include_directories(magic-duel PRIVATE "${SHANDALAR_SRC_ROOT}/magic/src")
set(magic_shell_port_sources
  ${SHANDALAR_MAGIC_SHELL_SOURCES}
  ../magic/src/magic_shell_port.c
  ../magic/src/magic_shell_resources.c
)
# Only the shell sources may see these: on Windows they hide the C runtime's
# <process.h> and <mmsystem.h>.
set(magic_shell_compat_dirs "${SHANDALAR_SRC_ROOT}/magic/shell_compat")
if(NOT WIN32)
  list(APPEND magic_shell_compat_dirs "${SHANDALAR_SRC_ROOT}/magic/shell_compat/posix")
endif()
set_source_files_properties(${magic_shell_port_sources} PROPERTIES
  INCLUDE_DIRECTORIES "${magic_shell_compat_dirs}")
if(MSVC)
  set_source_files_properties(${magic_shell_port_sources} PROPERTIES COMPILE_OPTIONS
    "/FI${SHANDALAR_SRC_ROOT}/manalinkeh/mok_manalink_redirects.h;/FI${SHANDALAR_SRC_ROOT}/magic/src/magic_shell_port.h")
else()
  set_source_files_properties(${magic_shell_port_sources} PROPERTIES COMPILE_OPTIONS
    "-include;${SHANDALAR_SRC_ROOT}/manalinkeh/mok_manalink_redirects.h;-include;${SHANDALAR_SRC_ROOT}/magic/src/magic_shell_port.h")
  target_compile_options(magic-duel PRIVATE "$<$<COMPILE_LANGUAGE:C>:SHELL:-include platform/legacy_io.h>")
endif()
if(WIN32 AND NOT EMSCRIPTEN)
  set_target_properties(magic-duel PROPERTIES OUTPUT_NAME magic WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>")
  if(MSVC)
    target_link_options(magic-duel PRIVATE /ENTRY:mainCRTStartup /OPT:REF)
  else()
    target_link_options(magic-duel PRIVATE "-Wl,--entry,mainCRTStartup")
  endif()
endif()
if(EMSCRIPTEN)
  set_target_properties(magic-duel PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()
if(NOT ANDROID AND NOT IOS)
  install(TARGETS magic-duel RUNTIME DESTINATION .)
endif()

# iOS: Magic Duel alone, for now. build-ios.sh signs it.
if(IOS)
  set(SHANDALAR_IOS_BUNDLE_ID "dev.shandalar.magic-duel" CACHE STRING "The iOS app's bundle identifier")
  set(SHANDALAR_IOS_TEAM "" CACHE STRING "Apple developer team that signs the iOS app")
  set(SHANDALAR_IOS_VERSION "dev" CACHE STRING "Version for problem reports")
  set(SHANDALAR_IOS_BUILD "1" CACHE STRING "Build number, rising with each build")
  set(SHANDALAR_IOS_SHORT_VERSION "1.0" CACHE STRING "Version shown to players")
  set(SHANDALAR_IOS_ASSETS "" CACHE PATH "Game data to bring along in the app (from tools/pack_game_data.py --stage)")
  set(SHANDALAR_REPORT_REPO "" CACHE STRING "GitHub repository for problem reports, owner/name")
  set(SHANDALAR_REPORT_CLIENT_ID "" CACHE STRING "Client ID of the GitHub App that files them")
  set(SHANDALAR_REPORT_TEST_SERVER "" CACHE STRING "A stand-in GitHub on localhost, for testing")
  set(SHANDALAR_IOS_LOCAL_NETWORK "")
  if(SHANDALAR_REPORT_TEST_SERVER)
    set(SHANDALAR_IOS_LOCAL_NETWORK
      "    <key>NSAppTransportSecurity</key>\n    <dict>\n        <key>NSAllowsLocalNetworking</key>\n        <true/>\n    </dict>")
  endif()
  set_target_properties(shandalar PROPERTIES EXCLUDE_FROM_ALL TRUE)
  set(ios_dir "${CMAKE_CURRENT_BINARY_DIR}/ios")
  configure_file(ios/Info.plist.in "${ios_dir}/Info.plist" @ONLY)
  # The icon, from Magic.exe's.
  set(ios_icons "${ios_dir}/Assets.xcassets")
  file(MAKE_DIRECTORY "${ios_icons}/AppIcon.appiconset")
  file(WRITE "${ios_icons}/Contents.json" "{\"info\":{\"version\":1,\"author\":\"xcode\"}}\n")
  file(WRITE "${ios_icons}/AppIcon.appiconset/Contents.json"
    "{\"images\":[{\"filename\":\"icon.png\",\"idiom\":\"universal\",\"platform\":\"ios\",\"size\":\"1024x1024\"}],\"info\":{\"version\":1,\"author\":\"xcode\"}}\n")
  if(NOT EXISTS "${ios_icons}/AppIcon.appiconset/icon.png")
    execute_process(
      COMMAND sips -s format png "${SHANDALAR_SRC_ROOT}/magic/magic.ico" --out "${ios_dir}/icon-small.png"
      COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
    # No transparency: iOS fills it black.
    execute_process(
      COMMAND sips -z 1024 1024 -s format jpeg "${ios_dir}/icon-small.png" --out "${ios_dir}/icon.jpg"
      COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
    execute_process(
      COMMAND sips -s format png "${ios_dir}/icon.jpg" --out "${ios_icons}/AppIcon.appiconset/icon.png"
      COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
  endif()
  target_sources(magic-duel PRIVATE
    src/ios_host.m
    src/ios_report.m
    src/decks_share_ios.m
    "${ios_icons}"
  )
  set_source_files_properties("${ios_icons}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_source_files_properties(src/ios_host.m src/ios_report.m src/decks_share_ios.m PROPERTIES
    COMPILE_OPTIONS "-fobjc-arc;-fmodules")
  target_link_libraries(magic-duel PRIVATE shandalar_miniz
    "-framework UIKit" "-framework UniformTypeIdentifiers" "-framework AuthenticationServices")
  set_target_properties(magic-duel PROPERTIES
    OUTPUT_NAME MagicDuel
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${ios_dir}/Info.plist"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${SHANDALAR_IOS_BUNDLE_ID}"
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
    XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${SHANDALAR_IOS_TEAM}"
    XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
    # Function names stay in for problem reports.
    XCODE_ATTRIBUTE_STRIP_STYLE debugging
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT dwarf-with-dsym
    # One scheme to open in Xcode, for signing the first time (README.md).
    XCODE_GENERATE_SCHEME TRUE
    XCODE_SCHEME_LAUNCH_CONFIGURATION Release
  )
  if(SHANDALAR_IOS_ASSETS)
    # Copied in before Xcode signs the app.
    add_custom_command(TARGET magic-duel POST_BUILD
      COMMAND rsync -a --delete "${SHANDALAR_IOS_ASSETS}/" "$<TARGET_BUNDLE_DIR:magic-duel>/assets/"
      VERBATIM)
  endif()
endif()

if(APPLE AND NOT IOS AND NOT EMSCRIPTEN)
  # NAME.app: the binary plus a launcher that chooses the game data and keeps
  # saves in ~/Library/Application Support/Shandalar.
  function(shandalar_add_macos_app target app_name launcher bundle_id)
    set(app_dir "${CMAKE_CURRENT_BINARY_DIR}/${app_name}.app")
    set(work_dir "${CMAKE_CURRENT_BINARY_DIR}/macos_apps/${target}")
    set(SHANDALAR_APP_NAME "${app_name}")
    set(SHANDALAR_APP_LAUNCHER "${launcher}")
    set(SHANDALAR_APP_BINARY "${launcher}-bin")
    set(SHANDALAR_APP_BUNDLE_ID "${bundle_id}")
    configure_file(macos/Info.plist.in "${work_dir}/Info.plist" @ONLY)
    configure_file(macos/launcher.sh.in "${work_dir}/${launcher}"
      @ONLY FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
      GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    set(icon_png "${work_dir}/shandalar.png")
    set(icon_icns "${work_dir}/shandalar.icns")
    add_custom_command(OUTPUT "${icon_png}" "${icon_icns}"
      COMMAND sips -s format png "${CMAKE_CURRENT_SOURCE_DIR}/shandalar.ico" --out "${icon_png}"
      COMMAND sips -z 256 256 "${icon_png}" --out "${work_dir}/shandalar-256.png"
      COMMAND sips -s format icns "${work_dir}/shandalar-256.png" --out "${icon_icns}"
      DEPENDS shandalar.ico
      VERBATIM
    )
    add_custom_target(${target}_app ALL
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${app_dir}/Contents/MacOS" "${app_dir}/Contents/Resources"
      COMMAND "${CMAKE_COMMAND}" -E copy "${work_dir}/Info.plist" "${app_dir}/Contents/Info.plist"
      # The launcher and binary need distinct names: APFS ignores case.
      COMMAND "${CMAKE_COMMAND}" -E copy "${work_dir}/${launcher}"
              "${app_dir}/Contents/MacOS/${launcher}"
      COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${target}>"
              "${app_dir}/Contents/MacOS/${launcher}-bin"
      COMMAND "${CMAKE_COMMAND}" -E copy "${icon_png}" "${icon_icns}" "${app_dir}/Contents/Resources/"
      DEPENDS ${target} "${icon_png}" "${icon_icns}" "${work_dir}/Info.plist" "${work_dir}/${launcher}"
      BYPRODUCTS "${app_dir}/Contents/MacOS/${launcher}-bin"
      COMMENT "Assembling ${app_name}.app"
      VERBATIM
    )
    install(DIRECTORY "${app_dir}" DESTINATION . USE_SOURCE_PERMISSIONS)
  endfunction()
  shandalar_add_macos_app(shandalar "Shandalar" Shandalar dev.shandalar.shandalar)
  shandalar_add_macos_app(magic-duel "Magic Duel" MagicDuel dev.shandalar.magic-duel)
endif()

if(SHANDALAR_BUILD_TESTS AND SHANDALAR_BUILD_DUEL_TESTS)
  add_subdirectory(../magic/tests/duel "${CMAKE_CURRENT_BINARY_DIR}/duel_tests")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(mok_legacy_effect_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_legacy_effect.c")
add_custom_command(OUTPUT "${mok_legacy_effect_source}"
  COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/manalinkeh/tests/select_legacy_effect_functions.py"
          "${SHANDALAR_SRC_ROOT}" "${mok_legacy_effect_source}"
  DEPENDS ../manalinkeh/tests/select_legacy_effect_functions.py
          ../manalinkeh/functions/functions.c ../manalinkeh/cards/fifth_dawn.c
          src/manalinkeh_host_bridge.c ../magic/src/carddata.c
  VERBATIM
)
add_executable(mok_legacy_effect_test EXCLUDE_FROM_ALL
  ../manalinkeh/tests/mok_legacy_effect_test.c "${mok_legacy_effect_source}")
target_include_directories(mok_legacy_effect_test PRIVATE
  "${SHANDALAR_SRC_ROOT}/manalinkeh" "${SHANDALAR_SRC_ROOT}")
target_compile_definitions(mok_legacy_effect_test PRIVATE MANALINKEH_STATIC)
if(EMSCRIPTEN)
  target_include_directories(mok_legacy_effect_test BEFORE PRIVATE "${SHANDALAR_SRC_ROOT}/magic/compat")
  target_link_libraries(mok_legacy_effect_test PRIVATE shandalar_platform)
  set_target_properties(mok_legacy_effect_test PROPERTIES SUFFIX ".js")
  target_link_options(mok_legacy_effect_test PRIVATE -sENVIRONMENT=node -sEXIT_RUNTIME=1)
elseif(SHANDALAR_BUILD_TESTS)
  add_test(NAME mok_legacy_effect_test COMMAND mok_legacy_effect_test)
endif()
if(SHANDALAR_BUILD_TESTS)
  set_property(TARGET mok_legacy_effect_test PROPERTY EXCLUDE_FROM_ALL FALSE)
endif()

add_executable(card_image_cache_test EXCLUDE_FROM_ALL ../drawcardlib-modded/tests/image_cache_test.c)
target_compile_definitions(card_image_cache_test PRIVATE SHANDALAR_SDL_WIN32_COMPAT SHANDALAR_MODDED_LIBS)
target_link_libraries(card_image_cache_test PRIVATE shandalar_duel_engine)
if(SHANDALAR_BUILD_TESTS AND NOT EMSCRIPTEN AND SHANDALAR_MODDED_ASSET_DIR)
  add_test(NAME card_image_cache_test COMMAND card_image_cache_test "${SHANDALAR_MODDED_ASSET_DIR}")
endif()

add_executable(adventure_deck_test EXCLUDE_FROM_ALL tests/adventure_deck_test.c)
target_include_directories(adventure_deck_test PRIVATE "${SHANDALAR_SRC_ROOT}")
if(SHANDALAR_BUILD_TESTS AND NOT EMSCRIPTEN)
  add_test(NAME adventure_deck_test COMMAND adventure_deck_test)
endif()

if(SHANDALAR_BUILD_TESTS AND WIN32)
  add_executable(adventure_save_test tests/adventure_save_test.c save/state.c)
  target_include_directories(adventure_save_test PRIVATE "${SHANDALAR_SRC_ROOT}/magic/compat" "${SHANDALAR_SRC_ROOT}")
  target_compile_definitions(adventure_save_test PRIVATE SHANDALAR MODERN_FIXES)
  target_link_libraries(adventure_save_test PRIVATE adventure_protobuf shandalar_platform)
  add_test(NAME adventure_save_test COMMAND adventure_save_test)

  add_executable(card_pool_test tests/card_pool_test.c src/card_pool.c)
  target_include_directories(card_pool_test PRIVATE "${SHANDALAR_SRC_ROOT}")
  target_link_libraries(card_pool_test PRIVATE shandalar_platform)
  add_test(NAME card_pool_test COMMAND card_pool_test)
  set_tests_properties(card_pool_test PROPERTIES TIMEOUT 20)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(campaign_test_source "${CMAKE_CURRENT_BINARY_DIR}/generated/campaign_functions.c")
  add_custom_command(OUTPUT "${campaign_test_source}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/select_campaign_functions.py"
            "${SHANDALAR_SRC_ROOT}" "${campaign_test_source}"
    DEPENDS tests/select_campaign_functions.py src/adventure_new_game.c src/shandalar.c src/visitLocation.c src/magic_runtime.c
            ../magic/src/carddata.c ../magic/src/duel.c ../magic/src/duel_card_state.c
            ../magic/src/duel_engine_main_wndproc.c ../magic/src/shared_startup.c
            ../magic/src/duel_ai_support.c
            ../magic/src/cardlist.c
            ../magic/src/duel_stack.c
    VERBATIM
  )
  add_executable(campaign_new_game_test tests/campaign_new_game_test.c "${campaign_test_source}"
                 src/card_pool.c src/campaign_card_pool.c ../deckdll/src/card_db.c)
  target_include_directories(campaign_new_game_test PRIVATE "${SHANDALAR_SRC_ROOT}")
  target_include_directories(campaign_new_game_test BEFORE PRIVATE "${SHANDALAR_SRC_ROOT}/magic/compat")
  target_compile_definitions(campaign_new_game_test PRIVATE SHANDALAR MODERN_FIXES)
  target_link_libraries(campaign_new_game_test PRIVATE shandalar_platform)
  add_test(NAME coded_card_mask_test COMMAND campaign_new_game_test --coded-mask-only)
  if(EXISTS "${SHANDALAR_MODDED_ASSET_DIR}/concise.csv")
    add_test(NAME campaign_new_game_test COMMAND campaign_new_game_test "${SHANDALAR_MODDED_ASSET_DIR}")
    add_test(NAME campaign_availability_test COMMAND campaign_new_game_test --availability-only "${SHANDALAR_MODDED_ASSET_DIR}")
    # Both modes write the same temporary Shandalar.ini fixture.
    set_tests_properties(campaign_new_game_test campaign_availability_test PROPERTIES
                         TIMEOUT 20 RESOURCE_LOCK campaign_card_pool_fixture)
  endif()
  set(mok_test_engine_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_test_engine.c")
  add_custom_command(OUTPUT "${mok_test_engine_source}"
    COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/magic/tests/select_engine_functions.py"
            "${SHANDALAR_SRC_ROOT}/magic/src" "${mok_test_engine_source}"
    DEPENDS ../magic/tests/select_engine_functions.py ../magic/src/duel.c
            ../magic/src/duel_card_state.c ../magic/src/duel_stack.c
            ../magic/src/duel_ai.c ../magic/src/duel_main_phase_combat_damage.c ../magic/src/duel_main_phase.c
            ../magic/src/dialog.c ../magic/src/global_state.c
            ../magic/src/duel_engine_lifeclass_wndproc.c
    VERBATIM
  )
  set(mok_ai_bridge_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_ai_bridge.c")
  add_custom_command(OUTPUT "${mok_ai_bridge_source}"
    COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/manalinkeh/tests/select_ai_bridge_functions.py"
            "${SHANDALAR_SRC_ROOT}/manalinkeh/functions" "${mok_ai_bridge_source}"
    DEPENDS ../manalinkeh/tests/select_ai_bridge_functions.py
            ../manalinkeh/functions/engine.c ../manalinkeh/functions/deck.c
            ../manalinkeh/functions/windows.c ../manalinkeh/functions/static_host.c
            ../manalinkeh/functions/targets.c
            ../manalinkeh/functions/events.c
    VERBATIM
  )
  set_source_files_properties("${mok_ai_bridge_source}" PROPERTIES
    COMPILE_DEFINITIONS MANALINKEH_STATIC
    INCLUDE_DIRECTORIES "${SHANDALAR_SRC_ROOT}/manalinkeh;${SHANDALAR_SRC_ROOT}/manalinkeh/functions"
  )
  add_executable(mok_engine_test ../magic/tests/mok_engine_test.c "${mok_test_engine_source}"
                 "${mok_ai_bridge_source}" ../magic/src/duel_host.c)
  target_include_directories(mok_engine_test PRIVATE "${SHANDALAR_SRC_ROOT}")
  target_include_directories(mok_engine_test BEFORE PRIVATE "${SHANDALAR_SRC_ROOT}/magic/compat")
  target_compile_definitions(mok_engine_test PRIVATE SHANDALAR MODERN_FIXES)
  target_link_libraries(mok_engine_test PRIVATE shandalar_platform)
  target_compile_options(mok_engine_test PRIVATE
    "/FI${SHANDALAR_SRC_ROOT}/manalinkeh/mok_manalink_redirects.h")
  add_test(NAME mok_engine_test COMMAND mok_engine_test)

  set(mok_mana_payment_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_mana_payment.c")
  add_custom_command(OUTPUT "${mok_mana_payment_source}"
    COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/manalinkeh/tests/select_mana_payment_functions.py"
            "${SHANDALAR_SRC_ROOT}" "${mok_mana_payment_source}"
    DEPENDS ../manalinkeh/tests/select_mana_payment_functions.py
            ../manalinkeh/functions/engine.c ../manalinkeh/functions/ai.c ../magic/src/duel_mana.c
    VERBATIM
  )
  add_executable(mok_mana_payment_test ../manalinkeh/tests/mok_mana_payment_test.c "${mok_mana_payment_source}")
  target_include_directories(mok_mana_payment_test PRIVATE "${SHANDALAR_SRC_ROOT}/manalinkeh" "${SHANDALAR_SRC_ROOT}")
  target_include_directories(mok_mana_payment_test BEFORE PRIVATE "${SHANDALAR_SRC_ROOT}/magic/compat")
  target_compile_definitions(mok_mana_payment_test PRIVATE MANALINKEH_STATIC)
  target_link_libraries(mok_mana_payment_test PRIVATE shandalar_platform)
  add_test(NAME mok_mana_payment_test COMMAND mok_mana_payment_test)

  set(mok_legacy_text_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_legacy_text.c")
  add_custom_command(OUTPUT "${mok_legacy_text_source}"
    COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/manalinkeh/tests/select_legacy_text_functions.py"
            "${SHANDALAR_SRC_ROOT}/manalinkeh/functions/windows.c"
            "${SHANDALAR_SRC_ROOT}/manalinkeh/functions/functions.c" "${mok_legacy_text_source}"
    DEPENDS ../manalinkeh/tests/select_legacy_text_functions.py ../manalinkeh/functions/windows.c
            ../manalinkeh/functions/functions.c ../manalinkeh/functions/global_checking.c
    VERBATIM
  )
  add_executable(mok_legacy_text_test ../manalinkeh/tests/mok_legacy_text_test.c "${mok_legacy_text_source}")
  target_include_directories(mok_legacy_text_test PRIVATE "${SHANDALAR_SRC_ROOT}/manalinkeh")
  target_compile_definitions(mok_legacy_text_test PRIVATE MANALINKEH_STATIC)
  add_test(NAME mok_legacy_text_test COMMAND mok_legacy_text_test)

  set(mok_ui_text_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mok_ui_text.c")
  add_custom_command(OUTPUT "${mok_ui_text_source}"
    COMMAND "${Python3_EXECUTABLE}" "${SHANDALAR_SRC_ROOT}/manalinkeh/tests/select_ui_text_initializers.py"
            "${SHANDALAR_SRC_ROOT}/manalinkeh/functions/windows.c"
            "${SHANDALAR_SRC_ROOT}/manalinkeh/functions/has_creature_type.c" "${mok_ui_text_source}"
    DEPENDS ../manalinkeh/tests/select_ui_text_initializers.py ../manalinkeh/functions/windows.c
            ../manalinkeh/functions/has_creature_type.c
    VERBATIM
  )
  set_source_files_properties("${mok_ui_text_source}" PROPERTIES
    COMPILE_DEFINITIONS MANALINKEH_STATIC
    INCLUDE_DIRECTORIES "${SHANDALAR_SRC_ROOT}/manalinkeh"
  )
  add_executable(global_strings_test
    ../magic/tests/global_strings_test.c
    ../magic/src/global_strings.c
    "${mok_ui_text_source}"
  )
  target_link_libraries(global_strings_test PRIVATE shandalar_platform)
  add_test(NAME global_strings_test COMMAND global_strings_test)
endif()

if(SHANDALAR_BUILD_TESTS AND NOT EMSCRIPTEN)
  add_executable(adventure_imgui_test tests/adventure_imgui_test.cpp src/adventure_imgui.cpp)
  target_include_directories(adventure_imgui_test PRIVATE src)
  target_link_libraries(adventure_imgui_test PRIVATE legacy_imgui)
  add_test(NAME adventure_imgui_test COMMAND adventure_imgui_test)
endif()
