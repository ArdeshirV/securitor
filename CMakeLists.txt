cmake_minimum_required(VERSION 3.21)
project(Securitor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(SECURITOR_BUILD_TESTS "Build Securitor tests" ON)
option(SECURITOR_BUNDLE_QT "Bundle Qt runtime libraries/QML/plugins into install tree (self-contained app; DEB uses explicit minimal deps)" OFF)
option(SECURITOR_BUILD_GUI "Build Qt Quick application" ON)
find_package(SQLite3 REQUIRED)
set(SECNET_PREFIX "" CACHE PATH "Prefix of installed libsecnet CMake package (preferred)")
set(SECNET_ROOT "" CACHE PATH "Read-only libsecnet checkout (optional, verified committed API only)")
set(SECNET_LIBRARY "" CACHE FILEPATH "Path to prebuilt libsecnet static library (optional)")
set(BENC_PREFIX "" CACHE PATH "Prefix of installed BENC CMake package (preferred, v2.1.11+)")
set(BENC_ROOT "" CACHE PATH "Read-only benc checkout (optional, verified committed API only)")
set(BENC_LIBRARY_FILE "" CACHE FILEPATH "Path to prebuilt libbenc static library (optional fallback)")

# --- UI-independent core (C++17, no Qt) ---
add_library(securitor_core STATIC
  src/core/settings.cpp
  src/core/document_search.cpp
  src/core/document_session.cpp
  src/core/logger.cpp
  src/core/markdown_renderer.cpp
  src/core/text_codec.cpp
  src/core/text_document.cpp
  src/core/database.cpp
  src/core/settings_store_sqlite.cpp
  src/core/recent_files_store_sqlite.cpp
  src/core/clipboard_guard.cpp
  src/core/communication_store_sqlite.cpp
  src/core/document_store_sqlite.cpp
  src/core/secure_database.cpp
  src/core/workspace_model.cpp
  src/core/workspace_store_sqlite.cpp
  src/core/communication_model.cpp
  src/core/pairing.cpp
  src/core/pairing_store_sqlite.cpp
  src/core/sms_payload.cpp
  src/core/rtf_converter.cpp
  src/core/recent_files.cpp
  src/infrastructure/benc_adapter.cpp
  src/infrastructure/secnet_adapter.cpp
  src/infrastructure/secnet_transport.cpp
  src/infrastructure/file_encryption.cpp
  src/infrastructure/file_store.cpp
  src/infrastructure/qr_code.cpp
)
target_include_directories(securitor_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)
target_link_libraries(securitor_core PUBLIC SQLite::SQLite3)
if(MSVC)
  target_compile_options(securitor_core PRIVATE /W4)
else()
  target_compile_options(securitor_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional OpenCV QR support for pairing QR image encode/decode.
option(SECURITOR_WITH_OPENCV_QR "Enable OpenCV QR encode/decode when OpenCV is installed" ON)
if(SECURITOR_WITH_OPENCV_QR)
  find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs objdetect)
  if(OpenCV_FOUND)
    target_compile_definitions(securitor_core PUBLIC SECURITOR_HAVE_OPENCV_QR=1)
    target_link_libraries(securitor_core PUBLIC opencv_core opencv_imgproc opencv_imgcodecs opencv_objdetect)
    message(STATUS "Found OpenCV ${OpenCV_VERSION}: QR encode/decode enabled")
  else()
    message(STATUS "OpenCV not found: QR encode/decode unavailable (pairing payload still works via text)")
  endif()
endif()

# Preferred: official libsecnet CMake package target (secnet::secnet).
set(SECNET_ENABLED FALSE)
if(SECNET_PREFIX)
  list(APPEND CMAKE_PREFIX_PATH "${SECNET_PREFIX}")
endif()
find_package(secnet 1.1.8 CONFIG QUIET)
if(secnet_FOUND)
  message(STATUS "Found libsecnet package: ${secnet_VERSION}")
  target_compile_definitions(securitor_core PUBLIC SECURITOR_HAVE_SECNET=1)
  target_link_libraries(securitor_core PUBLIC secnet::secnet)
  set(SECNET_ENABLED TRUE)
elseif(SECNET_PREFIX)
  message(WARNING "SECNET_PREFIX set but libsecnet >= 1.1.8 not found (older versions are rejected)")
endif()

# Fallback: read-only libsecnet checkout with prebuilt library.
if(NOT SECNET_ENABLED AND SECNET_ROOT)
  find_path(SECNET_INCLUDE_DIR secnet/secnet.h PATHS "${SECNET_ROOT}/include" NO_DEFAULT_PATH)
  if(NOT SECNET_LIBRARY)
    find_library(SECNET_LIBRARY NAMES secnet PATHS "${SECNET_ROOT}/build" "${SECNET_ROOT}/lib" NO_DEFAULT_PATH)
  endif()
  if(SECNET_INCLUDE_DIR AND SECNET_LIBRARY)
    file(READ "${SECNET_INCLUDE_DIR}/secnet/secnet.h" _secnet_version_h)
    if(NOT (_secnet_version_h MATCHES "SECNET_VERSION_MAJOR +1" AND _secnet_version_h MATCHES "SECNET_VERSION_MINOR +1" AND _secnet_version_h MATCHES "SECNET_VERSION_PATCH +([8-9]|[1-9][0-9])"))
      message(WARNING "libsecnet at ${SECNET_ROOT} is older than 1.1.8; networking disabled")
    else()
      find_package(OpenSSL 3.0 REQUIRED COMPONENTS SSL Crypto)
      target_compile_definitions(securitor_core PUBLIC SECURITOR_HAVE_SECNET=1)
      target_include_directories(securitor_core PRIVATE "${SECNET_INCLUDE_DIR}")
      target_link_libraries(securitor_core PUBLIC "${SECNET_LIBRARY}" OpenSSL::SSL OpenSSL::Crypto)
      set(SECNET_ENABLED TRUE)
    endif()
  else()
    message(WARNING "SECNET_ROOT set but header/library not found; networking adapter disabled")
  endif()
endif()

# Preferred: official BENC CMake package target (benc::benc, v2.1.11+ required
# for streaming file API, FIPS 203 ML-KEM and container format v8).
if(BENC_PREFIX)
  list(APPEND CMAKE_PREFIX_PATH "${BENC_PREFIX}")
endif()
find_package(benc 2.1.11 CONFIG QUIET)
if(benc_FOUND)
  message(STATUS "Found BENC package: ${benc_VERSION} target=benc::benc dir=${benc_DIR}")
  if(TARGET benc::benc)
    target_compile_definitions(securitor_core PUBLIC SECURITOR_HAVE_BENC=1)
    target_link_libraries(securitor_core PUBLIC benc::benc)
    set(BENC_ENABLED TRUE)
  else()
    message(WARNING "benc package found but benc::benc target missing")
  endif()
elseif(BENC_PREFIX)
  message(WARNING "BENC_PREFIX set but BENC package >= 2.1.11 not found")
endif()

# Optional benc adapter fallback: verified committed public API (v2.0.0+).
if(NOT BENC_ENABLED AND BENC_ROOT)
  find_path(BENC_INCLUDE_DIR benc/benc.h PATHS "${BENC_ROOT}/libbenc/include")
  set(_benc_lib "${BENC_LIBRARY_FILE}")
  if(NOT _benc_lib)
    set(_benc_lib "${BENC_ROOT}/libbenc/dist/native/libbenc.a")
  endif()
  if(BENC_INCLUDE_DIR AND _benc_lib AND EXISTS "${_benc_lib}")
    file(READ "${BENC_INCLUDE_DIR}/benc/benc_version.h" _benc_version_h)
    if(NOT (_benc_version_h MATCHES "BENC_VERSION_MAJOR +2" AND _benc_version_h MATCHES "BENC_VERSION_MINOR +1" AND _benc_version_h MATCHES "BENC_VERSION_PATCH +([1-9][0-9])"))
      message(WARNING "BENC at ${BENC_ROOT} is older than 2.1.11; encryption disabled")
    else()
      message(STATUS "Found BENC: ${BENC_INCLUDE_DIR}, ${_benc_lib}")
      target_compile_definitions(securitor_core PUBLIC SECURITOR_HAVE_BENC=1)
      if(WIN32)
        # Link-time static libbenc fallback (Windows headers default to dllimport).
        target_compile_definitions(securitor_core PUBLIC BENC_STATIC)
      endif()
      target_include_directories(securitor_core PRIVATE "${BENC_INCLUDE_DIR}")
      target_link_libraries(securitor_core PUBLIC "${_benc_lib}")
      set(BENC_ENABLED TRUE)
    endif()
  else()
    message(WARNING "BENC_ROOT set but header/library not found; encryption adapter disabled")
    message(WARNING "  BENC_INCLUDE_DIR: ${BENC_INCLUDE_DIR}")
    message(WARNING "  BENC_LIBRARY_FILE: ${_benc_lib}")
  endif()
endif()

# --- Tests (Qt Test only; core itself stays Qt-free) ---
if(SECURITOR_BUILD_TESTS)
  find_package(Qt6 REQUIRED COMPONENTS Test Gui)
  if(UNIX AND NOT APPLE AND NOT ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    set(SECURITOR_DBUS_LIBS Qt6::DBus)
  else()
    set(SECURITOR_DBUS_LIBS "")
  endif()
  enable_testing()
  add_executable(securitor_core_tests tests/unit/test_core.cpp)
  target_link_libraries(securitor_core_tests PRIVATE securitor_core Qt6::Test)
  add_test(NAME core_unit COMMAND securitor_core_tests)

  add_executable(securitor_controller_tests
    tests/unit/test_controller.cpp
    src/app/app_controller.cpp
    src/app/app_controller.hpp
    src/app/keyring.cpp
    src/app/keyring.hpp
  )
  target_include_directories(securitor_controller_tests PRIVATE src)
  if(WIN32)
    set(_keyring_libs advapi32)
  elseif(APPLE)
    set(_keyring_libs "-framework Security" "-framework CoreFoundation")
  else()
    set(_keyring_libs "")
  endif()
  target_link_libraries(securitor_controller_tests PRIVATE securitor_core Qt6::Test ${SECURITOR_DBUS_LIBS} Qt6::Gui ${_keyring_libs})
  add_test(NAME controller_unit COMMAND securitor_controller_tests)
  set_tests_properties(controller_unit PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
  )

  if(SECNET_ENABLED)
    add_executable(securitor_secnet_tests tests/unit/test_secnet_transport.cpp)
    target_link_libraries(securitor_secnet_tests PRIVATE securitor_core Qt6::Test)
    add_test(NAME secnet_transport COMMAND securitor_secnet_tests)
    set_tests_properties(secnet_transport PROPERTIES TIMEOUT 300)
  endif()
endif()

# --- Qt Quick application ---
if(SECURITOR_BUILD_GUI)
  if(WIN32)
    set(_keyring_libs advapi32)
  elseif(APPLE)
    set(_keyring_libs "-framework Security" "-framework CoreFoundation")
  else()
    set(_keyring_libs "")
  endif()
  find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2)
  if(UNIX AND NOT APPLE AND NOT ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
  endif()
  if(ANDROID)
    qt_add_executable(securitor
      src/main.cpp
      src/app/app_controller.cpp
      src/app/keyring.cpp
      resources.qrc
    )
    qt_add_resources(securitor "qml"
      PREFIX "/"
      BASE "ui"
      FILES
        ui/qml/Main.qml
        ui/qml/components/AppButton.qml
        ui/qml/components/NavItem.qml
        ui/qml/components/StatusBadge.qml
        ui/qml/pages/AboutPage.qml
        ui/qml/pages/EditorPage.qml
        ui/qml/pages/FilesPage.qml
        ui/qml/pages/CommunicationsPage.qml
        ui/qml/pages/SettingsPage.qml
        ui/qml/pages/WorkspacePage.qml
    )
  else()
    add_executable(securitor
      src/main.cpp
      src/app/app_controller.cpp
      src/app/keyring.cpp
      resources.qrc
    )
  endif()
  target_include_directories(securitor PRIVATE src)
  target_compile_definitions(securitor PRIVATE SECURITOR_VERSION="${PROJECT_VERSION}")
  if(UNIX AND NOT APPLE)
    set_target_properties(securitor PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
  endif()
  target_link_libraries(securitor PRIVATE
    securitor_core
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    ${SECURITOR_DBUS_LIBS}
    ${_keyring_libs}
  )
  if(MSVC)
    set_target_properties(securitor PROPERTIES WIN32_EXECUTABLE TRUE)
  endif()
  if(ANDROID)
    set_target_properties(securitor PROPERTIES QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/packaging/android")
  endif()

  if(SECURITOR_BUILD_TESTS)
    add_test(NAME gui_smoke COMMAND securitor --smoke)
    set_tests_properties(gui_smoke PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SECURITOR_CONFIG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-config"
      TIMEOUT 20
    )
  endif()
endif()

install(TARGETS securitor_core ARCHIVE DESTINATION lib)
if(SECURITOR_BUILD_GUI)
  if(ANDROID)
    install(TARGETS securitor LIBRARY DESTINATION lib)
  else()
    install(TARGETS securitor RUNTIME DESTINATION bin BUNDLE DESTINATION .)
  endif()
  if(SECURITOR_BUNDLE_QT AND Qt6_VERSION VERSION_GREATER_EQUAL 6.5)
    qt_generate_deploy_app_script(
      TARGET securitor
      OUTPUT_SCRIPT _securitor_deploy_script
      NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${_securitor_deploy_script})
    # Self-contained Qt runtime for the packaged app: QML import modules and
    # platform plugins alongside the deployed libraries (qt.conf sets Prefix=..).
    get_filename_component(_qt_root "${Qt6_DIR}/../../.." ABSOLUTE)
    if(EXISTS "${_qt_root}/qml")
      install(DIRECTORY "${_qt_root}/qml" DESTINATION .)
    endif()
    if(EXISTS "${_qt_root}/plugins/platforms")
      install(DIRECTORY "${_qt_root}/plugins/platforms" DESTINATION plugins)
    endif()
    # QML plugins reference Qt private/impl libraries not pulled in by the
    # executable's link dependencies; bundle them explicitly.
    foreach(_qt_extra_lib Qt6QuickControls2Impl Qt6QuickControls2 Qt6QuickTemplates2 Qt6QuickDialogs2 Qt6QuickDialogs2QuickImpl Qt6QuickDialogs2Utils Qt6QuickLayouts Qt6QuickWidgets Qt6QmlMeta Qt6QmlModels Qt6QmlWorkerScript Qt6QmlLocalStorage Qt6OpenGL Qt6Network Qt6Sql)
      file(GLOB _libfiles "${_qt_root}/lib/lib${_qt_extra_lib}.so.*")
      foreach(_lf ${_libfiles})
        get_filename_component(_n "${_lf}" NAME)
        if(NOT _n STREQUAL "lib${_qt_extra_lib}.so")
          install(FILES "${_lf}" DESTINATION lib)
        endif()
      endforeach()
    endforeach()
  endif()
  if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/securitor.desktop DESTINATION share/applications)
    install(FILES packaging/linux/securitor.svg DESTINATION share/icons/hicolor/scalable/apps)
  endif()
endif()

# Linux packaging (CPack). Generates TGZ and DEB on Debian-like systems.
set(CPACK_PACKAGE_NAME "securitor")
set(CPACK_PACKAGE_VENDOR "Securitor")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Universal Secure Document & Communication Environment")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "Securitor <securitor@example.invalid>")
set(CPACK_GENERATOR "TGZ")
if(EXISTS "/etc/debian_version")
  list(APPEND CPACK_GENERATOR "DEB")
  set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
  if(SECURITOR_BUNDLE_QT)
    # Bundled Qt/QML binaries are not system packages; shlibdeps would fail.
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6, libstdc++6, libsqlite3-0, libssl3, libgl1")
  else()
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
  endif()
endif()
include(CPack)
