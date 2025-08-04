/**
 * @file main.c
 * @brief Firmware principal para Raspberry Pi Build HAT con arquitectura dual-core
 * @author Manus AI
 * @date Enero 2025
 * 
 * Firmware personalizado para el Raspberry Pi Build HAT que implementa una
 * arquitectura dual-core optimizada para separar las responsabilidades entre
 * lógica de aplicación de alto nivel y operaciones de tiempo real.
 * 
 * ARQUITECTURA DUAL-CORE:
 * - Core 0: Lógica principal, comunicación con host, procesamiento de alto nivel
 * - Core 1: Operaciones de tiempo real, manejo de sensores e interrupciones
 * 
 * COMUNICACIÓN INTER-CORE:
 * - FIFOs del RP2040 para intercambio de datos de baja latencia
 * - Estructuras de datos compartidas para coordinación de estado
 * - Sincronización mediante semáforos y mutexes
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// SDK del Pico
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/mutex.h"
#include "pico/sem.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "hardware/i2c.h"
#include "hardware/irq.h"

// Drivers personalizados
#include "lsm6ds3.h"
#include "lwp3_motor.h"

// =============================================================================
// CONFIGURACIÓN GLOBAL
// =============================================================================

/**
 * @brief Versión del firmware
 */
#define FIRMWARE_VERSION_MAJOR  1
#define FIRMWARE_VERSION_MINOR  0
#define FIRMWARE_VERSION_PATCH  0

/**
 * @brief Configuración de timing
 */
#define MAIN_LOOP_INTERVAL_MS       100     // Intervalo del bucle principal (Core 0)
#define SENSOR_READ_INTERVAL_MS     10      // Intervalo de lectura de sensores (Core 1)
#define MOTOR_UPDATE_INTERVAL_MS    50      // Intervalo de actualización de motores
#define HEARTBEAT_INTERVAL_MS       1000    // Intervalo de heartbeat

/**
 * @brief Configuración de comunicación
 */
#define HOST_UART_BAUD              115200  // Velocidad para comunicación con host
#define HOST_UART_PORT              uart0   // Puerto UART para host (si es diferente)

/**
 * @brief Configuración de buffers
 */
#define SENSOR_DATA_BUFFER_SIZE     32      // Tamaño del buffer de datos de sensores
#define COMMAND_BUFFER_SIZE         64      // Tamaño del buffer de comandos
#define LOG_BUFFER_SIZE             256     // Tamaño del buffer de logging

// =============================================================================
// ESTRUCTURAS DE DATOS COMPARTIDAS
// =============================================================================

/**
 * @brief Datos del sensor IMU para comunicación inter-core
 */
typedef struct {
    lsm6ds3_accel_data_t accel_raw;     ///< Datos raw del acelerómetro
    lsm6ds3_gyro_data_t gyro_raw;       ///< Datos raw del giroscopio
    lsm6ds3_temp_data_t temp_data;      ///< Datos de temperatura
    float accel_g[3];                   ///< Aceleración en g [x, y, z]
    float gyro_dps[3];                  ///< Velocidad angular en dps [x, y, z]
    uint32_t timestamp_us;              ///< Timestamp de la lectura
    bool data_valid;                    ///< Indica si los datos son válidos
} sensor_data_t;

/**
 * @brief Comando de motor para comunicación inter-core
 */
typedef struct {
    uint8_t port_id;                    ///< Puerto del motor (0-3)
    uint8_t command_type;               ///< Tipo de comando
    int32_t param1;                     ///< Parámetro 1 (velocidad, posición, etc.)
    int32_t param2;                     ///< Parámetro 2 (tiempo, potencia, etc.)
    uint32_t timestamp_us;              ///< Timestamp del comando
    bool execute;                       ///< Flag para ejecutar el comando
} motor_command_t;

/**
 * @brief Tipos de comandos de motor
 */
typedef enum {
    MOTOR_CMD_STOP = 0,
    MOTOR_CMD_SET_SPEED,
    MOTOR_CMD_RUN_FOR_TIME,
    MOTOR_CMD_RUN_FOR_DEGREES,
    MOTOR_CMD_GOTO_POSITION,
    MOTOR_CMD_RESET_ENCODER
} motor_command_type_t;

