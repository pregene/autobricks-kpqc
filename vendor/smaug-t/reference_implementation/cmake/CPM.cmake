set(CPM_DOWNLOAD_VERSION 0.42.0)
# SHA-256 of that release's CPM.cmake: the downloaded script is run, so it is
# checked before it is (a cached copy is checked as well)
set(CPM_HASH_SUM
    "2020b4fc42dba44817983e06342e682ecfc3d2f484a581f11cc5731fbe4dce8a")

if(CPM_SOURCE_CACHE)
  # Expand relative path. This is important if the provided path contains a
  # tilde (~)
  get_filename_component(CPM_SOURCE_CACHE ${CPM_SOURCE_CACHE} ABSOLUTE)
  set(CPM_DOWNLOAD_LOCATION
      "${CPM_SOURCE_CACHE}/cpm/CPM_${CPM_DOWNLOAD_VERSION}.cmake")
elseif(DEFINED ENV{CPM_SOURCE_CACHE})
  set(CPM_DOWNLOAD_LOCATION
      "$ENV{CPM_SOURCE_CACHE}/cpm/CPM_${CPM_DOWNLOAD_VERSION}.cmake")
else()
  set(CPM_DOWNLOAD_LOCATION
      "${CMAKE_BINARY_DIR}/cmake/CPM_${CPM_DOWNLOAD_VERSION}.cmake")
endif()

if(NOT (EXISTS ${CPM_DOWNLOAD_LOCATION}))
  message(STATUS "Downloading CPM.cmake to ${CPM_DOWNLOAD_LOCATION}")
  file(
    DOWNLOAD
    https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake
    ${CPM_DOWNLOAD_LOCATION}
    EXPECTED_HASH SHA256=${CPM_HASH_SUM})
endif()
file(SHA256 ${CPM_DOWNLOAD_LOCATION} _cpm_sha256)
if(NOT _cpm_sha256 STREQUAL CPM_HASH_SUM)
  message(FATAL_ERROR "${CPM_DOWNLOAD_LOCATION} does not have the SHA-256 "
                      "of CPM.cmake ${CPM_DOWNLOAD_VERSION}; delete it")
endif()

include(${CPM_DOWNLOAD_LOCATION})
