set(PLUGINNAME ubx)

set(SRC ubxassistplugin.cpp)
set(HEADERS ubxassistplugin.h
    ${CMAKE_SOURCE_DIR}/lib/iagpsassistance.h
    ${CMAKE_SOURCE_DIR}/lib/ubxcodec.h)

set(CMAKE_AUTOMOC ON)

qt_add_library(${PLUGINNAME}
    MODULE
    ${SRC}
    ${HEADERS}
)

target_include_directories(${PLUGINNAME} PRIVATE ${CMAKE_SOURCE_DIR}/lib)

target_link_libraries(${PLUGINNAME} PRIVATE
    Qt6::Core
    location)

set_target_properties(${PLUGINNAME} PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
)

install(TARGETS ${PLUGINNAME}
    LIBRARY DESTINATION /usr/lib/locationd/plugins
)