/**
 * @brief Estado del sistema para comunicación inter-core
 */
typedef struct {
    bool core1_running;                 ///< Indica si Core 1 está funcionando
    bool sensors_initialized;           ///< Indica si los sensores están inicializados
    bool motors_initialized;            ///< Indica si los motores están inicializados
    uint32_t sensor_read_count;         ///< Contador de lecturas de sensores
    uint32_t motor_command_count;       ///< Contador de comandos de motor
    uint32_t error_count;               ///< Contador de errores
    uint32_t last_heartbeat_us;         ///< Último heartbeat
} system_status_t;

// =============================================================================
// VARIABLES GLOBALES
// =============================================================================

/**
 * @brief Datos del sensor compartidos entre cores
 */
static volatile sensor_data_t shared_sensor_data;

/**
 * @brief Comando de motor compartido entre cores
 */
static volatile motor_command_t shared_motor_command;

/**
 * @brief Estado del sistema compartido entre cores
 */
static volatile system_status_t shared_system_status;

/**
 * @brief Mutex para proteger datos compartidos
 */
static mutex_t sensor_data_mutex;
static mutex_t motor_command_mutex;
static mutex_t system_status_mutex;

/**
 * @brief Semáforos para sincronización
 */
static semaphore_t sensor_data_ready_sem;
static semaphore_t motor_command_ready_sem;

/**
 * @brief Buffers para comunicación
 */
static char log_buffer[LOG_BUFFER_SIZE];
static char command_buffer[COMMAND_BUFFER_SIZE];

/**
 * @brief Flags de control
 */
static volatile bool system_running = true;
static volatile bool debug_mode = true;

// =============================================================================
// FUNCIONES DE UTILIDAD
// =============================================================================

/**
 * @brief Función de logging thread-safe
 * 
 * @param format String de formato printf
 * @param ... Argumentos variables
 */
static void safe_printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    
    // Usar mutex implícito de printf o implementar uno propio si es necesario
    vprintf(format, args);
    
    va_end(args);
}

/**
 * @brief Obtiene timestamp en microsegundos
 * 
 * @return Timestamp actual en microsegundos
 */
static uint32_t get_timestamp_us(void) {
    return to_us_since_boot(get_absolute_time());
}

/**
 * @brief Callback de interrupción del sensor IMU
 * 
 * @param gpio Pin GPIO que generó la interrupción
 * @param events Eventos de la interrupción
 */
static void sensor_interrupt_callback(uint gpio, uint32_t events) {
    // Señalar al Core 1 que hay nuevos datos disponibles
    // Esta función debe ser muy rápida
    if (gpio == LSM6DS3_INT1_PIN && (events & GPIO_IRQ_EDGE_RISE)) {
        // Enviar señal al Core 1 a través del FIFO
        multicore_fifo_push_blocking(0x12345678); // Código de sensor ready
    }
}

/**
 * @brief Inicializa las estructuras de sincronización
 */
static void init_synchronization(void) {
    // Inicializar mutexes
    mutex_init(&sensor_data_mutex);
    mutex_init(&motor_command_mutex);
    mutex_init(&system_status_mutex);
    
    // Inicializar semáforos
    sem_init(&sensor_data_ready_sem, 0, 1);
    sem_init(&motor_command_ready_sem, 0, 1);
    
    // Limpiar datos compartidos
    memset((void*)&shared_sensor_data, 0, sizeof(sensor_data_t));
    memset((void*)&shared_motor_command, 0, sizeof(motor_command_t));
    memset((void*)&shared_system_status, 0, sizeof(system_status_t));
    
    safe_printf("Sincronización inter-core inicializada\n");
}

/**
 * @brief Actualiza los datos del sensor de forma thread-safe
 * 
 * @param new_data Nuevos datos del sensor
 */
