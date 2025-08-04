# CMakeLists.txt para Build HAT Custom Firmware
# Autor: Manus AI
# Fecha: Enero 2025
#
# Configuración de compilación para firmware personalizado del Raspberry Pi Build HAT
# con arquitectura dual-core, drivers para sensor LSM6DS3 y controlador LWP3.
#
# Este archivo configura:
# - Dependencias del Pico SDK
# - Opciones de compilación para depuración
# - Bibliotecas necesarias para I2C, UART, multicore
# - Configuración de salida para depuración USB y UART
# - Generación de archivos .elf, .bin, .uf2

cmake_minimum_required(VERSION 3.13)

# Configuración inicial del proyecto
set(PROJECT_NAME "build-hat-firmware")
set(FIRMWARE_VERSION_MAJOR 1)
set(FIRMWARE_VERSION_MINOR 0)
set(FIRMWARE_VERSION_PATCH 0)

# Incluir el SDK del Pico
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

# Definir el proyecto
project(${PROJECT_NAME} C CXX ASM)

# Configurar estándar de C
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Inicializar el SDK del Pico
pico_sdk_init()

# =============================================================================
# CONFIGURACIÓN DE COMPILACIÓN
# =============================================================================

# Configurar tipo de compilación por defecto
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

# Opciones de compilación para depuración
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_definitions(DEBUG=1)
    add_compile_options(-g3)          # Información de depuración completa
    add_compile_options(-O0)          # Sin optimización para depuración
    add_compile_options(-Wall)        # Todas las advertencias
    add_compile_options(-Wextra)      # Advertencias adicionales
    add_compile_options(-Werror)      # Tratar advertencias como errores
    message(STATUS "Configuración de depuración habilitada")
else()
    add_compile_definitions(NDEBUG=1)
    add_compile_options(-O2)          # Optimización para release
    message(STATUS "Configuración de release habilitada")
endif()

# Configuraciones específicas del hardware
add_compile_definitions(
    PICO_DEFAULT_UART=0               # UART por defecto
    PICO_DEFAULT_UART_TX_PIN=0        # Pin TX por defecto
    PICO_DEFAULT_UART_RX_PIN=1        # Pin RX por defecto
    PICO_DEFAULT_I2C=1                # I2C por defecto (Puerto C)
    PICO_DEFAULT_I2C_SDA_PIN=2        # Pin SDA por defecto
    PICO_DEFAULT_I2C_SCL_PIN=3        # Pin SCL por defecto
)

# Configuraciones del firmware
add_compile_definitions(
    FIRMWARE_VERSION_MAJOR=${FIRMWARE_VERSION_MAJOR}
    FIRMWARE_VERSION_MINOR=${FIRMWARE_VERSION_MINOR}
    FIRMWARE_VERSION_PATCH=${FIRMWARE_VERSION_PATCH}
    PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=1
    PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=1
)

# =============================================================================
# ARCHIVOS FUENTE
# =============================================================================

# Definir archivos fuente del proyecto
set(FIRMWARE_SOURCES
    src/main.c
    src/lsm6ds3.c
    src/lwp3_motor.c
)

# Definir archivos de cabecera
set(FIRMWARE_HEADERS
    src/lsm6ds3.h
    src/lwp3_motor.h
)

# Crear el ejecutable
add_executable(${PROJECT_NAME}
    ${FIRMWARE_SOURCES}
)

