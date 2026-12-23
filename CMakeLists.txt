cmake_minimum_required(VERSION 3.21)
project(CheatMagic VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(CHEATMAGIC_BUILD_GUI "Construire l'interface Qt6" ON)
option(CHEATMAGIC_BUILD_TESTS "Construire les tests et le jeu d'exemple" ON)
option(CHEATMAGIC_WINDOWS_STUB "Sous Linux : compiler aussi le stub de trainer Windows avec MinGW" ON)

find_package(Threads REQUIRED)

if(WIN32)
    set(CM_STUB_NAME trainer-stub-windows)
else()
    set(CM_STUB_NAME trainer-stub-linux)
endif()

# ---------------------------------------------------------------- speedhack (bibliothèque chargée dans le jeu)
if(UNIX AND NOT APPLE AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_library(cmspeed SHARED src/speedhack/speedhack.c)
    set_target_properties(cmspeed PROPERTIES OUTPUT_NAME cmspeed PREFIX lib C_VISIBILITY_PRESET hidden
                          LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
    target_compile_options(cmspeed PRIVATE -O2 -Wall -Wextra)
    target_link_libraries(cmspeed PRIVATE ${CMAKE_DL_LIBS})
endif()

# ---------------------------------------------------------------- cœur (sans Qt)
add_library(cmcore STATIC
    src/core/i18n.cpp
    src/core/assembler.cpp
    src/core/symbols.cpp
    src/core/types.cpp
    src/core/process.cpp
    src/core/process_linux.cpp
    src/core/process_win.cpp
    src/core/expression.cpp
    src/core/scanner.cpp
    src/core/snapbuf.cpp
    src/core/pointerscan.cpp
    src/core/script.cpp
    src/core/speedhack.cpp
    src/core/trainer.cpp
    src/core/watcher.cpp
)
target_include_directories(cmcore PUBLIC src/core)
target_link_libraries(cmcore PUBLIC Threads::Threads)
if(MSVC)
    target_compile_options(cmcore PRIVATE /W4 /utf-8)
    target_compile_definitions(cmcore PUBLIC NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(cmcore PRIVATE -Wall -Wextra)
endif()

# ---------------------------------------------------------------- désassembleur (Capstone optionnel)
add_library(cmdisasm STATIC src/core/disasm.cpp src/core/debugger.cpp)
target_link_libraries(cmdisasm PUBLIC cmcore)
find_package(capstone CONFIG QUIET)
if(TARGET capstone::capstone)
    target_link_libraries(cmdisasm PUBLIC capstone::capstone)
    target_compile_definitions(cmdisasm PRIVATE CM_HAVE_CAPSTONE)
    message(STATUS "Capstone : trouvé (cmake)")
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND AND NOT CMAKE_CROSSCOMPILING)
        pkg_check_modules(CAPSTONE IMPORTED_TARGET capstone)
    endif()
    if(CAPSTONE_FOUND)
        target_link_libraries(cmdisasm PUBLIC PkgConfig::CAPSTONE)
        target_compile_definitions(cmdisasm PRIVATE CM_HAVE_CAPSTONE)
        message(STATUS "Capstone : trouvé (pkg-config)")
    else()
        message(WARNING "Capstone introuvable : le désassembleur sera désactivé.")
    endif()
endif()

# ---------------------------------------------------------------- stub de trainer autonome
add_executable(trainer-stub
    src/trainer/main.cpp
    src/trainer/engine.cpp
    src/trainer/hotkeys.cpp
    src/trainer/gui.cpp
    src/trainer/music.cpp
    src/trainer/console.cpp
    src/trainer/sysuser.cpp
    src/trainer/window_x11.cpp
    src/trainer/window_win.cpp
    src/trainer/audio_linux.cpp
    src/trainer/audio_win.cpp
)
target_include_directories(trainer-stub PRIVATE src/trainer)
target_link_libraries(trainer-stub PRIVATE cmcore)
set_target_properties(trainer-stub PROPERTIES
    OUTPUT_NAME ${CM_STUB_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/stubs
    WIN32_EXECUTABLE ON)  # Windows : application graphique, sans console
if(WIN32)
    target_sources(trainer-stub PRIVATE resources/trainer.rc)  # icône (remplaçable par trainer)
    target_link_libraries(trainer-stub PRIVATE winmm gdi32 user32)
endif()

# Musique : libxm (lecteur de modules .xm/.mod/.s3m, WTFPL) est écrit en C23 avec des
# extensions GNU. Avec un autre compilateur (MSVC), le stub est construit sans musique.
if(CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang)$")
    add_library(cmxm STATIC
        third_party/libxm/xm.c
        third_party/libxm/load.c
        third_party/libxm/play.c)
    set_target_properties(cmxm PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
    target_include_directories(cmxm PUBLIC third_party/libxm)
    target_compile_options(cmxm PRIVATE -w)
    target_compile_definitions(cmxm PRIVATE
        XM_VERBOSE=0 XM_LINEAR_INTERPOLATION=1 XM_RAMPING=1 XM_LIBXM_DELTA_SAMPLES=1 XM_STRINGS=1
        XM_TIMING_FUNCTIONS=0 XM_MUTING_FUNCTIONS=0 XM_SAMPLE_RATE=0 XM_MICROSTEP_BITS=12
        XM_PANNING_TYPE=8 XM_LOOPING_TYPE=0
        XM_DISABLED_EFFECTS=0ULL XM_DISABLED_VOLUME_EFFECTS=0ULL XM_DISABLED_FEATURES=0ULL)
    target_link_libraries(trainer-stub PRIVATE cmxm)
    target_compile_definitions(trainer-stub PRIVATE CM_HAVE_XM)
else()
    message(WARNING "Compilateur C non GNU/Clang : le stub de trainer sera construit sans musique.")
endif()

if(MSVC)
    set_property(TARGET trainer-stub PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_options(trainer-stub PRIVATE /utf-8)
    target_link_options(trainer-stub PRIVATE /ENTRY:mainCRTStartup)
else()
    target_compile_options(trainer-stub PRIVATE -Wall -Wextra)
    # Binaire entièrement statique : aucune dépendance sur la machine du joueur.
    target_link_options(trainer-stub PRIVATE -static -s)
endif()

# Stub Windows compilé depuis Linux avec MinGW (pour générer des trainers .exe).
if(CHEATMAGIC_WINDOWS_STUB AND UNIX AND NOT CMAKE_CROSSCOMPILING)
    find_program(MINGW_CXX x86_64-w64-mingw32-g++)
    if(MINGW_CXX)
        include(ExternalProject)
        ExternalProject_Add(windows-stub
            SOURCE_DIR ${CMAKE_SOURCE_DIR}
            BINARY_DIR ${CMAKE_BINARY_DIR}/windows-stub
            CMAKE_ARGS
                -DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/mingw-w64.cmake
                -DCMAKE_BUILD_TYPE=Release
                -DCHEATMAGIC_BUILD_GUI=OFF
                -DCHEATMAGIC_BUILD_TESTS=OFF
                -DCHEATMAGIC_WINDOWS_STUB=OFF
            BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target trainer-stub
            INSTALL_COMMAND ${CMAKE_COMMAND} -E copy
                <BINARY_DIR>/stubs/trainer-stub-windows.exe ${CMAKE_BINARY_DIR}/stubs/trainer-stub-windows.exe
            BUILD_ALWAYS ON)
        message(STATUS "MinGW trouvé : le stub Windows sera aussi construit")
    endif()
endif()

# ---------------------------------------------------------------- interface Qt6
if(CHEATMAGIC_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
    qt_standard_project_setup()
    qt_add_executable(cheatmagic WIN32
        src/gui/main.cpp
        src/gui/mainwindow.cpp src/gui/mainwindow.h
        src/gui/processdialog.cpp src/gui/processdialog.h
        src/gui/cheattable.cpp src/gui/cheattable.h
        src/gui/scanresultsmodel.cpp src/gui/scanresultsmodel.h
        src/gui/memoryviewer.cpp src/gui/memoryviewer.h
        src/gui/pointerscandialog.cpp src/gui/pointerscandialog.h
        src/gui/trainerdialog.cpp src/gui/trainerdialog.h
        src/gui/scripteditor.cpp src/gui/scripteditor.h
        src/gui/watchdialog.cpp src/gui/watchdialog.h
        src/gui/patchdialog.cpp src/gui/patchdialog.h
        src/gui/disasmtools.cpp src/gui/disasmtools.h
        src/gui/debuggerpanels.cpp src/gui/debuggerpanels.h
        src/gui/icons.cpp src/gui/icons.h
        src/gui/datatools.cpp src/gui/datatools.h
        src/gui/style.cpp src/gui/style.h
        resources/cheatmagic.qrc
    )
    target_include_directories(cheatmagic PRIVATE src/gui)
    target_link_libraries(cheatmagic PRIVATE Qt6::Widgets Qt6::Concurrent cmcore cmdisasm)
    target_compile_definitions(cheatmagic PRIVATE CHEATMAGIC_VERSION="${PROJECT_VERSION}")
    if(MSVC)
        target_compile_options(cheatmagic PRIVATE /utf-8)
    endif()
    add_dependencies(cheatmagic trainer-stub)
    if(TARGET cmspeed)
        add_dependencies(cheatmagic cmspeed)
    endif()
    if(TARGET windows-stub)
        add_dependencies(cheatmagic windows-stub)
    endif()
    install(TARGETS cheatmagic RUNTIME DESTINATION bin)
    if(UNIX AND NOT APPLE)
        # Arborescence d'un paquet : stubs sous lib/, lanceur et icône pour le menu du bureau.
        install(DIRECTORY ${CMAKE_BINARY_DIR}/stubs/ DESTINATION lib/cheatmagic/stubs USE_SOURCE_PERMISSIONS)
        install(FILES resources/cheatmagic.desktop DESTINATION share/applications)
        install(FILES resources/icons/cheatmagic.svg DESTINATION share/icons/hicolor/scalable/apps)
        install(FILES LICENSE DESTINATION share/licenses/cheatmagic)
        if(TARGET cmspeed)
            install(TARGETS cmspeed LIBRARY DESTINATION lib/cheatmagic)
        endif()
    else()
        install(DIRECTORY ${CMAKE_BINARY_DIR}/stubs/ DESTINATION bin/stubs USE_SOURCE_PERMISSIONS)
    endif()
endif()

# ---------------------------------------------------------------- jeu d'exemple et tests
if(CHEATMAGIC_BUILD_TESTS)
    add_executable(testgame examples/testgame.cpp)
    if(NOT WIN32)
        add_executable(core_test tests/core_test.cpp)
        target_link_libraries(core_test PRIVATE cmcore cmdisasm)
        enable_testing()
        add_test(NAME core COMMAND core_test $<TARGET_FILE:testgame>)
        set_tests_properties(core PROPERTIES TIMEOUT 60)
    endif()
endif()