static void update_sensor_data(const sensor_data_t *new_data) {
    if (new_data == NULL) return;
    
    mutex_enter_blocking(&sensor_data_mutex);
    memcpy((void*)&shared_sensor_data, new_data, sizeof(sensor_data_t));
    mutex_exit(&sensor_data_mutex);
    
    // Señalar que hay nuevos datos disponibles
    sem_release(&sensor_data_ready_sem);
}

/**
 * @brief Obtiene los datos del sensor de forma thread-safe
 * 
 * @param data Buffer donde copiar los datos
 * @return true si se obtuvieron datos válidos
 */
static bool get_sensor_data(sensor_data_t *data) {
    if (data == NULL) return false;
    
    mutex_enter_blocking(&sensor_data_mutex);
    memcpy(data, (void*)&shared_sensor_data, sizeof(sensor_data_t));
    bool valid = shared_sensor_data.data_valid;
    mutex_exit(&sensor_data_mutex);
    
    return valid;
}

/**
 * @brief Envía un comando de motor de forma thread-safe
 * 
 * @param command Comando a enviar
 */
static void send_motor_command(const motor_command_t *command) {
    if (command == NULL) return;
    
    mutex_enter_blocking(&motor_command_mutex);
    memcpy((void*)&shared_motor_command, command, sizeof(motor_command_t));
    shared_motor_command.execute = true;
    mutex_exit(&motor_command_mutex);
    
    // Señalar que hay un nuevo comando
    sem_release(&motor_command_ready_sem);
}

/**
 * @brief Obtiene y limpia un comando de motor de forma thread-safe
 * 
 * @param command Buffer donde copiar el comando
 * @return true si hay un comando pendiente
 */
static bool get_motor_command(motor_command_t *command) {
    if (command == NULL) return false;
    
    mutex_enter_blocking(&motor_command_mutex);
    bool has_command = shared_motor_command.execute;
    if (has_command) {
        memcpy(command, (void*)&shared_motor_command, sizeof(motor_command_t));
        shared_motor_command.execute = false;
    }
    mutex_exit(&motor_command_mutex);
    
    return has_command;
}

// =============================================================================
// FUNCIONES DEL CORE 1 (TIEMPO REAL)
// =============================================================================

/**
 * @brief Procesa los datos del sensor IMU
 * 
 * Lee los datos del sensor, los convierte a unidades físicas, y los
 * almacena en la estructura compartida.
 */
static void core1_process_sensor_data(void) {
    sensor_data_t sensor_data;
    
    // Leer datos raw del sensor
    bool accel_ok = lsm6ds3_read_accel(&sensor_data.accel_raw);
    bool gyro_ok = lsm6ds3_read_gyro(&sensor_data.gyro_raw);
    bool temp_ok = lsm6ds3_read_temperature(&sensor_data.temp_data);
    
    if (accel_ok && gyro_ok) {
        // Convertir a unidades físicas
        lsm6ds3_accel_raw_to_g(&sensor_data.accel_raw, LSM6DS3_XL_FS_4G, sensor_data.accel_g);
        lsm6ds3_gyro_raw_to_dps(&sensor_data.gyro_raw, LSM6DS3_G_FS_2000_DPS, sensor_data.gyro_dps);
        
        // Agregar timestamp
        sensor_data.timestamp_us = get_timestamp_us();
        sensor_data.data_valid = true;
        
        // Actualizar datos compartidos
        update_sensor_data(&sensor_data);
        
        // Incrementar contador
        mutex_enter_blocking(&system_status_mutex);
        shared_system_status.sensor_read_count++;
        mutex_exit(&system_status_mutex);
        
        if (debug_mode && (shared_system_status.sensor_read_count % 100 == 0)) {
            safe_printf("Core1: Sensor data - Accel: [%.2f, %.2f, %.2f]g, Gyro: [%.1f, %.1f, %.1f]dps\n",
                       sensor_data.accel_g[0], sensor_data.accel_g[1], sensor_data.accel_g[2],
                       sensor_data.gyro_dps[0], sensor_data.gyro_dps[1], sensor_data.gyro_dps[2]);
        }
    } else {
        mutex_enter_blocking(&system_status_mutex);
        shared_system_status.error_count++;
        mutex_exit(&system_status_mutex);
        
        if (debug_mode) {
            safe_printf("Core1: Error leyendo sensor IMU\n");
        }
    }
}

