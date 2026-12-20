
cmake_minimum_required(VERSION 3.28)

project(ChronoHeist LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_USE_RESPONSE_FILE_FOR_INCLUDES OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(
    CMAKE_RUNTIME_OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/bin
)



# ==================================================
# Mechanism Logic Library
# ==================================================

add_library(ChronoMechanismLogic STATIC

    src/Mechanisms/LogicCondition.cpp
    src/Mechanisms/SignalRegistry.cpp
)

target_include_directories(
    ChronoMechanismLogic PUBLIC include
)

# ==================================================
# Renderer-independent level validation
# ==================================================

add_library(ChronoLevelValidation STATIC src/Levels/LevelValidator.cpp src/Levels/LevelEnvironment.cpp)
target_include_directories(ChronoLevelValidation PUBLIC include)
target_link_libraries(ChronoLevelValidation PUBLIC ChronoMechanismLogic)

# ==================================================
# Level and Progression Library
# ==================================================

add_library(ChronoLevels STATIC

    src/LevelManager.cpp
    src/Levels/LevelCatalog.cpp
    src/Levels/LevelBuilder.cpp
    src/Levels/Chapter00.cpp
    src/Levels/Chapter00Advanced.cpp
    src/Levels/Chapter01.cpp
    src/Levels/Chapter02.cpp
    src/Levels/Chapter03.cpp
    src/Levels/Chapter04.cpp
    src/Levels/Chapter05.cpp
    src/Levels/Chapter06.cpp
    src/Levels/Chapter07.cpp
    src/Levels/Chapter08.cpp
    src/Levels/Chapter09.cpp
    src/Levels/DeveloperLab.cpp
    src/Levels/TemporalLab.cpp
    src/SaveManager.cpp
)

target_include_directories(
    ChronoLevels PUBLIC include
)

target_link_libraries(
    ChronoLevels PUBLIC

    ChronoLevelValidation
    ChronoMechanismLogic
)



# ==================================================
# Mechanism Runtime Library
# ==================================================

add_library(ChronoMechanisms STATIC

    src/Mechanisms/PressurePlate.cpp
    src/Mechanisms/Switch.cpp
    src/Mechanisms/TimedSwitch.cpp
    src/Mechanisms/SequenceLock.cpp
    src/Mechanisms/LaserBarrier.cpp
    src/Mechanisms/Door.cpp
    src/Mechanisms/MechanismManager.cpp
)

target_include_directories(
    ChronoMechanisms PUBLIC include
)

target_link_libraries(
    ChronoMechanisms PUBLIC

    ChronoMechanismLogic
)

# ==================================================
# World Library
# ==================================================

add_library(ChronoWorld STATIC

    src/World.cpp
    src/DynamicObjects.cpp
)

target_include_directories(
    ChronoWorld PUBLIC include
)

target_link_libraries(
    ChronoWorld PUBLIC

    ChronoLevelValidation
    ChronoMechanisms
)

# Renderer-independent actors, timeline recording and rewind snapshots.
add_library(ChronoActors STATIC
    src/Player.cpp
    src/EchoPlayer.cpp
    src/TimeLoopManager.cpp
    src/RewindEffect.cpp
)
target_include_directories(ChronoActors PUBLIC include)
target_link_libraries(ChronoActors PUBLIC ChronoWorld)

add_library(ChronoGameplay STATIC src/Gameplay/GameplaySession.cpp)
target_include_directories(ChronoGameplay PUBLIC include)
target_link_libraries(ChronoGameplay PUBLIC ChronoActors ChronoLevels)

# Presentation-neutral narrative data and playback. No renderer or account dependencies.
add_library(ChronoNarrative STATIC src/Narrative/NarrativeCatalog.cpp src/Narrative/NarrativeDirector.cpp src/Narrative/NarrativePlayback.cpp)
target_include_directories(ChronoNarrative PUBLIC include)
target_link_libraries(ChronoNarrative PUBLIC ChronoGameplay)

add_library(ChronoAccounts STATIC src/AccountManager.cpp src/Security/PasswordHasher.cpp src/SettingsManager.cpp)
target_include_directories(ChronoAccounts PUBLIC include)
# PBKDF2 is intentionally CPU intensive; avoid an unoptimized debug build
# taking many seconds per login. Other modules retain their normal flags.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(src/Security/PasswordHasher.cpp PROPERTIES COMPILE_OPTIONS "-O2")
elseif(MSVC)
    set_source_files_properties(src/Security/PasswordHasher.cpp PROPERTIES COMPILE_OPTIONS "/O2")
endif()



add_library(ChronoEvents STATIC src/Audio/AudioEvents.cpp src/Audio/GameplayAudio.cpp)
target_link_libraries(ChronoEvents PUBLIC ChronoGameplay)
add_library(ChronoAudio STATIC src/Audio/AudioManager.cpp)
target_include_directories(ChronoAudio PUBLIC include)
target_link_libraries(ChronoEvents PUBLIC ChronoAudio)




find_package(PkgConfig REQUIRED)
pkg_check_modules(ALLEGRO REQUIRED IMPORTED_TARGET
    allegro-5 allegro_image-5 allegro_font-5 allegro_ttf-5 allegro_primitives-5)
pkg_check_modules(AUDIO REQUIRED IMPORTED_TARGET allegro_audio-5 allegro_acodec-5)
add_library(ChronoAudioDevice STATIC src/Audio/AllegroAudio.cpp)
target_link_libraries(ChronoAudioDevice PUBLIC ChronoAudio PkgConfig::AUDIO)

add_library(ChronoAllegroPlatform STATIC
    src/Platform/AllegroPlatform.cpp
    src/Platform/AllegroAssetManager.cpp)
target_include_directories(ChronoAllegroPlatform PUBLIC include)
target_link_libraries(ChronoAllegroPlatform PUBLIC PkgConfig::ALLEGRO)
set(CHRONO_RENDER_SOURCES
    src/Gameplay/AllegroGameplay.cpp
    src/Gameplay/AllegroActorRenderer.cpp
    src/Gameplay/AllegroMechanismRenderer.cpp
    src/Gameplay/AllegroGameMenu.cpp
    src/Gameplay/AllegroTypographyRenderer.cpp
    src/Gameplay/AllegroNarrativeRenderer.cpp)
set(CHRONO_RENDER_LIBS ChronoEvents ChronoAudioDevice ChronoAllegroPlatform ChronoGameplay ChronoAccounts ChronoNarrative)
add_executable(ChronoHeist src/Platform/PlatformMain.cpp ${CHRONO_RENDER_SOURCES})
target_link_libraries(ChronoHeist PRIVATE ${CHRONO_RENDER_LIBS})


# Ship a self-contained asset directory beside the executable. Running from the
# standard checkout build/bin launches retain the checkout assets and saves unless explicitly overridden.
add_custom_target(ChronoRuntimeAssets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:ChronoHeist>/assets"
    COMMAND ${CMAKE_COMMAND} "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "-DDEST=$<TARGET_FILE_DIR:ChronoHeist>/assets"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckRuntimeAssets.cmake"
    COMMENT "Copying Chrono Heist runtime assets" VERBATIM)
add_dependencies(ChronoHeist ChronoRuntimeAssets)

# Keep the developer executable and distributable package independent of PATH.
if(WIN32 AND MINGW)
    get_filename_component(CHRONO_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(NOT CMAKE_OBJDUMP)
        find_program(CMAKE_OBJDUMP NAMES objdump PATHS "${CHRONO_TOOLCHAIN_BIN}" NO_DEFAULT_PATH REQUIRED)
    endif()
    set(CHRONO_DEPLOY_ARGS
        "-DEXE=$<TARGET_FILE:ChronoHeist>"
        "-DTOOLCHAIN_BIN=${CHRONO_TOOLCHAIN_BIN}"
        "-DOBJDUMP=${CMAKE_OBJDUMP}")
    add_custom_target(ChronoRuntimeDLLs ALL
        COMMAND ${CMAKE_COMMAND} ${CHRONO_DEPLOY_ARGS} -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployWindowsRuntime.cmake"
        DEPENDS ChronoHeist VERBATIM)
endif()

# Match the standard source/build/bin profile location used by resolveRuntimeAssets.
get_filename_component(build_parent "${CMAKE_BINARY_DIR}" DIRECTORY)
if(build_parent STREQUAL CMAKE_SOURCE_DIR)
    set(demo_dest "${CMAKE_SOURCE_DIR}")
else()
    set(demo_dest "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endif()
add_custom_target(ChronoDemo ALL
    COMMAND "${CMAKE_COMMAND}" "-DDEST=${demo_dest}"
        "-DTEMPLATE=${CMAKE_SOURCE_DIR}/demo/profiles/agent_demo"
        -P "${CMAKE_SOURCE_DIR}/cmake/InstallDemo.cmake"
    VERBATIM)
add_dependencies(ChronoHeist ChronoDemo)
