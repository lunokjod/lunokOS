# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/*.*)

# **El servidor HTTPS d'aquesta banda** (1.1.0, docs/47): `lib/hal_esp32` és una llibreria de PIO i la IDF no sap quins components
# demana, o sigui que `httpd_ssl_start` es quedava sense enllaçar. El que el fa entrar és el `main` del projecte, i només a la
# banda que encén el TLS de servidor: les altres set no el paguen ni el poden trobar a faltar (docs/47, docs/80).
if(CONFIG_ESP_TLS_SERVER)
  idf_component_register(SRCS ${app_sources} REQUIRES esp_https_server)
else()
  idf_component_register(SRCS ${app_sources})
endif()
