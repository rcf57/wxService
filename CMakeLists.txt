#---------------------------------------------------------------------------
# Author:      Claudio Fabiano Rossato
# Copyright:   (c) 2026 Claudio Fabiano Rossato
#---------------------------------------------------------------------------

# Minimum CMake version (3.13+ required for target_link_options)
cmake_minimum_required (VERSION 3.13)

# Project name and languages
set (APP_NAME "wxService")
project(${APP_NAME} LANGUAGES C CXX)

# Output directories configuration
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "Configs" FORCE)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Module search path
set (CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}")

# Application source files (README.md is listed here so IDEs like Visual Studio show it)
set (BASE_SRC
	wxService.cpp
	SwitchValidator.cpp
	README.md
)

# SrvLib source files
set (SRVLIB_SRC
	SrvLib/BaseSrv.cpp
	SrvLib/SrvCtrl.cpp
	SrvLib/ServMain.cpp
)

# Application header files
set (BASE_HDR
	wxService.h
	SwitchValidator.h
	WorkerThread.h
)

# SrvLib header files
set (SRVLIB_HDR
	SrvLib/BaseSrv.h
	SrvLib/SrvCtrl.h
	SrvLib/Service.h
	SrvLib/ErrCode.h
)

# Windows-specific wxWidgets setup
if (WIN32)
	set(wxWidgets_CONFIGURATION $<$<CONFIG:Debug>:mswud>$<$<CONFIG:Release>:mswu>)

	# Use WXWIN environment variable if defined; allow overriding wxWidgets_LIB_DIR via CMake args
	if(DEFINED ENV{WXWIN})
		set(wxWidgets_ROOT_DIR "$ENV{WXWIN}")
		if(NOT DEFINED wxWidgets_LIB_DIR)
			set(wxWidgets_LIB_DIR "${wxWidgets_ROOT_DIR}/lib/vc_dll")
		endif()
	endif()
endif()

# Locate wxWidgets.
# Note: 'core' is currently included because wxService.cpp includes <wx/wx.h>.
# For headless Linux servers without GTK/X11, replace <wx/wx.h> with base-only headers
# and reduce COMPONENTS to 'base' (plus 'net'/'xml' only if your service needs them).
find_package (wxWidgets COMPONENTS base core net xml REQUIRED)

if (wxWidgets_FOUND)
	include(${wxWidgets_USE_FILE})
else()
	message(FATAL_ERROR "wxWidgets NOT FOUND!")
endif()

# Executable target
add_executable(${PROJECT_NAME}
	${BASE_HDR}
	${SRVLIB_HDR}
	${BASE_SRC}
	${SRVLIB_SRC}
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
	_CONSOLE
)

target_link_libraries(${PROJECT_NAME} PRIVATE
	${wxWidgets_LIBRARIES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
	${wxWidgets_INCLUDE_DIRS}
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/SrvLib
)

# Ensure console subsystem on MSVC
if (MSVC)
	target_link_options(${PROJECT_NAME} PRIVATE "/SUBSYSTEM:CONSOLE")
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_NAME ${APP_NAME})