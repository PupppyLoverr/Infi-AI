cmake_minimum_required(VERSION 3.16)

project(CutefishFramework
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)

include(GNUInstallDirs)
include(CTest)
include(CutefishFrameworkHelpers)

add_subdirectory(clients)
add_subdirectory(files)
# PDFium is fetched by scripts/fetch-pdfium.sh. Hosts without that tree can
# still build the session clients the compositor links.
option(CUTEFISH_WITH_PDF "Build the PDFium wrapper" ON)
if(CUTEFISH_WITH_PDF)
    add_subdirectory(pdf)
endif()

cutefish_add_translations(cutefish-framework SOURCES clients common files)
