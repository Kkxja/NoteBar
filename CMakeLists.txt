cmake_minimum_required(VERSION 3.21)

project(NoteBar VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NOTEBAR_BUILD_TESTS "Build unit tests" ON)

if(MSVC)
    add_compile_options(/utf-8 /permissive-)
endif()

function(notebar_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(
            ${target} PRIVATE -Wall -Wextra -Wpedantic
        )
    endif()
endfunction()

find_package(
    Qt6 6.5 REQUIRED
    COMPONENTS Core Gui Quick QuickControls2 Widgets Test
)

find_package(Threads REQUIRED)

qt_standard_project_setup()

# SQLite

set(SQLITE_DIR ${CMAKE_SOURCE_DIR}/third_party/sqlite)

if(NOT EXISTS ${SQLITE_DIR}/sqlite3.c
   OR NOT EXISTS ${SQLITE_DIR}/sqlite3.h)
    message(FATAL_ERROR
        "SQLite amalgamation not found.\n"
        "Download sqlite-amalgamation-*.zip from "
        "https://www.sqlite.org/download.html\n"
        "and copy sqlite3.c and sqlite3.h into "
        "third_party/sqlite/"
    )
endif()

add_library(
    sqlite3_amalgamation STATIC
    ${SQLITE_DIR}/sqlite3.c
)

target_include_directories(
    sqlite3_amalgamation SYSTEM PUBLIC
    ${SQLITE_DIR}
)

target_compile_definitions(
    sqlite3_amalgamation PRIVATE
    SQLITE_ENABLE_FTS5
    SQLITE_THREADSAFE=1
    SQLITE_DQS=0
    SQLITE_OMIT_LOAD_EXTENSION
    SQLITE_OMIT_DEPRECATED
)

target_link_libraries(
    sqlite3_amalgamation PUBLIC
    Threads::Threads
)

if(MSVC)
    target_compile_options(
        sqlite3_amalgamation PRIVATE /w
    )
else()
    target_compile_options(
        sqlite3_amalgamation PRIVATE -w
    )
endif()

# Ядро

add_library(notebar_core STATIC
    src/app/AppPaths.cpp
    src/app/SingleInstance.cpp

    src/controllers/DockController.cpp
    src/controllers/AuthController.cpp
    src/controllers/ExportController.cpp
    src/controllers/ItemListModel.cpp
    src/controllers/RetentionController.h

    src/platform/win/ClipboardListener.cpp
    src/platform/win/DockGeometry.cpp
    src/platform/win/WindowStyle.cpp

    src/services/ClipboardService.cpp
    src/services/AuthService.cpp
    src/services/ExpiryCollector.cpp
    src/services/ExportService.cpp
    src/services/ItemService.cpp
    src/services/TextItem.cpp
    src/services/UrlDetector.cpp
    src/services/WriterThread.cpp

    src/storage/Crypto.cpp
    src/storage/Database.cpp
    src/storage/Migrations.cpp
    src/storage/IntegrityGuard.cpp
    src/storage/SqliteItemRepository.cpp
    src/storage/ImageStore.cpp

    src/controllers/StartupController.h
)

target_include_directories(
    notebar_core PUBLIC src
)

target_link_libraries(
    notebar_core PUBLIC
    Qt6::Core
    Qt6::Gui
    sqlite3_amalgamation
    Threads::Threads
)

if(WIN32)
    target_link_libraries(
        notebar_core PUBLIC
        crypt32
        shell32
        bcrypt
    )
endif()

notebar_set_warnings(notebar_core)

# Застосунок

qt_add_resources(
    NOTEBAR_RESOURCES
    resources/resources.qrc
)

qt_add_executable(
    NoteBar
    src/main.cpp
    ${NOTEBAR_RESOURCES}
)

if(WIN32)
    enable_language(RC)
    target_sources(NoteBar PRIVATE resources/notebar.rc)
endif()

target_link_libraries(
    NoteBar PRIVATE
    notebar_core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
)

set_target_properties(
    NoteBar PROPERTIES
    WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
)

notebar_set_warnings(NoteBar)

# Тести

if(NOTEBAR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()