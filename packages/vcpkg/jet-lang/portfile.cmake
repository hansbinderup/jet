# vcpkg port for the Jet C++ runtime. It installs the jet-cpp-<version>.tar.gz
# release asset, the same CMake package FetchContent uses.
#
# generator/package.py fills in the SHA512 of that release's tarball and ships
# the finished port as the jet-vcpkg-port-<version>.tar.gz release asset.
vcpkg_download_distfile(ARCHIVE
    URLS "https://github.com/hansbinderup/jet/releases/download/v${VERSION}/jet-cpp-${VERSION}.tar.gz"
    FILENAME "jet-cpp-${VERSION}.tar.gz"
    SHA512 @JET_CPP_SHA512@
)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")

# Header-only: one configuration is enough.
set(VCPKG_BUILD_TYPE release)
vcpkg_cmake_configure(SOURCE_PATH "${SOURCE_PATH}" OPTIONS -DJET_INSTALL=ON)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME jet CONFIG_PATH share/cmake/jet)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/lib")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
