/**
 * @file lwp3_motor.c
 * @brief Implementación del controlador para motores LEGO Technic usando protocolo LWP3
 * @author Manus AI
 * @date Enero 2025
 * 
 * Implementación completa del controlador para motores LEGO Technic que utiliza
 * el protocolo LWP3 (LEGO Wireless Protocol 3.0). Este controlador proporciona
 * funcionalidades completas para comunicación bidireccional con motores LEGO
 * SPIKE Prime y MINDSTORMS Robot Inventor.
 * 
 * El protocolo LWP3 es un protocolo binario que utiliza comunicación serie
 * para enviar comandos y recibir retroalimentación de los motores. Cada mensaje
 * incluye un checksum para verificar la integridad de los datos.
 */

#include "lwp3_motor.h"
#include "pico/printf.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include <string.h>

// =============================================================================
// VARIABLES GLOBALES PRIVADAS
// =============================================================================

/**
 * @brief Configuración actual del controlador
 */
static lwp3_config_t current_config = {
    .handshake_baud = LWP3_HANDSHAKE_BAUD,
    .normal_baud = LWP3_NORMAL_BAUD,
    .timeout_ms = LWP3_UART_TIMEOUT_MS,
    .enable_feedback = true
};

/**
 * @brief Flag para indicar si el controlador está inicializado
 */
static bool controller_initialized = false;

/**
 * @brief Información de puertos detectados
 */
static lwp3_port_info_t detected_ports[4];

/**
 * @brief Número de dispositivos detectados
 */
static uint8_t num_detected_devices = 0;

// =============================================================================
// FUNCIONES PRIVADAS
// =============================================================================

/**
 * @brief Inicializa el UART para comunicación con motores
 * 
 * @param baud_rate Velocidad de baudios a configurar
 * @return true si la inicialización fue exitosa, false en caso contrario
 */
