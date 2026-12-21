idf_component_register(SRCS "main.cpp" "monitor.cpp" "configuration.cpp" "network.cpp"
    PRIV_REQUIRES esp_driver_gpio esp_driver_twai esp_eth esp_netif esp_event
        esp_http_server esp_timer nvs_flash esp_system esp_app_format lwip
    EMBED_TXTFILES "index.html")
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++17)
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${PROJECT_DIR}
    OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT revision)
    set(revision "uncommitted")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE GIT_REV="${revision}")
