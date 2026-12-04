enable_testing()
find_package(Qt6 REQUIRED COMPONENTS Core DBus Network Test)

add_executable(test_location test_location.cpp)
target_link_libraries(test_location PRIVATE Qt6::Core Qt6::DBus)

add_executable(test_suplcodec test_suplcodec.cpp)
target_include_directories(test_suplcodec PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_suplcodec PRIVATE Qt6::Core Qt6::Test location)

add_test(NAME suplcodec COMMAND test_suplcodec)

add_executable(test_ubx test_ubx.cpp)
target_include_directories(test_ubx PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_ubx PRIVATE Qt6::Core Qt6::Test location)

add_test(NAME ubx COMMAND test_ubx)

add_executable(test_agps test_agps.cpp)
target_include_directories(test_agps PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_agps PRIVATE Qt6::Core Qt6::Test location)

add_test(NAME agps COMMAND test_agps)

add_executable(test_suplclient test_suplclient.cpp)
target_include_directories(test_suplclient PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_suplclient PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

add_test(NAME suplclient COMMAND test_suplclient)

add_executable(test_supl_tls test_supl_tls.cpp)
target_include_directories(test_supl_tls PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_supl_tls PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

add_test(NAME supl_tls COMMAND test_supl_tls)

add_executable(test_supl_interop test_supl_interop.cpp)
target_include_directories(test_supl_interop PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_supl_interop PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

add_test(NAME supl_interop COMMAND test_supl_interop)
