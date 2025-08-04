/**
 * @file lwp3_motor.h
 * @brief Controlador para motores LEGO Technic usando protocolo LWP3
 * @author Manus AI
 * @date Enero 2025
 * 
 * Controlador completo para motores LEGO Technic compatibles con el protocolo
 * LWP3 (LEGO Wireless Protocol 3.0). Este controlador implementa las funciones
 * necesarias para comunicación bidireccional con motores LEGO SPIKE Prime y
 * MINDSTORMS Robot Inventor.
 * 
 * El protocolo LWP3 permite control avanzado de motores incluyendo:
 * - Control de velocidad variable
 * - Control de posición absoluta y relativa
 * - Lectura de estado del motor en tiempo real
 * - Configuración de parámetros de operación
 */

#ifndef LWP3_MOTOR_H
#define LWP3_MOTOR_H

#include "pico/stdlib.h"
#include "hardware/uart.h"
#include <stdint.h>
#include <stdbool.h>

// =============================================================================
// CONFIGURACIÓN DE HARDWARE
// =============================================================================

/**
 * @brief Puerto UART utilizado (Puerto A del Build HAT)
 */
#define LWP3_UART_PORT          uart0

/**
 * @brief Pin TX del UART (GP0 en Puerto A)
 */
#define LWP3_UART_TX_PIN        0

/**
 * @brief Pin RX del UART (GP1 en Puerto A)
 */
#define LWP3_UART_RX_PIN        1

/**
 * @brief Velocidad de baudios para handshake inicial
 */
#define LWP3_HANDSHAKE_BAUD     2400

/**
 * @brief Velocidad de baudios para operación normal
 */
#define LWP3_NORMAL_BAUD        115200

/**
 * @brief Tamaño máximo de un paquete LWP3
 */
#define LWP3_MAX_PACKET_SIZE    127

/**
 * @brief Timeout para operaciones UART (ms)
 */
#define LWP3_UART_TIMEOUT_MS    1000

// =============================================================================
// CONSTANTES DEL PROTOCOLO LWP3
// =============================================================================

/**
 * @brief Tipos de mensaje LWP3
 */
typedef enum {
    LWP3_MSG_HUB_PROPERTIES         = 0x01,
    LWP3_MSG_HUB_ACTIONS            = 0x02,
    LWP3_MSG_HUB_ALERTS             = 0x03,
    LWP3_MSG_HUB_ATTACHED_IO        = 0x04,
    LWP3_MSG_GENERIC_ERROR          = 0x05,
    LWP3_MSG_HW_NETWORK_COMMANDS    = 0x08,
    LWP3_MSG_FW_UPDATE_GO_INTO_BOOT = 0x10,
    LWP3_MSG_FW_UPDATE_LOCK_MEMORY  = 0x11,
    LWP3_MSG_FW_UPDATE_LOCK_STATUS  = 0x12,
    LWP3_MSG_FW_LOCK_STATUS         = 0x13,
    LWP3_MSG_PORT_INFORMATION       = 0x43,
    LWP3_MSG_PORT_MODE_INFORMATION  = 0x44,
    LWP3_MSG_PORT_VALUE             = 0x45,
    LWP3_MSG_PORT_VALUE_COMBINED    = 0x46,
    LWP3_MSG_PORT_INPUT_FORMAT      = 0x47,
    LWP3_MSG_PORT_INPUT_FORMAT_COMBINED = 0x48,
    LWP3_MSG_VIRTUAL_PORT_SETUP     = 0x61,
    LWP3_MSG_PORT_OUTPUT_COMMAND    = 0x81,
    LWP3_MSG_PORT_OUTPUT_COMMAND_FEEDBACK = 0x82
} lwp3_message_type_t;

/**
 * @brief Subcomandos para PORT_OUTPUT_COMMAND
 */
typedef enum {
    LWP3_SUBCMD_START_SPEED         = 0x07,
    LWP3_SUBCMD_START_SPEED_2       = 0x08,
    LWP3_SUBCMD_START_SPEED_FOR_TIME = 0x09,
    LWP3_SUBCMD_START_SPEED_FOR_TIME_2 = 0x0A,
    LWP3_SUBCMD_START_SPEED_FOR_DEGREES = 0x0B,
    LWP3_SUBCMD_START_SPEED_FOR_DEGREES_2 = 0x0C,
    LWP3_SUBCMD_GOTO_ABSOLUTE_POSITION = 0x0D,
    LWP3_SUBCMD_GOTO_ABSOLUTE_POSITION_2 = 0x0E,
    LWP3_SUBCMD_PRESET_ENCODER      = 0x14,
    LWP3_SUBCMD_WRITE_DIRECT_MODE_DATA = 0x51
} lwp3_subcmd_t;

