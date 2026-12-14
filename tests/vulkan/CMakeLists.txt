add_executable(cyncc-tests-vulkan
    main.cpp
    test_parity_vk.cpp
    test_caustic_validation_vk.cpp
)
target_link_libraries(cyncc-tests-vulkan PRIVATE
    cyncc::vk
    cynnl::vk_headless
    doctest::doctest
)
target_compile_definitions(cyncc-tests-vulkan PRIVATE
    CYNCC_SPIRV_DIR="${CYNCC_SPIRV_OUTPUT_DIR}"
)
cyncc_configure_target(cyncc-tests-vulkan)
add_test(NAME cyncc-tests-vulkan COMMAND cyncc-tests-vulkan)
