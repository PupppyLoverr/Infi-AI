# nexiloop App Store: Flathub and Debian apps in one window, on the Cutefish toolkit.
cmake_minimum_required(VERSION 3.16)
project(nexiloop-store VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(GNUInstallDirs)
find_package(CutefishToolkit REQUIRED)
find_package(EXPAT REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

file(GLOB STORE_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(STORE_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
string(REPLACE ";" "|" STORE_ICON_LIST "${STORE_ICONS}")
add_custom_command(OUTPUT ${STORE_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${STORE_EMBEDDED}
            -DFILES=${STORE_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${STORE_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(store-core STATIC src/catalog.cpp src/apt.cpp src/flatpak.cpp src/store.cpp src/foreign_apps.cpp)
target_include_directories(store-core PUBLIC src)
target_link_libraries(store-core PUBLIC Cutefish::Toolkit EXPAT::EXPAT ZLIB::ZLIB Threads::Threads ${CMAKE_DL_LIBS})

add_executable(nexiloop-store src/main.cpp src/storewindow.cpp ${STORE_EMBEDDED})
target_include_directories(nexiloop-store PRIVATE src)
target_link_libraries(nexiloop-store PRIVATE store-core)
install(TARGETS nexiloop-store RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES nexiloop-store.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

include(CTest)
if(BUILD_TESTING)
    add_executable(catalog_tool tests/catalog_tool.cpp)
    target_link_libraries(catalog_tool PRIVATE store-core)
    add_executable(foreign_apps_test tests/foreign_apps_test.cpp)
    target_link_libraries(foreign_apps_test PRIVATE store-core)
    add_test(NAME foreign_apps COMMAND foreign_apps_test)
    add_executable(store_catalog_test tests/store_catalog_test.cpp)
    target_link_libraries(store_catalog_test PRIVATE store-core)
    add_test(NAME store_catalog COMMAND store_catalog_test)
endif()