/**
 * @brief Flags de startup y completion
 */
typedef enum {
    LWP3_STARTUP_BUFFER_IF_NECESSARY = 0x01,
    LWP3_STARTUP_IMMEDIATELY        = 0x02,
    LWP3_COMPLETION_NO_ACTION       = 0x00,
    LWP3_COMPLETION_COMMAND_FEEDBACK = 0x01
} lwp3_flags_t;

/**
 * @brief Tipos de dispositivos LEGO
 */
typedef enum {
    LWP3_DEVICE_MOTOR               = 0x0001,
    LWP3_DEVICE_SYSTEM_TRAIN_MOTOR  = 0x0002,
    LWP3_DEVICE_BUTTON              = 0x0005,
    LWP3_DEVICE_LED_LIGHT           = 0x0008,
    LWP3_DEVICE_VOLTAGE             = 0x0014,
    LWP3_DEVICE_CURRENT             = 0x0015,
    LWP3_DEVICE_PIEZO_TONE          = 0x0016,
    LWP3_DEVICE_RGB_LIGHT           = 0x0017,
    LWP3_DEVICE_EXTERNAL_TILT       = 0x0022,
    LWP3_DEVICE_MOTION_SENSOR       = 0x0023,
    LWP3_DEVICE_VISION_SENSOR       = 0x0025,
    LWP3_DEVICE_EXTERNAL_MOTOR      = 0x0026,
    LWP3_DEVICE_INTERNAL_MOTOR      = 0x0027,
    LWP3_DEVICE_INTERNAL_TILT       = 0x0028
} lwp3_device_type_t;

// =============================================================================
// ESTRUCTURAS DE DATOS
// =============================================================================

/**
 * @brief Estructura de un paquete LWP3
 */
typedef struct {
    uint8_t length;                     ///< Longitud del mensaje (incluyendo checksum)
    uint8_t hub_id;                     ///< ID del hub (normalmente 0)
    lwp3_message_type_t message_type;   ///< Tipo de mensaje
    uint8_t payload[LWP3_MAX_PACKET_SIZE - 4]; ///< Datos del mensaje
    uint8_t checksum;                   ///< Checksum del paquete
} lwp3_packet_t;

/**
 * @brief Información de un puerto
 */
typedef struct {
    uint8_t port_id;                    ///< ID del puerto (0-3 para puertos A-D)
    lwp3_device_type_t device_type;     ///< Tipo de dispositivo conectado
    bool is_attached;                   ///< Indica si hay un dispositivo conectado
    uint8_t hw_revision[4];             ///< Revisión de hardware
    uint8_t sw_revision[4];             ///< Revisión de software
} lwp3_port_info_t;

/**
 * @brief Estado de un motor
 */
typedef struct {
    int32_t position;                   ///< Posición actual del encoder
    int16_t speed;                      ///< Velocidad actual
    int16_t power;                      ///< Potencia actual
    bool is_running;                    ///< Indica si el motor está en movimiento
    bool is_stalled;                    ///< Indica si el motor está bloqueado
} lwp3_motor_state_t;

/**
 * @brief Configuración del controlador
 */
typedef struct {
    uint32_t handshake_baud;            ///< Velocidad de baudios para handshake
    uint32_t normal_baud;               ///< Velocidad de baudios normal
    uint32_t timeout_ms;                ///< Timeout para operaciones
    bool enable_feedback;               ///< Habilitar retroalimentación de comandos
} lwp3_config_t;

// =============================================================================
// PROTOTIPOS DE FUNCIONES
// =============================================================================

/**
 * @brief Inicializa el controlador LWP3
 * 
 * Configura el UART, realiza el handshake inicial con el motor, y establece
 * la comunicación a velocidad normal.
 * 
 * @return true si la inicialización fue exitosa, false en caso contrario
 */
bool lwp3_motor_init(void);

/**
 * @brief Inicializa el controlador con configuración personalizada
 * 
 * @param config Puntero a la estructura de configuración
 * @return true si la inicialización fue exitosa, false en caso contrario
 */
bool lwp3_motor_init_with_config(const lwp3_config_t *config);

/**
 * @brief Realiza el handshake inicial con el motor
 * 
 * Establece la comunicación inicial a baja velocidad y negocia la velocidad
 * de operación normal.
 * 
 * @return true si el handshake fue exitoso, false en caso contrario
 */
bool lwp3_motor_handshake(void);

