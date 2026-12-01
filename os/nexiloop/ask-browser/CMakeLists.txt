cmake_minimum_required(VERSION 3.22)
project(nexiloop-ask-browser VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CutefishToolkit QUIET)

add_executable(nexiloop-ask src/main.cpp)
if(TARGET Cutefish::Toolkit)
    target_compile_definitions(nexiloop-ask PRIVATE NEXILOOP_HAS_CUTEFISH_TOOLKIT=1)
    target_link_libraries(nexiloop-ask PRIVATE Cutefish::Toolkit)
endif()

install(TARGETS nexiloop-ask RUNTIME DESTINATION bin)
install(FILES nexiloop-ask.desktop DESTINATION share/applications)
