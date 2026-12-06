cmake_minimum_required(VERSION 3.16)
project(hi-fi VERSION 2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(GNUInstallDirs)
find_package(CutefishToolkit REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WEBKIT REQUIRED IMPORTED_TARGET cutefish-webkit)
pkg_check_modules(SQLITE REQUIRED IMPORTED_TARGET sqlite3)

# Everything that runs without the engine or a window, and its tests.
add_library(hifi-core STATIC
    src/ask_query.cpp src/history.cpp src/bookmarks.cpp src/downloads.cpp src/agent.cpp src/single_instance.cpp
    src/paths.cpp src/settings.cpp src/session.cpp src/memory_policy.cpp src/blocker.cpp
    src/agents.cpp src/safeguards.cpp src/ai.cpp src/shortcuts.cpp src/boosts.cpp src/importers.cpp src/pages.cpp)
target_include_directories(hifi-core PUBLIC src)
target_link_libraries(hifi-core PUBLIC Cutefish::ToolkitBase PRIVATE PkgConfig::SQLITE)

add_executable(hi-fi src/main.cpp src/web_area.cpp src/ui_draw.cpp src/app.cpp src/browser.cpp src/sidebar.cpp
    src/overlays.cpp src/agent_server.cpp src/ai_runner.cpp src/mpris.cpp)
target_link_libraries(hi-fi PRIVATE hifi-core Cutefish::Toolkit PkgConfig::WEBKIT)
install(TARGETS hi-fi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# The old name keeps working for one release.
install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink hi-fi \$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}/nexiloop-ask)")
install(FILES hi-fi.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/hi-fi.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
# D-Bus activation (org.nexiloop.HiFi) and the skill that teaches agents `hi-fi agent`.
install(FILES data/org.nexiloop.HiFi.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
install(FILES data/hi-fi-agent.md DESTINATION ${CMAKE_INSTALL_DATADIR}/hi-fi/skills/hi-fi-agent RENAME SKILL.md)

include(CTest)
if(BUILD_TESTING)
    foreach(t ask_query_test history_agent_test single_instance_test bookmarks_downloads_test core_test ai_agents_test browser_core_test)
        add_executable(${t} tests/${t}.cpp)
        target_link_libraries(${t} PRIVATE hifi-core PkgConfig::SQLITE)
        add_test(NAME ${t} COMMAND ${t})
    endforeach()
endif()
