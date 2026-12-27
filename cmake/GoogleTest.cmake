include(FetchContent)

set(ISATRONIA_GTEST_VERSION "1.16.0")
set(ISATRONIA_GTEST_URL "https://github.com/google/googletest/releases/download/v${ISATRONIA_GTEST_VERSION}/googletest-${ISATRONIA_GTEST_VERSION}.tar.gz")
set(ISATRONIA_GTEST_SHA256 "78c676fc63881529bf97bf9d45948d905a66833fbfa5318ea2cd7478cb98f399")

set(BUILD_GMOCK OFF CACHE BOOL "Disable GMock for IsatroniaFrame tests" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "Disable GoogleTest installation" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "Use shared MSVC CRT for GoogleTest" FORCE)

FetchContent_Declare(
    googletest
    URL "${ISATRONIA_GTEST_URL}"
    URL_HASH "SHA256=${ISATRONIA_GTEST_SHA256}"
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googletest)
include(GoogleTest)