/**
 * @brief Procesa comandos de motor
 * 
 * Verifica si hay comandos pendientes y los ejecuta.
 */
static void core1_process_motor_commands(void) {
    motor_command_t command;
    
    if (get_motor_command(&command)) {
        bool success = false;
        
        switch (command.command_type) {
            case MOTOR_CMD_STOP:
                success = lwp3_motor_stop(command.port_id, (bool)command.param1);
                break;
                
            case MOTOR_CMD_SET_SPEED:
                success = lwp3_motor_set_speed(command.port_id, 
                                             (int8_t)command.param1, 
                                             (uint8_t)command.param2);
                break;
                
            case MOTOR_CMD_RUN_FOR_TIME:
                success = lwp3_motor_run_for_time(command.port_id,
                                                 (int8_t)command.param1,
                                                 (uint16_t)command.param2,
                                                 100); // Potencia máxima por defecto
                break;
                
            case MOTOR_CMD_RUN_FOR_DEGREES:
                success = lwp3_motor_run_for_degrees(command.port_id,
                                                    (int8_t)command.param1,
                                                    command.param2,
                                                    100); // Potencia máxima por defecto
                break;
                
            case MOTOR_CMD_GOTO_POSITION:
                success = lwp3_motor_goto_position(command.port_id,
                                                  command.param1,
                                                  (uint8_t)command.param2,
                                                  100); // Potencia máxima por defecto
                break;
                
            case MOTOR_CMD_RESET_ENCODER:
                success = lwp3_motor_reset_encoder(command.port_id);
                break;
                
            default:
                safe_printf("Core1: Comando de motor desconocido: %u\n", command.command_type);
                break;
        }
        
        if (success) {
            mutex_enter_blocking(&system_status_mutex);
            shared_system_status.motor_command_count++;
            mutex_exit(&system_status_mutex);
            
            if (debug_mode) {
                safe_printf("Core1: Comando de motor ejecutado - Puerto %c, Tipo %u\n", 
                           'A' + command.port_id, command.command_type);
            }
        } else {
            mutex_enter_blocking(&system_status_mutex);
            shared_system_status.error_count++;
            mutex_exit(&system_status_mutex);
            
            safe_printf("Core1: Error ejecutando comando de motor\n");
        }
    }
}

/**
 * @brief Función principal del Core 1 (tiempo real)
 * 
 * Maneja todas las operaciones de tiempo real incluyendo:
 * - Lectura de sensores basada en interrupciones
 * - Ejecución de comandos de motor
 * - Comunicación de baja latencia
 */
static void core1_main(void) {
    safe_printf("Core 1 iniciado - Operaciones de tiempo real\n");
    
    // Marcar Core 1 como activo
    mutex_enter_blocking(&system_status_mutex);
    shared_system_status.core1_running = true;
    mutex_exit(&system_status_mutex);
    
    // Variables de timing
    absolute_time_t last_sensor_read = get_absolute_time();
    absolute_time_t last_motor_update = get_absolute_time();
    
    // Bucle principal del Core 1
    while (system_running) {
        absolute_time_t current_time = get_absolute_time();
        
        // Verificar si hay señal de interrupción del sensor
        if (multicore_fifo_rvalid()) {
            uint32_t signal = multicore_fifo_pop_blocking();
            if (signal == 0x12345678) {
                // Procesar datos del sensor inmediatamente
                core1_process_sensor_data();
                last_sensor_read = current_time;
            }
        }
        
        // Lectura periódica del sensor (backup si las interrupciones fallan)
        if (absolute_time_diff_us(last_sensor_read, current_time) >= (SENSOR_READ_INTERVAL_MS * 1000)) {
            core1_process_sensor_data();
            last_sensor_read = current_time;
        }
        
        // Procesamiento de comandos de motor
        if (absolute_time_diff_us(last_motor_update, current_time) >= (MOTOR_UPDATE_INTERVAL_MS * 1000)) {
            core1_process_motor_commands();
            last_motor_update = current_time;
        }
        
        // Pequeña pausa para no saturar el CPU
        sleep_us(100);
    }
    
    // Marcar Core 1 como inactivo
    mutex_enter_blocking(&system_status_mutex);
    shared_system_status.core1_running = false;
    mutex_exit(&system_status_mutex);
    
    safe_printf("Core 1 terminado\n");
}