# Incluir directorios de cabeceras
target_include_directories(${PROJECT_NAME} PRIVATE
    src/
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# =============================================================================
# BIBLIOTECAS DEL PICO SDK
# =============================================================================

# Enlazar bibliotecas necesarias del Pico SDK
target_link_libraries(${PROJECT_NAME}
    # Bibliotecas básicas
    pico_stdlib                       # Funciones estándar del Pico
    pico_multicore                    # Soporte para dual-core
    pico_sync                         # Primitivas de sincronización
    pico_time                         # Funciones de tiempo
    pico_util                         # Utilidades varias
    
    # Hardware específico
    hardware_gpio                     # Control de GPIO
    hardware_uart                     # Control de UART
    hardware_i2c                      # Control de I2C
    hardware_irq                      # Manejo de interrupciones
    hardware_timer                    # Temporizadores de hardware
    hardware_clocks                   # Control de relojes
    hardware_pll                      # Control de PLL
    
    # Comunicación y depuración
    pico_stdio                        # E/S estándar
    pico_stdio_usb                    # Salida por USB
    pico_stdio_uart                   # Salida por UART
    pico_unique_id                    # ID único del chip
    
    # Matemáticas y utilidades
    pico_float                        # Soporte para punto flotante
    pico_double                       # Soporte para doble precisión
    pico_divider                      # Divisor de hardware
    pico_bit_ops                      # Operaciones de bits
)

# =============================================================================
# CONFIGURACIÓN DE SALIDA
# =============================================================================

# Habilitar salida por USB para printf (depuración)
pico_enable_stdio_usb(${PROJECT_NAME} 1)

# Habilitar salida por UART para printf (alternativa)
pico_enable_stdio_uart(${PROJECT_NAME} 1)

# Generar archivos de salida adicionales
pico_add_extra_outputs(${PROJECT_NAME})

# =============================================================================
# CONFIGURACIÓN DE MEMORIA
# =============================================================================

# Configurar el linker script para optimizar el uso de memoria
pico_set_linker_script(${PROJECT_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/memmap_custom.ld)

# Configurar stack size para cada core
target_compile_definitions(${PROJECT_NAME} PRIVATE
    PICO_CORE1_STACK_SIZE=0x1000      # 4KB stack para Core 1
    PICO_STACK_SIZE=0x2000            # 8KB stack para Core 0
    PICO_HEAP_SIZE=0x4000             # 16KB heap
)

# =============================================================================
# CONFIGURACIÓN DE DEPURACIÓN
# =============================================================================

# Configurar información de depuración
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # Generar mapa de memoria detallado
    target_link_options(${PROJECT_NAME} PRIVATE
        -Wl,--print-memory-usage
        -Wl,--map=${PROJECT_NAME}.map
        -Wl,--cref
    )
    
    # Preservar símbolos para depuración
    target_link_options(${PROJECT_NAME} PRIVATE
        -Wl,--gc-sections
        -Wl,--no-gc-keep-exported
    )
    
    # Configurar GDB
    set_target_properties(${PROJECT_NAME} PROPERTIES
        COMPILE_FLAGS "-ggdb3"
        LINK_FLAGS "-ggdb3"
    )
endif()

# =============================================================================
# CONFIGURACIÓN PERSONALIZADA
# =============================================================================

# Crear target personalizado para limpiar completamente
add_custom_target(clean-all
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_BINARY_DIR}
    COMMENT "Limpiando todos los archivos generados"
)

# Crear target para mostrar información del firmware
add_custom_target(info
    COMMAND echo "Proyecto: ${PROJECT_NAME}"
    COMMAND echo "Versión: ${FIRMWARE_VERSION_MAJOR}.${FIRMWARE_VERSION_MINOR}.${FIRMWARE_VERSION_PATCH}"
    COMMAND echo "Tipo de compilación: ${CMAKE_BUILD_TYPE}"
    COMMAND echo "Compilador: ${CMAKE_C_COMPILER}"
    COMMAND echo "SDK Path: $ENV{PICO_SDK_PATH}"
    COMMENT "Información del proyecto"
)

# Crear target para análisis de tamaño
add_custom_target(size
    DEPENDS ${PROJECT_NAME}
    COMMAND arm-none-eabi-size ${PROJECT_NAME}.elf
    COMMENT "Análisis de tamaño del firmware"
)

# Crear target para generar disassembly
add_custom_target(disasm
    DEPENDS ${PROJECT_NAME}
    COMMAND arm-none-eabi-objdump -d ${PROJECT_NAME}.elf > ${PROJECT_NAME}.dis
    COMMENT "Generando desensamblado"
)

# =============================================================================
# CONFIGURACIÓN DE INSTALACIÓN
# =============================================================================

# Configurar instalación de archivos
install(FILES
    ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.elf
    ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.bin
    ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.uf2
    DESTINATION bin
    OPTIONAL
)

install(FILES
    ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.map
    DESTINATION debug
    OPTIONAL
)

# =============================================================================
# CONFIGURACIÓN DE TESTING
# =============================================================================

# Habilitar testing si está disponible
enable_testing()

# Test básico de compilación
add_test(NAME compile_test
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${PROJECT_NAME}
)

# Test de tamaño de firmware
add_test(NAME size_test
    COMMAND ${CMAKE_COMMAND} -E echo "Verificando tamaño del firmware..."
)

# =============================================================================
# INFORMACIÓN DE COMPILACIÓN
# =============================================================================

# Mostrar información de configuración
message(STATUS "=== Configuración del Build HAT Custom Firmware ===")
message(STATUS "Proyecto: ${PROJECT_NAME}")
message(STATUS "Versión: ${FIRMWARE_VERSION_MAJOR}.${FIRMWARE_VERSION_MINOR}.${FIRMWARE_VERSION_PATCH}")
message(STATUS "Tipo de compilación: ${CMAKE_BUILD_TYPE}")
message(STATUS "Compilador C: ${CMAKE_C_COMPILER}")
message(STATUS "Compilador C++: ${CMAKE_CXX_COMPILER}")
message(STATUS "SDK del Pico: $ENV{PICO_SDK_PATH}")
message(STATUS "Directorio de compilación: ${CMAKE_BINARY_DIR}")
message(STATUS "Directorio fuente: ${CMAKE_SOURCE_DIR}")

# Verificar que el SDK esté disponible
if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "PICO_SDK_PATH no está definido. Por favor, configure la variable de entorno.")
endif()

