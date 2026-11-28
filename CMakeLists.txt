cmake_minimum_required(VERSION 3.16)

project(AcrobatX
    VERSION 1.0.0
    DESCRIPTION "AcrobatX PDF Studio - lightweight PDF reader and document manager"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/O2 /EHsc)
else()
    add_compile_options(-O2 -fno-strict-aliasing)
endif()

# ---------------------------------------------------------------------------
# Qt
# ---------------------------------------------------------------------------
set(QT_MIN_VERSION "5.12")
find_package(Qt5 ${QT_MIN_VERSION} REQUIRED COMPONENTS Widgets PrintSupport Network Test)

# ---------------------------------------------------------------------------
# MuPDF (static libraries built from the pinned source release)
#
# Expected layout under MUPDF_ROOT:
#   include/mupdf/*.h
#   lib/libmupdf.a  lib/libmupdf-third.a   (or mupdf.lib / mupdf-third.lib)
# ---------------------------------------------------------------------------
set(MUPDF_ROOT "" CACHE PATH "Path to a built MuPDF source tree")
if(NOT MUPDF_ROOT)
    message(FATAL_ERROR "MUPDF_ROOT must point to a built MuPDF tree (see docs/BUILDING.md)")
endif()

set(MUPDF_INCLUDE_DIR "${MUPDF_ROOT}/include")

if(WIN32)
    set(MUPDF_LIB "${MUPDF_ROOT}/lib/libmupdf.a")
    set(MUPDF_THIRD_LIB "${MUPDF_ROOT}/lib/libmupdf-third.a")
    if(NOT EXISTS "${MUPDF_LIB}")
        set(MUPDF_LIB "${MUPDF_ROOT}/lib/mupdf.lib")
        set(MUPDF_THIRD_LIB "${MUPDF_ROOT}/lib/mupdf-third.lib")
    endif()
else()
    set(MUPDF_LIB "${MUPDF_ROOT}/lib/libmupdf.a")
    set(MUPDF_THIRD_LIB "${MUPDF_ROOT}/lib/libmupdf-third.a")
endif()

foreach(_lib "${MUPDF_LIB}" "${MUPDF_THIRD_LIB}")
    if(NOT EXISTS "${_lib}")
        message(FATAL_ERROR "MuPDF library not found: ${_lib} (build with: make shared=no libs)")
    endif()
endforeach()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
set(ACROBATX_SOURCES
    src/main.cpp
    src/app/Application.cpp
    src/app/SingleInstance.cpp
    src/settings/Settings.cpp
    src/utilities/Paths.cpp
    src/utilities/PageGeometry.cpp
    src/pdf/PdfEngine.cpp
    src/ui/MainWindow.cpp
    src/ui/PdfView.cpp
    src/ui/ThumbnailsPanel.cpp
    src/ui/OutlinePanel.cpp
    src/ui/FindBar.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ToolsDialogs.cpp
    src/printing/PrintService.cpp
    src/file_association/FileAssociation.cpp
)

set(ACROBATX_HEADERS
    src/app/Application.h
    src/app/SingleInstance.h
    src/settings/Settings.h
    src/utilities/Paths.h
    src/utilities/PageGeometry.h
    src/pdf/PdfEngine.h
    src/ui/MainWindow.h
    src/ui/PdfView.h
    src/ui/ThumbnailsPanel.h
    src/ui/OutlinePanel.h
    src/ui/FindBar.h
    src/ui/SettingsDialog.h
    src/ui/ToolsDialogs.h
    src/printing/PrintService.h
    src/file_association/FileAssociation.h
)

set(ACROBATX_RESOURCES resources/resources.qrc)

if(WIN32)
    set(ACROBATX_RC resources/app.rc)
    enable_language(RC)
endif()

add_executable(AcrobatX WIN32
    ${ACROBATX_SOURCES}
    ${ACROBATX_HEADERS}
    ${ACROBATX_RESOURCES}
    ${ACROBATX_RC}
)

target_include_directories(AcrobatX PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${MUPDF_INCLUDE_DIR}
)

target_link_libraries(AcrobatX PRIVATE
    Qt5::Widgets
    Qt5::PrintSupport
    Qt5::Network
    ${MUPDF_LIB}
    ${MUPDF_THIRD_LIB}
)

if(WIN32)
    target_link_libraries(AcrobatX PRIVATE user32 gdi32 advapi32 ws2_32 winmm bcrypt)
    target_compile_definitions(AcrobatX PRIVATE UNICODE _UNICODE)
endif()

if(APPLE)
    target_link_libraries(AcrobatX PRIVATE "-framework CoreFoundation" "-framework Foundation")
elseif(UNIX)
    target_link_libraries(AcrobatX PRIVATE pthread m dl)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# ---------------------------------------------------------------------------
# Install rules (used by the packaging scripts and CI)
# ---------------------------------------------------------------------------
install(TARGETS AcrobatX RUNTIME DESTINATION bin)