static bool lwp3_init_uart(uint32_t baud_rate) {
    // Inicializar UART con la velocidad especificada
    uint actual_baud = uart_init(LWP3_UART_PORT, baud_rate);
    
    if (actual_baud == 0) {
        printf("ERROR: No se pudo inicializar UART para LWP3\n");
        return false;
    }
    
    // Configurar los pines GPIO para función UART
    gpio_set_function(LWP3_UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(LWP3_UART_RX_PIN, GPIO_FUNC_UART);
    
    // Configurar formato: 8 bits de datos, 1 bit de parada, sin paridad
    uart_set_format(LWP3_UART_PORT, 8, 1, UART_PARITY_NONE);
    
    // Habilitar FIFO
    uart_set_fifo_enabled(LWP3_UART_PORT, true);
    
    printf("UART LWP3 inicializado: velocidad real = %u baud\n", actual_baud);
    return true;
}

/**
 * @brief Cambia la velocidad del UART
 * 
 * @param new_baud_rate Nueva velocidad de baudios
 * @return true si el cambio fue exitoso, false en caso contrario
 */
static bool lwp3_change_uart_speed(uint32_t new_baud_rate) {
    uart_deinit(LWP3_UART_PORT);
    return lwp3_init_uart(new_baud_rate);
}

/**
 * @brief Envía datos raw por UART con timeout
 * 
 * @param data Puntero a los datos a enviar
 * @param length Número de bytes a enviar
 * @return true si el envío fue exitoso, false en caso contrario
 */
static bool lwp3_uart_send_raw(const uint8_t *data, size_t length) {
    if (data == NULL || length == 0) {
        return false;
    }
    
    absolute_time_t timeout = make_timeout_time_ms(current_config.timeout_ms);
    
    for (size_t i = 0; i < length; i++) {
        while (!uart_is_writable(LWP3_UART_PORT)) {
            if (absolute_time_diff_us(get_absolute_time(), timeout) <= 0) {
                printf("ERROR: Timeout en envío UART\n");
                return false;
            }
            sleep_us(10);
        }
        uart_putc_raw(LWP3_UART_PORT, data[i]);
    }
    
    return true;
}

/**
 * @brief Recibe datos raw por UART con timeout
 * 
 * @param data Buffer donde almacenar los datos recibidos
 * @param length Número de bytes a recibir
 * @param timeout_ms Timeout en milisegundos
 * @return Número de bytes realmente recibidos
 */
static size_t lwp3_uart_receive_raw(uint8_t *data, size_t length, uint32_t timeout_ms) {
    if (data == NULL || length == 0) {
        return 0;
    }
    
    absolute_time_t timeout = make_timeout_time_ms(timeout_ms);
    size_t received = 0;
    
    while (received < length) {
        if (uart_is_readable(LWP3_UART_PORT)) {
            data[received] = uart_getc(LWP3_UART_PORT);
            received++;
        } else {
            if (absolute_time_diff_us(get_absolute_time(), timeout) <= 0) {
                break; // Timeout alcanzado
            }
            sleep_us(100);
        }
    }
    
    return received;
}

/**
 * @brief Construye un paquete LWP3 básico
 * 
 * @param packet Puntero al paquete a construir
 * @param message_type Tipo de mensaje
 * @param payload Datos del mensaje (puede ser NULL)
 * @param payload_length Longitud de los datos
 * @return true si el paquete fue construido exitosamente, false en caso contrario
 */
static bool lwp3_build_packet(lwp3_packet_t *packet, 
                             lwp3_message_type_t message_type,
                             const uint8_t *payload, 
                             size_t payload_length) {
    if (packet == NULL || payload_length > (LWP3_MAX_PACKET_SIZE - 4)) {
        return false;
    }
    
    // Limpiar el paquete
    memset(packet, 0, sizeof(lwp3_packet_t));
    
    // Configurar cabecera
    packet->length = 3 + payload_length + 1; // header + payload + checksum
    packet->hub_id = 0; // Siempre 0 para Build HAT
    packet->message_type = message_type;
    
    // Copiar payload si existe
    if (payload != NULL && payload_length > 0) {
        memcpy(packet->payload, payload, payload_length);
    }
    
    // Calcular checksum
    uint8_t temp_buffer[LWP3_MAX_PACKET_SIZE];
    temp_buffer[0] = packet->length;
    temp_buffer[1] = packet->hub_id;
    temp_buffer[2] = packet->message_type;
    if (payload_length > 0) {
        memcpy(&temp_buffer[3], packet->payload, payload_length);
    }
    
    packet->checksum = lwp3_calculate_checksum(temp_buffer, packet->length - 1);
    
    return true;
}

/**
 * @brief Serializa un paquete LWP3 para envío
 * 
 * @param packet Puntero al paquete a serializar
 * @param buffer Buffer donde almacenar los datos serializados
 * @param buffer_size Tamaño del buffer
 * @return Número de bytes serializados, 0 en caso de error
 */
static size_t lwp3_serialize_packet(const lwp3_packet_t *packet, 
                                   uint8_t *buffer, 
                                   size_t buffer_size) {
    if (packet == NULL || buffer == NULL || buffer_size < packet->length) {
        return 0;
    }
    
    size_t payload_length = packet->length - 4; // total - header - checksum
    
    buffer[0] = packet->length;
    buffer[1] = packet->hub_id;
    buffer[2] = packet->message_type;
    
    if (payload_length > 0) {
        memcpy(&buffer[3], packet->payload, payload_length);
    }
    
    buffer[packet->length - 1] = packet->checksum;
    
    return packet->length;
}

/**
 * @brief Deserializa datos recibidos en un paquete LWP3
 * 
 * @param buffer Buffer con los datos recibidos
 * @param buffer_length Longitud de los datos
 * @param packet Puntero donde almacenar el paquete deserializado
 * @return true si la deserialización fue exitosa, false en caso contrario
 */
static bool lwp3_deserialize_packet(const uint8_t *buffer, 
                                   size_t buffer_length,
                                   lwp3_packet_t *packet) {
    if (buffer == NULL || packet == NULL || buffer_length < 4) {
        return false;
    }
    
    // Limpiar el paquete
    memset(packet, 0, sizeof(lwp3_packet_t));
    
    // Extraer cabecera
    packet->length = buffer[0];
    packet->hub_id = buffer[1];
    packet->message_type = (lwp3_message_type_t)buffer[2];
    
    // Verificar longitud
    if (packet->length != buffer_length || packet->length > LWP3_MAX_PACKET_SIZE) {
        return false;
    }
    
    // Extraer payload
    size_t payload_length = packet->length - 4;
    if (payload_length > 0) {
        memcpy(packet->payload, &buffer[3], payload_length);
    }
    
    // Extraer checksum
    packet->checksum = buffer[packet->length - 1];
    
    return lwp3_validate_packet(packet);
}

// =============================================================================
// FUNCIONES PÚBLICAS - INICIALIZACIÓN
// =============================================================================

bool lwp3_motor_init(void) {
    printf("Inicializando controlador LWP3...\n");
    
    // Inicializar UART a velocidad de handshake
    if (!lwp3_init_uart(current_config.handshake_baud)) {
        return false;
    }
    
    // Realizar handshake
    if (!lwp3_motor_handshake()) {
        printf("ERROR: Fallo en handshake LWP3\n");
        return false;
    }
    
    // Cambiar a velocidad normal
    if (!lwp3_change_uart_speed(current_config.normal_baud)) {
        printf("ERROR: No se pudo cambiar a velocidad normal\n");
        return false;
    }
    
    // Detectar dispositivos conectados
    num_detected_devices = lwp3_motor_detect_devices(detected_ports);
    printf("Dispositivos LWP3 detectados: %u\n", num_detected_devices);
    
    controller_initialized = true;
    printf("Controlador LWP3 inicializado exitosamente\n");
    return true;
}

bool lwp3_motor_init_with_config(const lwp3_config_t *config) {
    if (config == NULL) {
        printf("ERROR: Configuración nula proporcionada\n");
        return false;
    }
    
    // Copiar la configuración proporcionada
    memcpy(&current_config, config, sizeof(lwp3_config_t));
    
    // Inicializar con la nueva configuración
    return lwp3_motor_init();
}

bool lwp3_motor_handshake(void) {
    printf("Realizando handshake LWP3...\n");
    
    // El handshake LWP3 típicamente involucra:
    // 1. Enviar un comando de identificación
    // 2. Esperar respuesta del hub
    // 3. Negociar velocidad de comunicación
    
    // Construir paquete de identificación
    lwp3_packet_t handshake_packet;
    uint8_t handshake_payload[] = {0x01}; // Solicitar propiedades del hub
    
    if (!lwp3_build_packet(&handshake_packet, LWP3_MSG_HUB_PROPERTIES, 
                          handshake_payload, sizeof(handshake_payload))) {
        printf("ERROR: No se pudo construir paquete de handshake\n");
        return false;
    }
    
    // Enviar paquete de handshake
    if (!lwp3_send_packet(&handshake_packet)) {
        printf("ERROR: No se pudo enviar paquete de handshake\n");
        return false;
    }
    
    // Esperar respuesta
    lwp3_packet_t response;
    if (!lwp3_receive_packet(&response, 2000)) { // 2 segundos de timeout
        printf("ADVERTENCIA: No se recibió respuesta de handshake (modo compatible)\n");
        return true; // Continuar en modo compatible
    }
    
    printf("Handshake LWP3 completado\n");
    return true;
}

uint8_t lwp3_motor_detect_devices(lwp3_port_info_t port_info[4]) {
    if (port_info == NULL) {
        return 0;
    }
    
    uint8_t detected_count = 0;
    
    // Limpiar información de puertos
    memset(port_info, 0, sizeof(lwp3_port_info_t) * 4);
    
    // Solicitar información de dispositivos conectados
    for (uint8_t port = 0; port < 4; port++) {
        lwp3_packet_t query_packet;
        uint8_t query_payload[] = {port}; // Consultar puerto específico
        
        if (lwp3_build_packet(&query_packet, LWP3_MSG_HUB_ATTACHED_IO, 
                             query_payload, sizeof(query_payload))) {
            
            if (lwp3_send_packet(&query_packet)) {
                lwp3_packet_t response;
                if (lwp3_receive_packet(&response, 500)) { // 500ms timeout
                    // Procesar respuesta
                    if (response.message_type == LWP3_MSG_HUB_ATTACHED_IO && 
                        response.payload[0] == port) {
                        
                        port_info[detected_count].port_id = port;
                        port_info[detected_count].is_attached = true;
                        
                        // Extraer tipo de dispositivo si está disponible
                        if (response.length >= 8) {
                            port_info[detected_count].device_type = 
                                (lwp3_device_type_t)((response.payload[2] << 8) | response.payload[1]);
                        }
                        
                        detected_count++;
                        printf("Dispositivo detectado en puerto %c: tipo 0x%04X\n", 
                               'A' + port, port_info[detected_count-1].device_type);
                    }
                }
            }
        }
        
        sleep_ms(100); // Pausa entre consultas
    }
    
    return detected_count;
}

// =============================================================================
// FUNCIONES PÚBLICAS - CONTROL DE MOTORES
// =============================================================================

bool lwp3_motor_set_speed(uint8_t port_id, int8_t speed, uint8_t max_power) {
    if (!controller_initialized || port_id > 3) {
        return false;
    }
    
    lwp3_packet_t command_packet;
    uint8_t command_payload[] = {
        port_id,                    // Puerto
        0x11,                       // Startup: buffer if necessary + completion feedback
        LWP3_SUBCMD_START_SPEED,    // Subcomando: StartSpeed
        (uint8_t)speed,             // Velocidad (-100 a +100)
        max_power                   // Potencia máxima (0-100)
    };
    
    if (!lwp3_build_packet(&command_packet, LWP3_MSG_PORT_OUTPUT_COMMAND, 
                          command_payload, sizeof(command_payload))) {
        printf("ERROR: No se pudo construir comando de velocidad\n");
        return false;
    }
    
    if (!lwp3_send_packet(&command_packet)) {
        printf("ERROR: No se pudo enviar comando de velocidad\n");
        return false;
    }
    
    printf("Comando de velocidad enviado: Puerto %c, Velocidad %d, Potencia %u\n", 
           'A' + port_id, speed, max_power);
    
    return true;
}

bool lwp3_motor_run_for_time(uint8_t port_id, int8_t speed, uint16_t time_ms, uint8_t max_power) {
    if (!controller_initialized || port_id > 3) {
        return false;
    }
    
    lwp3_packet_t command_packet;
    uint8_t command_payload[] = {
        port_id,                        // Puerto
        0x11,                           // Startup: buffer if necessary + completion feedback
        LWP3_SUBCMD_START_SPEED_FOR_TIME, // Subcomando: StartSpeedForTime
        (uint8_t)speed,                 // Velocidad (-100 a +100)
        (uint8_t)(time_ms & 0xFF),      // Tiempo (byte bajo)
        (uint8_t)(time_ms >> 8),        // Tiempo (byte alto)
        max_power                       // Potencia máxima (0-100)
    };
    
    if (!lwp3_build_packet(&command_packet, LWP3_MSG_PORT_OUTPUT_COMMAND, 
                          command_payload, sizeof(command_payload))) {
        printf("ERROR: No se pudo construir comando de tiempo\n");
        return false;
    }
    
    if (!lwp3_send_packet(&command_packet)) {
        printf("ERROR: No se pudo enviar comando de tiempo\n");
        return false;
    }
    
    printf("Comando de tiempo enviado: Puerto %c, Velocidad %d, Tiempo %ums, Potencia %u\n", 
           'A' + port_id, speed, time_ms, max_power);
    
    return true;
}

bool lwp3_motor_run_for_degrees(uint8_t port_id, int8_t speed, int32_t degrees, uint8_t max_power) {
    if (!controller_initialized || port_id > 3) {
        return false;
    }
    
    lwp3_packet_t command_packet;
    uint8_t command_payload[] = {
        port_id,                            // Puerto
        0x11,                               // Startup: buffer if necessary + completion feedback
        LWP3_SUBCMD_START_SPEED_FOR_DEGREES, // Subcomando: StartSpeedForDegrees
        (uint8_t)speed,                     // Velocidad (-100 a +100)
        (uint8_t)(degrees & 0xFF),          // Grados (byte 0)
        (uint8_t)((degrees >> 8) & 0xFF),   // Grados (byte 1)
        (uint8_t)((degrees >> 16) & 0xFF),  // Grados (byte 2)
        (uint8_t)((degrees >> 24) & 0xFF),  // Grados (byte 3)
        max_power                           // Potencia máxima (0-100)
    };
    
    if (!lwp3_build_packet(&command_packet, LWP3_MSG_PORT_OUTPUT_COMMAND, 
                          command_payload, sizeof(command_payload))) {
        printf("ERROR: No se pudo construir comando de grados\n");
        return false;
    }
    
    if (!lwp3_send_packet(&command_packet)) {
        printf("ERROR: No se pudo enviar comando de grados\n");
        return false;
    }
    
    printf("Comando de grados enviado: Puerto %c, Velocidad %d, Grados %ld, Potencia %u\n", 
           'A' + port_id, speed, degrees, max_power);
    
    return true;
}

bool lwp3_motor_goto_position(uint8_t port_id, int32_t position, uint8_t speed, uint8_t max_power) {
    if (!controller_initialized || port_id > 3) {
        return false;
    }
    
    lwp3_packet_t command_packet;
    uint8_t command_payload[] = {
        port_id,                                // Puerto
        0x11,                                   // Startup: buffer if necessary + completion feedback
        LWP3_SUBCMD_GOTO_ABSOLUTE_POSITION,    // Subcomando: GotoAbsolutePosition
        (uint8_t)(position & 0xFF),             // Posición (byte 0)
        (uint8_t)((position >> 8) & 0xFF),      // Posición (byte 1)
        (uint8_t)((position >> 16) & 0xFF),     // Posición (byte 2)
        (uint8_t)((position >> 24) & 0xFF),     // Posición (byte 3)
        speed,                                  // Velocidad (0-100)
        max_power                               // Potencia máxima (0-100)
    };
    
    if (!lwp3_build_packet(&command_packet, LWP3_MSG_PORT_OUTPUT_COMMAND, 
                          command_payload, sizeof(command_payload))) {
        printf("ERROR: No se pudo construir comando de posición\n");
        return false;
    }
    
    if (!lwp3_send_packet(&command_packet)) {
        printf("ERROR: No se pudo enviar comando de posición\n");
        return false;
    }
    
    printf("Comando de posición enviado: Puerto %c, Posición %ld, Velocidad %u, Potencia %u\n", 
           'A' + port_id, position, speed, max_power);
    
    return true;
}

bool lwp3_motor_stop(uint8_t port_id, bool brake) {
    // Detener enviando velocidad 0
    return lwp3_motor_set_speed(port_id, 0, brake ? 100 : 0);
}

bool lwp3_motor_reset_encoder(uint8_t port_id) {
    if (!controller_initialized || port_id > 3) {
        return false;
    }
    
    lwp3_packet_t command_packet;
    uint8_t command_payload[] = {
        port_id,                    // Puerto
        0x11,                       // Startup: buffer if necessary + completion feedback
        LWP3_SUBCMD_PRESET_ENCODER, // Subcomando: PresetEncoder
        0x00, 0x00, 0x00, 0x00      // Posición 0 (32-bit little endian)
    };
    
    if (!lwp3_build_packet(&command_packet, LWP3_MSG_PORT_OUTPUT_COMMAND, 
                          command_payload, sizeof(command_payload))) {
        printf("ERROR: No se pudo construir comando de reset de encoder\n");
        return false;
    }
    
    if (!lwp3_send_packet(&command_packet)) {
        printf("ERROR: No se pudo enviar comando de reset de encoder\n");
        return false;
    }
    
    printf("Encoder reseteado en puerto %c\n", 'A' + port_id);
    return true;
}

bool lwp3_motor_read_state(uint8_t port_id, lwp3_motor_state_t *state) {
    if (!controller_initialized || port_id > 3 || state == NULL) {
        return false;
    }
    
    // Limpiar estado
    memset(state, 0, sizeof(lwp3_motor_state_t));
    
    // Solicitar información del puerto
    lwp3_packet_t query_packet;
    uint8_t query_payload[] = {port_id, 0x00}; // Puerto y modo 0 (posición)
    
    if (!lwp3_build_packet(&query_packet, LWP3_MSG_PORT_INPUT_FORMAT, 
                          query_payload, sizeof(query_payload))) {
        return false;
    }
    
    if (!lwp3_send_packet(&query_packet)) {
        return false;
    }
    
    // Esperar respuesta con datos del motor
    lwp3_packet_t response;
    if (!lwp3_receive_packet(&response, 500)) {
        return false;
    }
    
    // Procesar respuesta (simplificado)
    if (response.message_type == LWP3_MSG_PORT_VALUE && 
        response.payload[0] == port_id) {
        
        // Extraer datos básicos (formato depende del modo del motor)
        if (response.length >= 8) {
            state->position = (int32_t)((response.payload[4] << 24) | 
                                       (response.payload[3] << 16) | 
                                       (response.payload[2] << 8) | 
                                       response.payload[1]);
            state->is_running = (response.payload[5] != 0);
        }
    }
    
    return true;
}

// =============================================================================
// FUNCIONES PÚBLICAS - COMUNICACIÓN DE BAJO NIVEL
// =============================================================================

bool lwp3_send_packet(const lwp3_packet_t *packet) {
    if (!controller_initialized || packet == NULL) {
        return false;
    }
    
    uint8_t buffer[LWP3_MAX_PACKET_SIZE];
    size_t packet_size = lwp3_serialize_packet(packet, buffer, sizeof(buffer));
    
    if (packet_size == 0) {
        printf("ERROR: No se pudo serializar el paquete LWP3\n");
        return false;
    }
    
    if (!lwp3_uart_send_raw(buffer, packet_size)) {
        printf("ERROR: No se pudo enviar paquete LWP3\n");
        return false;
    }
    
    return true;
}

bool lwp3_receive_packet(lwp3_packet_t *packet, uint32_t timeout_ms) {
    if (!controller_initialized || packet == NULL) {
        return false;
    }
    
    uint8_t buffer[LWP3_MAX_PACKET_SIZE];
    
    // Leer primer byte (longitud)
    size_t received = lwp3_uart_receive_raw(buffer, 1, timeout_ms);
    if (received != 1) {
        return false;
    }
    
    uint8_t packet_length = buffer[0];
    if (packet_length < 4 || packet_length > LWP3_MAX_PACKET_SIZE) {
        printf("ERROR: Longitud de paquete inválida: %u\n", packet_length);
        return false;
    }
    
    // Leer el resto del paquete
    received = lwp3_uart_receive_raw(&buffer[1], packet_length - 1, timeout_ms);
    if (received != (packet_length - 1)) {
        printf("ERROR: Paquete incompleto recibido\n");
        return false;
    }
    
    // Deserializar paquete
    if (!lwp3_deserialize_packet(buffer, packet_length, packet)) {
        printf("ERROR: No se pudo deserializar el paquete LWP3\n");
        return false;
    }
    
    return true;
}

uint8_t lwp3_calculate_checksum(const uint8_t *data, size_t length) {
    if (data == NULL || length == 0) {
        return 0;
    }
    
    uint8_t checksum = 0;
    for (size_t i = 0; i < length; i++) {
        checksum ^= data[i];
    }
    
    return (0xFF ^ checksum);
}

bool lwp3_validate_packet(const lwp3_packet_t *packet) {
    if (packet == NULL) {
        return false;
    }
    
    // Verificar longitud mínima
    if (packet->length < 4) {
        return false;
    }
    
    // Reconstruir datos para verificar checksum
    uint8_t temp_buffer[LWP3_MAX_PACKET_SIZE];
    size_t payload_length = packet->length - 4;
    
    temp_buffer[0] = packet->length;
    temp_buffer[1] = packet->hub_id;
    temp_buffer[2] = packet->message_type;
    
    if (payload_length > 0) {
        memcpy(&temp_buffer[3], packet->payload, payload_length);
    }
    
    uint8_t calculated_checksum = lwp3_calculate_checksum(temp_buffer, packet->length - 1);
    
    return (calculated_checksum == packet->checksum);
}

// =============================================================================
// FUNCIONES PÚBLICAS - UTILIDADES
// =============================================================================

uint8_t lwp3_port_letter_to_id(char port_letter) {
    switch (port_letter) {
        case 'A': case 'a': return 0;
        case 'B': case 'b': return 1;
        case 'C': case 'c': return 2;
        case 'D': case 'd': return 3;
        default: return 0xFF;
    }
}

char lwp3_port_id_to_letter(uint8_t port_id) {
    switch (port_id) {
        case 0: return 'A';
        case 1: return 'B';
        case 2: return 'C';
        case 3: return 'D';
        default: return '?';
    }
}

const char* lwp3_get_device_name(lwp3_device_type_t device_type) {
    switch (device_type) {
        case LWP3_DEVICE_MOTOR: return "Motor";
        case LWP3_DEVICE_SYSTEM_TRAIN_MOTOR: return "Train Motor";
        case LWP3_DEVICE_BUTTON: return "Button";
        case LWP3_DEVICE_LED_LIGHT: return "LED Light";
        case LWP3_DEVICE_VOLTAGE: return "Voltage Sensor";
        case LWP3_DEVICE_CURRENT: return "Current Sensor";
        case LWP3_DEVICE_PIEZO_TONE: return "Piezo Speaker";
        case LWP3_DEVICE_RGB_LIGHT: return "RGB Light";
        case LWP3_DEVICE_EXTERNAL_TILT: return "External Tilt Sensor";
        case LWP3_DEVICE_MOTION_SENSOR: return "Motion Sensor";
        case LWP3_DEVICE_VISION_SENSOR: return "Vision Sensor";
        case LWP3_DEVICE_EXTERNAL_MOTOR: return "External Motor";
        case LWP3_DEVICE_INTERNAL_MOTOR: return "Internal Motor";
        case LWP3_DEVICE_INTERNAL_TILT: return "Internal Tilt Sensor";
        default: return "Unknown Device";
    }
}

void lwp3_print_packet(const lwp3_packet_t *packet) {
    if (packet == NULL) {
        printf("Paquete LWP3: NULL\n");
        return;
    }
    
    printf("Paquete LWP3:\n");
    printf("  Longitud: %u\n", packet->length);
    printf("  Hub ID: %u\n", packet->hub_id);
    printf("  Tipo de mensaje: 0x%02X\n", packet->message_type);
    printf("  Checksum: 0x%02X\n", packet->checksum);
    
    size_t payload_length = packet->length - 4;
    if (payload_length > 0) {
        printf("  Payload (%zu bytes): ", payload_length);
        for (size_t i = 0; i < payload_length; i++) {
            printf("0x%02X ", packet->payload[i]);
        }
        printf("\n");
    }
}

void lwp3_print_motor_state(uint8_t port_id, const lwp3_motor_state_t *state) {
    if (state == NULL) {
        printf("Estado del motor en puerto %c: NULL\n", 'A' + port_id);
        return;
    }
    
    printf("Estado del motor en puerto %c:\n", 'A' + port_id);
    printf("  Posición: %ld grados\n", state->position);
    printf("  Velocidad: %d\n", state->speed);
    printf("  Potencia: %d\n", state->power);
    printf("  En movimiento: %s\n", state->is_running ? "Sí" : "No");
    printf("  Bloqueado: %s\n", state->is_stalled ? "Sí" : "No");
}