// =============================================================================
// FUNCIONES DEL CORE 0 (LÓGICA PRINCIPAL)
// =============================================================================

/**
 * @brief Inicializa todos los subsistemas
 * 
 * @return true si la inicialización fue exitosa
 */
static bool initialize_system(void) {
    safe_printf("Inicializando firmware Build HAT v%d.%d.%d\n", 
               FIRMWARE_VERSION_MAJOR, FIRMWARE_VERSION_MINOR, FIRMWARE_VERSION_PATCH);
    
    // Inicializar sincronización inter-core
    init_synchronization();
    
    // Inicializar sensor IMU
    safe_printf("Inicializando sensor LSM6DS3...\n");
    if (!lsm6ds3_init()) {
        safe_printf("ERROR: No se pudo inicializar el sensor LSM6DS3\n");
        return false;
    }
    
    // Configurar interrupciones del sensor
    if (!lsm6ds3_setup_interrupts(LSM6DS3_INT1_PIN, sensor_interrupt_callback)) {
        safe_printf("ERROR: No se pudieron configurar las interrupciones del sensor\n");
        return false;
    }
    
    mutex_enter_blocking(&system_status_mutex);
    shared_system_status.sensors_initialized = true;
    mutex_exit(&system_status_mutex);
    
    safe_printf("Sensor LSM6DS3 inicializado correctamente\n");
    
    // Inicializar controlador de motores
    safe_printf("Inicializando controlador LWP3...\n");
    if (!lwp3_motor_init()) {
        safe_printf("ERROR: No se pudo inicializar el controlador LWP3\n");
        return false;
    }
    
    mutex_enter_blocking(&system_status_mutex);
    shared_system_status.motors_initialized = true;
    mutex_exit(&system_status_mutex);
    
    safe_printf("Controlador LWP3 inicializado correctamente\n");
    
    safe_printf("Sistema inicializado exitosamente\n");
    return true;
}

/**
 * @brief Procesa comandos del host
 * 
 * Lee comandos desde UART y los procesa.
 */
static void process_host_commands(void) {
    // Verificar si hay datos disponibles en UART
    if (uart_is_readable(HOST_UART_PORT)) {
        // Leer comando (implementación simplificada)
        char cmd = uart_getc(HOST_UART_PORT);
        
        switch (cmd) {
            case 'S': // Status
                {
                    sensor_data_t sensor_data;
                    if (get_sensor_data(&sensor_data)) {
                        printf("STATUS: Accel=[%.2f,%.2f,%.2f]g Gyro=[%.1f,%.1f,%.1f]dps Temp=%.1fC\n",
                               sensor_data.accel_g[0], sensor_data.accel_g[1], sensor_data.accel_g[2],
                               sensor_data.gyro_dps[0], sensor_data.gyro_dps[1], sensor_data.gyro_dps[2],
                               sensor_data.temp_data.celsius);
                    }
                }
                break;
                
            case 'M': // Motor test
                {
                    motor_command_t cmd;
                    cmd.port_id = 0; // Puerto A
                    cmd.command_type = MOTOR_CMD_SET_SPEED;
                    cmd.param1 = 50; // Velocidad 50%
                    cmd.param2 = 100; // Potencia máxima
                    cmd.timestamp_us = get_timestamp_us();
                    send_motor_command(&cmd);
                    printf("Motor test command sent\n");
                }
                break;
                
            case 'D': // Toggle debug
                debug_mode = !debug_mode;
                printf("Debug mode: %s\n", debug_mode ? "ON" : "OFF");
                break;
                
            case 'R': // Reset
                printf("System reset requested\n");
                system_running = false;
                break;
                
            default:
                printf("Unknown command: %c\n", cmd);
                break;
        }
    }
}

/**
 * @brief Envía heartbeat y estadísticas del sistema
 */
