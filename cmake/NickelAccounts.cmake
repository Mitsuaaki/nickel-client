# Account picker for the Windows desktop overlay. The SDK stays outside the source tree.
set(NICKEL_GDK_ROOT "" CACHE PATH "Microsoft GDK Windows root containing include/XUser.h and lib/x64")
option(NICKEL_FETCH_GDK "Restore the pinned public Microsoft GDK package when no root is supplied" OFF)
if(NICKEL_FETCH_GDK AND NOT NICKEL_GDK_ROOT)
  set(_gdk_version 2604.6.7932)
  set(_gdk_base "${CMAKE_BINARY_DIR}/_deps/nickel-gdk-${_gdk_version}")
  set(_gdk_file "${_gdk_base}/microsoft.gdk.windows.nupkg")
  set(_gdk_hash "7bff84be798fa775f984ca77c2f1de7bbced19ea03a876e9b24d2d368c3ad261")
  file(MAKE_DIRECTORY "${_gdk_base}")
  file(DOWNLOAD
    "https://api.nuget.org/v3-flatcontainer/microsoft.gdk.windows/${_gdk_version}/microsoft.gdk.windows.${_gdk_version}.nupkg"
    "${_gdk_file}" EXPECTED_HASH "SHA256=${_gdk_hash}" TLS_VERIFY ON TIMEOUT 300)
  set(_gdk_relative "native/260406/windows")
  set(NICKEL_GDK_ROOT "${_gdk_base}/${_gdk_relative}")
  if(NOT EXISTS "${NICKEL_GDK_ROOT}/lib/x64/xgameruntime.lib")
    file(ARCHIVE_EXTRACT INPUT "${_gdk_file}" DESTINATION "${_gdk_base}"
         PATTERNS "${_gdk_relative}/include/*" "${_gdk_relative}/lib/x64/xgameruntime.lib" "LICENSE.md")
  endif()
endif()
target_sources(nickel_overlay PRIVATE native/xbox_accounts.cpp)
target_link_libraries(nickel_overlay PRIVATE runtimeobject uuid)
if(NICKEL_GDK_ROOT)
  if(NOT EXISTS "${NICKEL_GDK_ROOT}/include/XUser.h" OR NOT EXISTS "${NICKEL_GDK_ROOT}/lib/x64/xgameruntime.lib")
    message(FATAL_ERROR "NICKEL_GDK_ROOT must contain the Windows x64 GDK include and lib folders")
  endif()
  set_source_files_properties(native/xbox_accounts.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${NICKEL_GDK_ROOT}/include"
    COMPILE_DEFINITIONS "NICKEL_ACCOUNT_GDK=1;_GAMING_DESKTOP=1")
  target_link_libraries(nickel_overlay PRIVATE "${NICKEL_GDK_ROOT}/lib/x64/xgameruntime.lib")
  message(STATUS "Nickel accounts: Xbox picker and Xbox app")
else()
  message(STATUS "Nickel accounts: Xbox app only. Enable NICKEL_FETCH_GDK for the in-game account picker")
endif()
