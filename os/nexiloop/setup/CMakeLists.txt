cmake_minimum_required(VERSION 3.22)
project(nexiloop-setup VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CutefishToolkit QUIET)

add_executable(nexiloop-setup
    src/pages.cpp
    src/pages.h
    src/main.cpp
)

if(TARGET Cutefish::Toolkit)
    target_compile_definitions(nexiloop-setup PRIVATE NEXILOOP_HAS_CUTEFISH_TOOLKIT=1)
    target_link_libraries(nexiloop-setup PRIVATE Cutefish::Toolkit)
endif()

install(TARGETS nexiloop-setup RUNTIME DESTINATION bin)
install(FILES nexiloop-setup.desktop DESTINATION share/applications)
install(FILES nexiloop-setup-autostart.desktop DESTINATION /etc/xdg/autostart)
