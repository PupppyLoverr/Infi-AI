# nexiloop Setup Assistant: built in the installer's tree so it shares its pages and components.
add_executable(nexiloop-setup-assistant main.cpp setup_window.cpp setup_window.h setup_pages.cpp setup_pages.h)
target_link_libraries(nexiloop-setup-assistant PRIVATE installer-ui)
install(TARGETS nexiloop-setup-assistant RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS nexiloop-setup-helper DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES nexiloop-setup-assistant.desktop DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/xdg/autostart)
install(FILES org.nexiloop.setup-helper.policy DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(DIRECTORY data/browsers/ DESTINATION ${CMAKE_INSTALL_DATADIR}/nexiloop/setup-browsers)
install(FILES nexiloop-pending-browsers.service DESTINATION lib/systemd/system)
