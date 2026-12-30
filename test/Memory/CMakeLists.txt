_isatronia_add_gtest_executable(IsatroniaMemoryUnitTests IsatroniaTestLogicSupport
    SOURCES Unit/SlotTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaMemoryUnitTests MODULE Memory LEVEL Unit TIMEOUT 30
    ATTRIBUTES "requires_window=false" "requires_gpu=false"
               "requires_filesystem=false" "requires_real_assets=false"
)

foreach(fragment IN ITEMS Storage Lifetime Factory)
    include("${CMAKE_CURRENT_SOURCE_DIR}/${fragment}.cmake" OPTIONAL)
endforeach()