static void send_heartbeat(void) {
    static uint32_t heartbeat_counter = 0;
    
    mutex_enter_blocking(&system_status_mutex);
    system_status_t status = shared_system_status;
    shared_system_status.last_heartbeat_us = get_timestamp_us();
    mutex_exit(&system_status_mutex);
    
    heartbeat_counter++;
    
    if (debug_mode || (heartbeat_counter % 10 == 0)) {
        safe_printf("HEARTBEAT #%lu: Core1=%s Sensors=%lu Motors=%lu Errors=%lu\n",
                   heartbeat_counter,
                   status.core1_running ? "OK" : "STOP",
                   status.sensor_read_count,
                   status.motor_command_count,
                   status.error_count);
    }
}

/**
 * @brief Función principal del Core 0 (lógica principal)
 */
static void core0_main(void) {
    safe_printf("Core 0 - Lógica principal iniciada\n");
    
    // Variables de timing
    absolute_time_t last_heartbeat = get_absolute_time();
    absolute_time_t last_main_loop = get_absolute_time();
    
    // Bucle principal del Core 0
    while (system_running) {
        absolute_time_t current_time = get_absolute_time();
        
        // Procesar comandos del host
        process_host_commands();
        
        // Enviar heartbeat periódico
        if (absolute_time_diff_us(last_heartbeat, current_time) >= (HEARTBEAT_INTERVAL_MS * 1000)) {
            send_heartbeat();
            last_heartbeat = current_time;
        }
        
        // Bucle principal con intervalo controlado
        if (absolute_time_diff_us(last_main_loop, current_time) >= (MAIN_LOOP_INTERVAL_MS * 1000)) {
            // Aquí se puede agregar lógica adicional de aplicación
            
            last_main_loop = current_time;
        }
        
        // Pausa para no saturar el CPU
        sleep_ms(1);
    }
    
    safe_printf("Core 0 - Lógica principal terminada\n");
}

// =============================================================================
// FUNCIÓN PRINCIPAL
// =============================================================================

/**
 * @brief Función principal del firmware
 * 
 * Inicializa el sistema y lanza la ejecución dual-core.
 * 
 * @return Código de salida (normalmente no retorna)
 */
int main(void) {
    // Inicializar stdio para printf
    stdio_init_all();
    
    // Pausa inicial para estabilización
    sleep_ms(1000);
    
    safe_printf("\n");
    safe_printf("========================================\n");
    safe_printf("  Build HAT Custom Firmware v%d.%d.%d\n", 
               FIRMWARE_VERSION_MAJOR, FIRMWARE_VERSION_MINOR, FIRMWARE_VERSION_PATCH);
    safe_printf("  Dual-Core RP2040 Architecture\n");
    safe_printf("  Author: Manus AI\n");
    safe_printf("========================================\n");
    safe_printf("\n");
    
    // Inicializar sistema
    if (!initialize_system()) {
        safe_printf("FATAL: Error en inicialización del sistema\n");
        while (1) {
            sleep_ms(1000);
        }
    }
    
    // Lanzar Core 1 para operaciones de tiempo real
    safe_printf("Lanzando Core 1...\n");
    multicore_launch_core1(core1_main);
    
    // Esperar a que Core 1 esté listo
    sleep_ms(100);
    
    // Verificar que Core 1 esté funcionando
    mutex_enter_blocking(&system_status_mutex);
    bool core1_ok = shared_system_status.core1_running;
    mutex_exit(&system_status_mutex);
    
    if (!core1_ok) {
        safe_printf("ERROR: Core 1 no se inició correctamente\n");
        return -1;
    }
    
    safe_printf("Sistema dual-core iniciado exitosamente\n");
    safe_printf("Comandos disponibles: S(status), M(motor test), D(debug), R(reset)\n");
    safe_printf("\n");
    
    // Ejecutar lógica principal en Core 0
    core0_main();
    
    // Esperar a que Core 1 termine
    safe_printf("Esperando terminación de Core 1...\n");
    multicore_reset_core1();
    
    safe_printf("Firmware terminado\n");
    return 0;
}

