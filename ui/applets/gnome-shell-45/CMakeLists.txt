add_subdirectory(src)

if (HAVE_TESTS)
  find_program(NODE_EXECUTABLE NAMES node nodejs)
  if (NODE_EXECUTABLE)
    add_test(NAME workrave-gnome-shell-menu-test
      COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test/menu.test.cjs)
    add_test(NAME workrave-gnome-shell-prelude-test
      COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test/prelude.test.cjs)
  endif()
endif()
