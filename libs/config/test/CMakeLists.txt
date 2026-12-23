if (HAVE_TESTS)
  add_executable(delayed-setting-test DelayedSettingTest.cc SimulatedTime.cc)
  target_code_coverage(delayed-setting-test)
  target_include_directories(delayed-setting-test PRIVATE ../src)
  target_link_libraries(delayed-setting-test PRIVATE workrave-libs-config workrave-libs-utils GTest::gtest_main)
  workrave_add_test(delayed-setting-test)

  add_executable(workrave-config-test
    SimulatedTime.cc
    ConfigTests.cc)
  target_code_coverage(workrave-config-test AUTO)

  target_link_libraries(workrave-config-test PRIVATE workrave-libs-config)
  target_link_libraries(workrave-config-test PRIVATE workrave-libs-utils)
  target_link_libraries(workrave-config-test PRIVATE GTest::gtest_main)
  target_include_directories(workrave-config-test PRIVATE ${CMAKE_SOURCE_DIR}/libs/config/src)
  target_compile_definitions(workrave-config-test PRIVATE -DBUILDDIR="${CMAKE_CURRENT_BINARY_DIR}")

  if (HAVE_GSETTINGS)
    target_link_libraries(workrave-config-test PRIVATE ${GLIB_LIBRARIES})
    target_link_directories(workrave-config-test PRIVATE ${GLIB_LIBRARY_DIRS})
    target_include_directories(workrave-config-test PRIVATE ${GLIB_INCLUDE_DIRS})
    add_custom_target(
        config_test_schema ALL
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_CURRENT_SOURCE_DIR}/org.workrave.test.gschema.xml
                ${CMAKE_CURRENT_BINARY_DIR}/org.workrave.test.gschema.xml
        COMMAND ${glib_schema_compiler} ${CMAKE_CURRENT_BINARY_DIR})
  endif()

  if (PLATFORM_OS_MACOS)
    target_include_directories(workrave-config-test PRIVATE ${CMAKE_SOURCE_DIR}/libs/config/src/macos)
    set_source_files_properties(ConfigTests.cc PROPERTIES COMPILE_FLAGS "-x objective-c++ -fobjc-arc")
  endif()

  if (PLATFORM_OS_WINDOWS)
    target_include_directories(workrave-config-test PRIVATE ${CMAKE_SOURCE_DIR}/libs/config/src/windows)
    if (SSP_LIBRARY)
      target_link_libraries(workrave-config-test PRIVATE ${SSP_LIBRARY})
    endif()
  endif()

  workrave_add_test(workrave-config-test)

  if (HAVE_GRPC)
    add_executable(workrave-config-rpc-test RpcConfigTest.cc)
    # workrave-libs-config is built with code-coverage instrumentation
    # (target_code_coverage below); any executable linking it needs the same
    # so the link step can resolve the LLVM profiling runtime symbols that
    # end up in libworkrave-libs-config.a.
    target_code_coverage(workrave-config-rpc-test AUTO)
    target_include_directories(workrave-config-rpc-test PRIVATE
      ${CMAKE_SOURCE_DIR}/libs/config/src
      ${CMAKE_CURRENT_BINARY_DIR}/../src
      )
    target_link_libraries(workrave-config-rpc-test PRIVATE
      workrave-libs-config-rpc
      workrave-libs-config
      workrave-libs-rpc
      workrave-libs-utils
      gRPC::grpc++
      protobuf::libprotobuf
      GTest::gtest_main
      ${EXTRA_LIBRARIES}
      )
    workrave_add_test(workrave-config-rpc-test)
  endif()
endif()
