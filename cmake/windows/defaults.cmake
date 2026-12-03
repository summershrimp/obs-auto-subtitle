# CMake Windows defaults module

include_guard(GLOBAL)

# Enable find_package targets to become globally available targets
set(CMAKE_FIND_PACKAGE_TARGETS_GLOBAL TRUE)

if(AUTOSUB_AUTO_FETCH_OBS)
  include(buildspec)
endif()
