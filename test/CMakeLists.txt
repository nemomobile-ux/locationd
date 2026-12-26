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
target_link_libraries(test_agps PRIVATE Qt6::Core Qt6::DBus Qt6::Test location)

add_test(NAME agps COMMAND test_agps)

add_executable(test_suplclient test_suplclient.cpp)
target_include_directories(test_suplclient PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_suplclient PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

add_test(NAME suplclient COMMAND test_suplclient)

# Throwaway self-signed certificate for the local TLS server of test_supl_tls
find_program(OPENSSL_EXECUTABLE openssl)
if(OPENSSL_EXECUTABLE)
    set(SUPL_TLS_DIR ${CMAKE_CURRENT_BINARY_DIR}/supl-tls)
    add_custom_command(
        OUTPUT ${SUPL_TLS_DIR}/cert.pem ${SUPL_TLS_DIR}/key.pem
        COMMAND ${CMAKE_COMMAND} -E make_directory ${SUPL_TLS_DIR}
        COMMAND ${OPENSSL_EXECUTABLE} req -x509 -newkey rsa:2048 -nodes -days 3650 -subj /CN=127.0.0.1
                -addext subjectAltName=IP:127.0.0.1 -keyout ${SUPL_TLS_DIR}/key.pem -out ${SUPL_TLS_DIR}/cert.pem
        VERBATIM)

    add_executable(test_supl_tls test_supl_tls.cpp ${SUPL_TLS_DIR}/cert.pem ${SUPL_TLS_DIR}/key.pem)
    target_include_directories(test_supl_tls PRIVATE ${CMAKE_SOURCE_DIR}/lib)
    target_compile_definitions(test_supl_tls PRIVATE SUPL_TLS_DIR="${SUPL_TLS_DIR}")
    target_link_libraries(test_supl_tls PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

    add_test(NAME supl_tls COMMAND test_supl_tls)
else()
    message(WARNING "openssl not found: test supl_tls is not built")
    add_test(NAME supl_tls COMMAND false)
    set_tests_properties(supl_tls PROPERTIES DISABLED TRUE)
endif()

add_executable(test_supl_interop test_supl_interop.cpp)
target_include_directories(test_supl_interop PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_supl_interop PRIVATE Qt6::Core Qt6::Network Qt6::Test location)

add_test(NAME supl_interop COMMAND test_supl_interop)

# Provider plugin named like the GPS plugin, for the gps\enabled setting
add_library(test_fakeprovider MODULE fakeprovider/fakeprovider.h)
set_target_properties(test_fakeprovider PROPERTIES
    OUTPUT_NAME gps
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fakeplugins)
target_include_directories(test_fakeprovider PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(test_fakeprovider PRIVATE Qt6::Core Qt6::Positioning location)

add_executable(test_locationsettings test_locationsettings.cpp)
target_include_directories(test_locationsettings PRIVATE ${CMAKE_SOURCE_DIR}/lib)
target_compile_definitions(test_locationsettings PRIVATE FAKE_PLUGIN_DIR="${CMAKE_CURRENT_BINARY_DIR}/fakeplugins")
target_link_libraries(test_locationsettings PRIVATE Qt6::Core Qt6::Test location)
add_dependencies(test_locationsettings test_fakeprovider)

add_test(NAME locationsettings COMMAND test_locationsettings)

add_executable(test_geolocateclient test_geolocateclient.cpp httpstub.h)
target_link_libraries(test_geolocateclient PRIVATE Qt6::Core Qt6::Network Qt6::Positioning Qt6::Test location)
add_test(NAME geolocateclient COMMAND test_geolocateclient)

# The plugin sources are built into the tests to reach their request builders
add_executable(test_wifiplugin test_wifiplugin.cpp httpstub.h ${CMAKE_SOURCE_DIR}/plugins/wifi/wifiplugin.cpp
    ${CMAKE_SOURCE_DIR}/plugins/wifi/wifiplugin.h)
target_include_directories(test_wifiplugin PRIVATE ${CMAKE_SOURCE_DIR}/plugins/wifi)
target_link_libraries(test_wifiplugin PRIVATE Qt6::Core Qt6::DBus Qt6::Network Qt6::Positioning Qt6::Test location)
add_test(NAME wifiplugin COMMAND dbus-run-session -- $<TARGET_FILE:test_wifiplugin>)

add_executable(test_cellplugin test_cellplugin.cpp httpstub.h ${CMAKE_SOURCE_DIR}/plugins/ofono/cellplugin.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ofono/cellplugin.h)
target_include_directories(test_cellplugin PRIVATE ${CMAKE_SOURCE_DIR}/plugins/ofono)
target_link_libraries(test_cellplugin PRIVATE Qt6::Core Qt6::DBus Qt6::Network Qt6::Positioning Qt6::Test location)
add_test(NAME cellplugin COMMAND dbus-run-session -- $<TARGET_FILE:test_cellplugin>)

add_executable(test_geoipplugin test_geoipplugin.cpp httpstub.h ${CMAKE_SOURCE_DIR}/plugins/geoip/geoipplugin.cpp
    ${CMAKE_SOURCE_DIR}/plugins/geoip/geoipplugin.h)
target_include_directories(test_geoipplugin PRIVATE ${CMAKE_SOURCE_DIR}/plugins/geoip)
target_link_libraries(test_geoipplugin PRIVATE Qt6::Core Qt6::DBus Qt6::Network Qt6::Positioning Qt6::Test location)
add_test(NAME geoipplugin COMMAND dbus-run-session -- $<TARGET_FILE:test_geoipplugin>)
