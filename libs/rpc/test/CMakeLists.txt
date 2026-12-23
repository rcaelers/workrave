if (HAVE_TESTS)
  add_executable(rpc-duration-test DurationTest.cc)
  target_link_libraries(rpc-duration-test PRIVATE workrave-libs-rpc-common GTest::gtest_main)
  workrave_add_test(rpc-duration-test)
endif()

if (HAVE_GRPC AND HAVE_TESTS)
  add_executable(workrave-libs-rpc-test
    RpcTestServer.cc
    RpcKeyedServer.cc
    Test.cc)

  rpc_generate_source(${CMAKE_CURRENT_SOURCE_DIR}/RpcTestServer.hh ${CMAKE_CURRENT_BINARY_DIR} RpcTest
    TARGET workrave-libs-rpc-test
    PREGENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/gen)
  rpc_generate_source(${CMAKE_CURRENT_SOURCE_DIR}/RpcKeyedServer.hh ${CMAKE_CURRENT_BINARY_DIR} RpcKeyed
    TARGET workrave-libs-rpc-test
    PREGENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/gen)

  target_sources(workrave-libs-rpc-test PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}/RpcTestServiceImpl.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcTest.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcTest.grpc.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcKeyedServiceImpl.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcKeyed.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/RpcKeyed.grpc.pb.cc)

  target_include_directories(workrave-libs-rpc-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
    )

  target_link_libraries(workrave-libs-rpc-test PRIVATE
    workrave-libs-rpc
    Boost::boost
    gRPC::grpc++
    protobuf::libprotobuf
    GTest::gtest_main
    ${EXTRA_LIBRARIES}
    )

  workrave_add_test(workrave-libs-rpc-test)

endif()

if (HAVE_DBUS AND HAVE_TESTS)
  add_executable(workrave-libs-rpc-dbus-common-test DBusCommonTest.cc)
  target_link_libraries(workrave-libs-rpc-dbus-common-test PRIVATE
    workrave-libs-rpc-dbus-common
    GTest::gtest_main)
  workrave_add_test(workrave-libs-rpc-dbus-common-test)
endif()
