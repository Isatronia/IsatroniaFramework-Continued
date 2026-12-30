_isatronia_add_gtest_executable(IsatroniaMemoryIntegrationTests IsatroniaTestLogicSupport
    SOURCES Integration/LifetimeTests.cpp Integration/ConcurrencyTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaMemoryIntegrationTests MODULE Memory LEVEL Integration TIMEOUT 30
    ATTRIBUTES "requires_window=false" "requires_gpu=false"
               "requires_filesystem=false" "requires_real_assets=false"
)