/**
 * @brief Detecta dispositivos conectados en todos los puertos
 * 
 * @param port_info Array para almacenar información de puertos (4 elementos)
 * @return Número de dispositivos detectados
 */
uint8_t lwp3_motor_detect_devices(lwp3_port_info_t port_info[4]);

/**
 * @brief Establece la velocidad de un motor
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param speed Velocidad (-100 a +100, donde 0 es parada)
 * @param max_power Potencia máxima (0-100%)
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_set_speed(uint8_t port_id, int8_t speed, uint8_t max_power);

/**
 * @brief Mueve un motor por un tiempo específico
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param speed Velocidad (-100 a +100)
 * @param time_ms Tiempo en milisegundos
 * @param max_power Potencia máxima (0-100%)
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_run_for_time(uint8_t port_id, int8_t speed, uint16_t time_ms, uint8_t max_power);

/**
 * @brief Mueve un motor por un número específico de grados
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param speed Velocidad (-100 a +100)
 * @param degrees Grados a rotar (puede ser negativo)
 * @param max_power Potencia máxima (0-100%)
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_run_for_degrees(uint8_t port_id, int8_t speed, int32_t degrees, uint8_t max_power);

/**
 * @brief Mueve un motor a una posición absoluta
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param position Posición objetivo en grados
 * @param speed Velocidad (0-100)
 * @param max_power Potencia máxima (0-100%)
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_goto_position(uint8_t port_id, int32_t position, uint8_t speed, uint8_t max_power);

/**
 * @brief Detiene un motor
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param brake true para frenar, false para dejar libre
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_stop(uint8_t port_id, bool brake);

/**
 * @brief Reinicia el encoder de un motor a cero
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @return true si el comando fue enviado exitosamente, false en caso contrario
 */
bool lwp3_motor_reset_encoder(uint8_t port_id);

/**
 * @brief Lee el estado actual de un motor
 * 
 * @param port_id ID del puerto (0-3 para puertos A-D)
 * @param state Puntero a la estructura donde almacenar el estado
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lwp3_motor_read_state(uint8_t port_id, lwp3_motor_state_t *state);

/**
 * @brief Envía un paquete LWP3
 * 
 * @param packet Puntero al paquete a enviar
 * @return true si el envío fue exitoso, false en caso contrario
 */
bool lwp3_send_packet(const lwp3_packet_t *packet);

/**
 * @brief Recibe un paquete LWP3
 * 
 * @param packet Puntero donde almacenar el paquete recibido
 * @param timeout_ms Timeout en milisegundos
 * @return true si se recibió un paquete válido, false en caso contrario
 */
bool lwp3_receive_packet(lwp3_packet_t *packet, uint32_t timeout_ms);

/**
 * @brief Calcula el checksum de un paquete LWP3
 * 
 * @param data Puntero a los datos del paquete (sin checksum)
 * @param length Longitud de los datos
 * @return Valor del checksum
 */
uint8_t lwp3_calculate_checksum(const uint8_t *data, size_t length);

/**
 * @brief Verifica si un paquete LWP3 es válido
 * 
 * @param packet Puntero al paquete a verificar
 * @return true si el paquete es válido, false en caso contrario
 */
bool lwp3_validate_packet(const lwp3_packet_t *packet);

// =============================================================================
// FUNCIONES DE UTILIDAD
// =============================================================================

/**
 * @brief Convierte un ID de puerto de letra a número
 * 
 * @param port_letter Letra del puerto ('A', 'B', 'C', 'D')
 * @return ID numérico del puerto (0-3) o 0xFF si es inválido
 */
uint8_t lwp3_port_letter_to_id(char port_letter);

/**
 * @brief Convierte un ID de puerto de número a letra
 * 
 * @param port_id ID numérico del puerto (0-3)
 * @return Letra del puerto ('A', 'B', 'C', 'D') o '?' si es inválido
 */
char lwp3_port_id_to_letter(uint8_t port_id);

/**
 * @brief Obtiene el nombre de un tipo de dispositivo
 * 
 * @param device_type Tipo de dispositivo
 * @return Puntero a string con el nombre del dispositivo
 */
const char* lwp3_get_device_name(lwp3_device_type_t device_type);

/**
 * @brief Imprime información de un paquete LWP3 (para depuración)
 * 
 * @param packet Puntero al paquete a imprimir
 */
void lwp3_print_packet(const lwp3_packet_t *packet);

/**
 * @brief Imprime el estado de un motor (para depuración)
 * 
 * @param port_id ID del puerto
 * @param state Puntero al estado del motor
 */
void lwp3_print_motor_state(uint8_t port_id, const lwp3_motor_state_t *state);

#endif // LWP3_MOTOR_H

