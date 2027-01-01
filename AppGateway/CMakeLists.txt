# If not stated otherwise in this file or this component's license file the
# following copyright and licenses apply:
#
# Copyright 2020 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

set(PLUGIN_NAME AppGateway)
set(MODULE_NAME ${NAMESPACE}${PLUGIN_NAME})

set(VERSION_MAJOR 1)
set(VERSION_MINOR 0)
set(VERSION_PATCH 0)

add_compile_definitions(APPGATEWAY_MAJOR_VERSION=${VERSION_MAJOR})
add_compile_definitions(APPGATEWAY_MINOR_VERSION=${VERSION_MINOR})
add_compile_definitions(APPGATEWAY_PATCH_VERSION=${VERSION_PATCH})

set(MODULE_VERSION ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH})

set(PLUGIN_APPGATEWAY_STARTUPORDER "" CACHE STRING "To configure startup order of AppGateway plugin")
set(PLUGIN_APPGATEWAY_AUTOSTART "false" CACHE STRING "Automatically start AppGateway plugin")

message("Setup ${MODULE_NAME} v${MODULE_VERSION}")

find_package(${NAMESPACE}Plugins REQUIRED)
find_package(${NAMESPACE}Definitions REQUIRED)
find_package(CompileSettingsDebug CONFIG REQUIRED)
find_package(${NAMESPACE}Helpers CONFIG REQUIRED)

add_library(${MODULE_NAME} SHARED
        AppGateway.cpp
        AppGatewayImplementation.cpp
        AppGatewayResponderImplementation.cpp
        AppGatewayTelemetry.cpp
        Resolver.cpp
	Module.cpp)

target_include_directories(${MODULE_NAME} PRIVATE ../helpers)
target_include_directories(${MODULE_NAME} PRIVATE ./resolutions)

set_target_properties(${MODULE_NAME} PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED YES)

target_compile_definitions(${MODULE_NAME} PRIVATE MODULE_NAME=Plugin_${PLUGIN_NAME})

# Add platform-specific paths
if(BUILD_CONFIG_PATH)
        target_compile_definitions(${MODULE_NAME} PRIVATE BUILD_CONFIG_PATH="${BUILD_CONFIG_PATH}")
endif()

if(VENDOR_CONFIG_PATH)
        target_compile_definitions(${MODULE_NAME} PRIVATE VENDOR_CONFIG_PATH="${VENDOR_CONFIG_PATH}")
endif()

# Add App Gateway Automation definitions if enabled
if(ENABLE_APP_GATEWAY_AUTOMATION)
    target_compile_definitions(${MODULE_NAME} PRIVATE ENABLE_APP_GATEWAY_AUTOMATION)
    if(AUTOMATION_APP_ID)
        target_compile_definitions(${MODULE_NAME} PRIVATE AUTOMATION_APP_ID=${AUTOMATION_APP_ID})
    endif()
    if(APP_GATEWAY_ENHANCED_LOGGING_INDICATOR)
        target_compile_definitions(${MODULE_NAME} PRIVATE APP_GATEWAY_ENHANCED_LOGGING_INDICATOR=${APP_GATEWAY_ENHANCED_LOGGING_INDICATOR})
    endif()
endif()

target_link_libraries(${MODULE_NAME} 
        PRIVATE
        CompileSettingsDebug::CompileSettingsDebug
        ${NAMESPACE}Plugins::${NAMESPACE}Plugins
        ${NAMESPACE}Definitions::${NAMESPACE}Definitions
        PUBLIC ${NAMESPACE}::${NAMESPACE}Helpers)

# Link telemetry_msgsender library if telemetry logging is enabled
if(BUILD_ENABLE_TELEMETRY_LOGGING)
        find_library(TELEMETRY_MSGSENDER_LIB telemetry_msgsender)
        if(NOT TELEMETRY_MSGSENDER_LIB)
                message(FATAL_ERROR "telemetry_msgsender library not found while BUILD_ENABLE_TELEMETRY_LOGGING is enabled")
        endif()

        target_link_libraries(${MODULE_NAME}
                        PRIVATE
                        ${TELEMETRY_MSGSENDER_LIB})
endif()

# To error any missing links (skip for L2 test builds: -Wl,-z,defs embeds libgcov.a
# statically, preventing __gcov_* symbol sharing and breaking coverage data collection)
if(NOT RDK_SERVICE_L2_TEST)
    target_link_options(${MODULE_NAME} PRIVATE -Wl,-z,defs)
endif()

if (RDK_SERVICE_L2_TEST)
   find_library(TESTMOCKLIB_LIBRARIES NAMES TestMocklib)
   if (TESTMOCKLIB_LIBRARIES)
       message ("linking mock libraries ${TESTMOCKLIB_LIBRARIES} library")
       target_link_libraries(${MODULE_NAME} PRIVATE ${TESTMOCKLIB_LIBRARIES})
   else (TESTMOCKLIB_LIBRARIES)
       message ("Require ${TESTMOCKLIB_LIBRARIES} library")
   endif (TESTMOCKLIB_LIBRARIES)
endif (RDK_SERVICE_L2_TEST)

install(TARGETS ${MODULE_NAME}
        DESTINATION lib/${STORAGE_DIRECTORY}/plugins)

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/resolutions/resolution.base.json
        DESTINATION "/etc/app-gateway/")

write_config(${PLUGIN_NAME})