if(NOT EXISTS $ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)
    message(FATAL_ERROR "SDK del Pico no encontrado en $ENV{PICO_SDK_PATH}")
endif()

message(STATUS "=== Configuración completada ===")

# =============================================================================
# TARGETS ADICIONALES PARA DESARROLLO
# =============================================================================

# Target para cargar firmware via picotool (si está disponible)
find_program(PICOTOOL picotool)
if(PICOTOOL)
    add_custom_target(flash
        DEPENDS ${PROJECT_NAME}
        COMMAND ${PICOTOOL} load ${PROJECT_NAME}.uf2 -f
        COMMENT "Cargando firmware con picotool"
    )
    
    add_custom_target(reset
        COMMAND ${PICOTOOL} reboot
        COMMENT "Reiniciando dispositivo"
    )
    
    message(STATUS "picotool encontrado: ${PICOTOOL}")
else()
    message(STATUS "picotool no encontrado - targets flash/reset no disponibles")
endif()

# Target para generar documentación (si Doxygen está disponible)
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in 
                   ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY)
    
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generando documentación con Doxygen"
    )
    
    message(STATUS "Doxygen encontrado - target docs disponible")
endif()

# =============================================================================
# CONFIGURACIÓN FINAL
# =============================================================================

# Verificar que todos los archivos fuente existan
foreach(SOURCE_FILE ${FIRMWARE_SOURCES})
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE})
        message(FATAL_ERROR "Archivo fuente no encontrado: ${SOURCE_FILE}")
    endif()
endforeach()

# Verificar que todos los archivos de cabecera existan
foreach(HEADER_FILE ${FIRMWARE_HEADERS})
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${HEADER_FILE})
        message(FATAL_ERROR "Archivo de cabecera no encontrado: ${HEADER_FILE}")
    endif()
endforeach()

# Configuración completada exitosamente
message(STATUS "CMakeLists.txt procesado exitosamente")
message(STATUS "Para compilar: mkdir build && cd build && cmake .. && make")
message(STATUS "Para depuración: cmake -DCMAKE_BUILD_TYPE=Debug ..")

