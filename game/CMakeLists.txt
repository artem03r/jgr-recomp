set(_jgr_port_args
  TITLE "Jet Grind Radio"
  OUTPUT_NAME jgr-recomp
  SOURCES
    ${PROJECT_SOURCE_DIR}/src/jgr.cpp
)

# Optional branding and frontend assets; guarded so configure remains valid before assets land.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/icon.png")
  list(APPEND _jgr_port_args ICON "${CMAKE_CURRENT_SOURCE_DIR}/icon.png")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/icon.ico")
  list(APPEND _jgr_port_args ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/icon.ico")
endif()
if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/launcher")
  list(APPEND _jgr_port_args LAUNCHER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher")
endif()

dreamcomp_add_port(jgr ${_jgr_port_args})
