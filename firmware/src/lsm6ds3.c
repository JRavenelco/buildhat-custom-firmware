/**
 * @file lsm6ds3.c
 * @brief Implementación del driver para el sensor LSM6DS3 6-axis IMU
 * @author Manus AI
 * @date Enero 2025
 * 
 * Implementación completa del driver para el sensor LSM6DS3 utilizado en el 
 * módulo Grove 6-Axis Accelerometer&Gyroscope (SKU 105020012).
 * 
 * Este driver proporciona funcionalidades completas para:
 * - Inicialización y configuración del sensor
 * - Lectura de datos de acelerómetro, giroscopio y temperatura
 * - Manejo de interrupciones basadas en eventos
 * - Conversión de datos raw a unidades físicas
 * - Gestión de energía y modos de operación
 * 
 * Basado en las especificaciones del datasheet LSM6DS3TR-C y la documentación
 * del módulo Grove 105020012_Web.pdf.
 */

#include "lsm6ds3.h"
#include "pico/printf.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include <string.h>

// =============================================================================
// VARIABLES GLOBALES PRIVADAS
// =============================================================================

/**
 * @brief Configuración actual del sensor
 */
static lsm6ds3_config_t current_config = {
    .xl_odr = LSM6DS3_XL_ODR_104_HZ,
    .xl_fs = LSM6DS3_XL_FS_4G,
    .g_odr = LSM6DS3_G_ODR_104_HZ,
    .g_fs = LSM6DS3_G_FS_2000_DPS,
    .enable_interrupts = true
};

/**
 * @brief Flag para indicar si el driver está inicializado
 */
static bool driver_initialized = false;

// =============================================================================
// FUNCIONES PRIVADAS
// =============================================================================

/**
 * @brief Inicializa el bus I2C para comunicación con el sensor
 * 
 * Configura el bus I2C1 con la frecuencia especificada y configura los pines
 * GPIO correspondientes para la función I2C con pull-ups habilitados.
 * 
 * @return true si la inicialización fue exitosa, false en caso contrario
 */
static bool lsm6ds3_init_i2c(void) {
    // Inicializar el bus I2C con la frecuencia especificada
    uint actual_freq = i2c_init(LSM6DS3_I2C_PORT, LSM6DS3_I2C_FREQ);
    
    if (actual_freq == 0) {
        printf("ERROR: No se pudo inicializar el bus I2C\n");
        return false;
    }
    
    // Configurar los pines GPIO para función I2C
    gpio_set_function(LSM6DS3_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LSM6DS3_I2C_SCL_PIN, GPIO_FUNC_I2C);
    
    // Habilitar pull-ups en las líneas I2C
    gpio_pull_up(LSM6DS3_I2C_SDA_PIN);
    gpio_pull_up(LSM6DS3_I2C_SCL_PIN);
    
    printf("I2C inicializado: frecuencia real = %u Hz\n", actual_freq);
    return true;
}

/**
 * @brief Aplica la configuración por defecto al sensor
 * 
 * Configura el sensor con los parámetros por defecto definidos en current_config.
 * Esto incluye la configuración del acelerómetro, giroscopio, y interrupciones.
 * 
 * @return true si la configuración fue exitosa, false en caso contrario
 */
static bool lsm6ds3_apply_default_config(void) {
    uint8_t ctrl_reg_value;
    
    // Configurar acelerómetro (CTRL1_XL)
    ctrl_reg_value = current_config.xl_odr | current_config.xl_fs;
    if (!lsm6ds3_write_register(LSM6DS3_CTRL1_XL, ctrl_reg_value)) {
        printf("ERROR: No se pudo configurar el acelerómetro\n");
        return false;
    }
    
    // Configurar giroscopio (CTRL2_G)
    ctrl_reg_value = current_config.g_odr | current_config.g_fs;
    if (!lsm6ds3_write_register(LSM6DS3_CTRL2_G, ctrl_reg_value)) {
        printf("ERROR: No se pudo configurar el giroscopio\n");
        return false;
    }
    
    // Configurar registro de control 3 (CTRL3_C)
    // Habilitar auto-incremento de direcciones para lecturas múltiples
    ctrl_reg_value = 0x04; // IF_INC = 1
    if (!lsm6ds3_write_register(LSM6DS3_CTRL3_C, ctrl_reg_value)) {
        printf("ERROR: No se pudo configurar CTRL3_C\n");
        return false;
    }
    
    // Configurar interrupciones si están habilitadas
    if (current_config.enable_interrupts) {
        // Habilitar interrupciones de datos listos en INT1
        ctrl_reg_value = 0x03; // INT1_DRDY_XL = 1, INT1_DRDY_G = 1
        if (!lsm6ds3_write_register(LSM6DS3_INT1_CTRL, ctrl_reg_value)) {
            printf("ERROR: No se pudo configurar las interrupciones\n");
            return false;
        }
    }
    
    printf("Configuración por defecto aplicada exitosamente\n");
    return true;
}

/**
 * @brief Calcula el factor de escala para el acelerómetro
 * 
 * @param fs Configuración de escala completa
 * @return Factor de escala en g/LSB
 */
static float lsm6ds3_get_accel_scale_factor(lsm6ds3_xl_fs_t fs) {
    switch (fs) {
        case LSM6DS3_XL_FS_2G:  return 2.0f / 32768.0f;   // 0.061 mg/LSB
        case LSM6DS3_XL_FS_4G:  return 4.0f / 32768.0f;   // 0.122 mg/LSB
        case LSM6DS3_XL_FS_8G:  return 8.0f / 32768.0f;   // 0.244 mg/LSB
        case LSM6DS3_XL_FS_16G: return 16.0f / 32768.0f;  // 0.488 mg/LSB
        default: return 4.0f / 32768.0f; // Por defecto ±4g
    }
}

/**
 * @brief Calcula el factor de escala para el giroscopio
 * 
 * @param fs Configuración de escala completa
 * @return Factor de escala en dps/LSB
 */
static float lsm6ds3_get_gyro_scale_factor(lsm6ds3_g_fs_t fs) {
    switch (fs) {
        case LSM6DS3_G_FS_250_DPS:  return 250.0f / 32768.0f;   // 8.75 mdps/LSB
        case LSM6DS3_G_FS_500_DPS:  return 500.0f / 32768.0f;   // 17.50 mdps/LSB
        case LSM6DS3_G_FS_1000_DPS: return 1000.0f / 32768.0f;  // 35.0 mdps/LSB
        case LSM6DS3_G_FS_2000_DPS: return 2000.0f / 32768.0f;  // 70.0 mdps/LSB
        default: return 2000.0f / 32768.0f; // Por defecto ±2000 dps
    }
}

// =============================================================================
// FUNCIONES PÚBLICAS - INICIALIZACIÓN
// =============================================================================

bool lsm6ds3_init(void) {
    printf("Inicializando driver LSM6DS3...\n");
    
    // Inicializar el bus I2C
    if (!lsm6ds3_init_i2c()) {
        return false;
    }
    
    // Pequeña pausa para estabilización
    sleep_ms(10);
    
    // Verificar comunicación con el sensor
    if (!lsm6ds3_check_device_id()) {
        printf("ERROR: No se pudo verificar la identidad del sensor\n");
        return false;
    }
    
    // Realizar reset por software
    if (!lsm6ds3_soft_reset()) {
        printf("ERROR: No se pudo realizar el reset del sensor\n");
        return false;
    }
    
    // Pausa después del reset
    sleep_ms(50);
    
    // Aplicar configuración por defecto
    if (!lsm6ds3_apply_default_config()) {
        return false;
    }
    
    driver_initialized = true;
    printf("Driver LSM6DS3 inicializado exitosamente\n");
    return true;
}

bool lsm6ds3_init_with_config(const lsm6ds3_config_t *config) {
    if (config == NULL) {
        printf("ERROR: Configuración nula proporcionada\n");
        return false;
    }
    
    // Copiar la configuración proporcionada
    memcpy(&current_config, config, sizeof(lsm6ds3_config_t));
    
    // Inicializar con la nueva configuración
    return lsm6ds3_init();
}

bool lsm6ds3_check_device_id(void) {
    uint8_t who_am_i;
    
    if (!lsm6ds3_read_register(LSM6DS3_WHO_AM_I, &who_am_i)) {
        printf("ERROR: No se pudo leer el registro WHO_AM_I\n");
        return false;
    }
    
    printf("WHO_AM_I leído: 0x%02X (esperado: 0x%02X)\n", who_am_i, LSM6DS3_WHO_AM_I_VALUE);
    
    // El módulo Grove puede tener variaciones en el ID del dispositivo
    // Aceptar tanto 0x69 (LSM6DS3) como 0x6A (variantes)
    if (who_am_i != LSM6DS3_WHO_AM_I_VALUE && who_am_i != 0x6A) {
        printf("ERROR: ID de dispositivo no válido: 0x%02X\n", who_am_i);
        return false;
    }
    
    return true;
}

// =============================================================================
// FUNCIONES PÚBLICAS - LECTURA DE DATOS
// =============================================================================

bool lsm6ds3_read_accel(lsm6ds3_accel_data_t *data) {
    if (!driver_initialized || data == NULL) {
        return false;
    }
    
    uint8_t buffer[6];
    
    // Leer los 6 bytes de datos del acelerómetro
    if (!lsm6ds3_read_registers(LSM6DS3_OUTX_L_XL, buffer, 6)) {
        printf("ERROR: No se pudieron leer los datos del acelerómetro\n");
        return false;
    }
    
    // Convertir los datos little-endian a valores de 16 bits con signo
    data->x = (int16_t)((buffer[1] << 8) | buffer[0]);
    data->y = (int16_t)((buffer[3] << 8) | buffer[2]);
    data->z = (int16_t)((buffer[5] << 8) | buffer[4]);
    
    return true;
}

bool lsm6ds3_read_gyro(lsm6ds3_gyro_data_t *data) {
    if (!driver_initialized || data == NULL) {
        return false;
    }
    
    uint8_t buffer[6];
    
    // Leer los 6 bytes de datos del giroscopio
    if (!lsm6ds3_read_registers(LSM6DS3_OUTX_L_G, buffer, 6)) {
        printf("ERROR: No se pudieron leer los datos del giroscopio\n");
        return false;
    }
    
    // Convertir los datos little-endian a valores de 16 bits con signo
    data->x = (int16_t)((buffer[1] << 8) | buffer[0]);
    data->y = (int16_t)((buffer[3] << 8) | buffer[2]);
    data->z = (int16_t)((buffer[5] << 8) | buffer[4]);
    
    return true;
}

bool lsm6ds3_read_temperature(lsm6ds3_temp_data_t *data) {
    if (!driver_initialized || data == NULL) {
        return false;
    }
    
    uint8_t buffer[2];
    
    // Leer los 2 bytes de datos de temperatura
    if (!lsm6ds3_read_registers(LSM6DS3_OUT_TEMP_L, buffer, 2)) {
        printf("ERROR: No se pudieron leer los datos de temperatura\n");
        return false;
    }
    
    // Convertir los datos little-endian a valor de 16 bits con signo
    data->raw = (int16_t)((buffer[1] << 8) | buffer[0]);
    
    // Convertir a grados Celsius
    // Según el datasheet: Temp(°C) = (TEMP_OUT / 256) + 25
    data->celsius = ((float)data->raw / 256.0f) + 25.0f;
    
    return true;
}

bool lsm6ds3_read_all(lsm6ds3_accel_data_t *accel_data, 
                      lsm6ds3_gyro_data_t *gyro_data,
                      lsm6ds3_temp_data_t *temp_data) {
    bool success = true;
    
    if (accel_data != NULL) {
        success &= lsm6ds3_read_accel(accel_data);
    }
    
    if (gyro_data != NULL) {
        success &= lsm6ds3_read_gyro(gyro_data);
    }
    
    if (temp_data != NULL) {
        success &= lsm6ds3_read_temperature(temp_data);
    }
    
    return success;
}

// =============================================================================
// FUNCIONES PÚBLICAS - INTERRUPCIONES
// =============================================================================

bool lsm6ds3_setup_interrupts(uint gpio_pin, gpio_irq_callback_t callback) {
    if (!driver_initialized || callback == NULL) {
        return false;
    }
    
    // Configurar el pin GPIO para entrada
    gpio_init(gpio_pin);
    gpio_set_dir(gpio_pin, GPIO_IN);
    
    // Configurar pull-down ya que INT1 es activo alto
    gpio_pull_down(gpio_pin);
    
    // Configurar la interrupción en flanco de subida
    gpio_set_irq_enabled_with_callback(gpio_pin, GPIO_IRQ_EDGE_RISE, true, callback);
    
    printf("Interrupciones configuradas en GPIO %u\n", gpio_pin);
    return true;
}

bool lsm6ds3_configure_interrupts(bool accel_drdy, bool gyro_drdy) {
    if (!driver_initialized) {
        return false;
    }
    
    uint8_t int1_ctrl = 0;
    
    if (accel_drdy) {
        int1_ctrl |= 0x01; // INT1_DRDY_XL
    }
    
    if (gyro_drdy) {
        int1_ctrl |= 0x02; // INT1_DRDY_G
    }
    
    if (!lsm6ds3_write_register(LSM6DS3_INT1_CTRL, int1_ctrl)) {
        printf("ERROR: No se pudo configurar el registro de interrupciones\n");
        return false;
    }
    
    printf("Interrupciones configuradas: accel=%s, gyro=%s\n", 
           accel_drdy ? "habilitado" : "deshabilitado",
           gyro_drdy ? "habilitado" : "deshabilitado");
    
    return true;
}

// =============================================================================
// FUNCIONES PÚBLICAS - CONVERSIÓN DE DATOS
// =============================================================================

void lsm6ds3_accel_raw_to_g(const lsm6ds3_accel_data_t *raw_data, 
                            lsm6ds3_xl_fs_t fs, 
                            float g_data[3]) {
    if (raw_data == NULL || g_data == NULL) {
        return;
    }
    
    float scale_factor = lsm6ds3_get_accel_scale_factor(fs);
    
    g_data[0] = (float)raw_data->x * scale_factor;
    g_data[1] = (float)raw_data->y * scale_factor;
    g_data[2] = (float)raw_data->z * scale_factor;
}

void lsm6ds3_gyro_raw_to_dps(const lsm6ds3_gyro_data_t *raw_data, 
                             lsm6ds3_g_fs_t fs, 
                             float dps_data[3]) {
    if (raw_data == NULL || dps_data == NULL) {
        return;
    }
    
    float scale_factor = lsm6ds3_get_gyro_scale_factor(fs);
    
    dps_data[0] = (float)raw_data->x * scale_factor;
    dps_data[1] = (float)raw_data->y * scale_factor;
    dps_data[2] = (float)raw_data->z * scale_factor;
}

// =============================================================================
// FUNCIONES PÚBLICAS - GESTIÓN DE ENERGÍA
// =============================================================================

bool lsm6ds3_power_down(void) {
    if (!driver_initialized) {
        return false;
    }
    
    // Poner acelerómetro en power-down
    if (!lsm6ds3_write_register(LSM6DS3_CTRL1_XL, LSM6DS3_XL_ODR_POWER_DOWN)) {
        return false;
    }
    
    // Poner giroscopio en power-down
    if (!lsm6ds3_write_register(LSM6DS3_CTRL2_G, LSM6DS3_G_ODR_POWER_DOWN)) {
        return false;
    }
    
    printf("Sensor puesto en modo de bajo consumo\n");
    return true;
}

bool lsm6ds3_wake_up(void) {
    if (!driver_initialized) {
        return false;
    }
    
    // Restaurar configuración del acelerómetro
    uint8_t ctrl_reg_value = current_config.xl_odr | current_config.xl_fs;
    if (!lsm6ds3_write_register(LSM6DS3_CTRL1_XL, ctrl_reg_value)) {
        return false;
    }
    
    // Restaurar configuración del giroscopio
    ctrl_reg_value = current_config.g_odr | current_config.g_fs;
    if (!lsm6ds3_write_register(LSM6DS3_CTRL2_G, ctrl_reg_value)) {
        return false;
    }
    
    printf("Sensor despertado del modo de bajo consumo\n");
    return true;
}

bool lsm6ds3_soft_reset(void) {
    // Escribir bit de reset en CTRL3_C
    if (!lsm6ds3_write_register(LSM6DS3_CTRL3_C, 0x01)) {
        return false;
    }
    
    // Esperar a que el reset se complete
    sleep_ms(10);
    
    // Verificar que el bit de reset se haya limpiado
    uint8_t ctrl3_c;
    if (!lsm6ds3_read_register(LSM6DS3_CTRL3_C, &ctrl3_c)) {
        return false;
    }
    
    if (ctrl3_c & 0x01) {
        printf("ERROR: El reset por software no se completó\n");
        return false;
    }
    
    printf("Reset por software completado\n");
    return true;
}

// =============================================================================
// FUNCIONES PÚBLICAS - UTILIDADES DE BAJO NIVEL
// =============================================================================

bool lsm6ds3_read_register(uint8_t reg_addr, uint8_t *data) {
    if (data == NULL) {
        return false;
    }
    
    int result = i2c_write_blocking(LSM6DS3_I2C_PORT, LSM6DS3_I2C_ADDR, 
                                   &reg_addr, 1, true);
    if (result != 1) {
        printf("ERROR: Fallo en escritura I2C (dirección de registro)\n");
        return false;
    }
    
    result = i2c_read_blocking(LSM6DS3_I2C_PORT, LSM6DS3_I2C_ADDR, 
                              data, 1, false);
    if (result != 1) {
        printf("ERROR: Fallo en lectura I2C\n");
        return false;
    }
    
    return true;
}

bool lsm6ds3_write_register(uint8_t reg_addr, uint8_t data) {
    uint8_t buffer[2] = {reg_addr, data};
    
    int result = i2c_write_blocking(LSM6DS3_I2C_PORT, LSM6DS3_I2C_ADDR, 
                                   buffer, 2, false);
    if (result != 2) {
        printf("ERROR: Fallo en escritura I2C (registro 0x%02X)\n", reg_addr);
        return false;
    }
    
    return true;
}

bool lsm6ds3_read_registers(uint8_t reg_addr, uint8_t *data, size_t length) {
    if (data == NULL || length == 0) {
        return false;
    }
    
    int result = i2c_write_blocking(LSM6DS3_I2C_PORT, LSM6DS3_I2C_ADDR, 
                                   &reg_addr, 1, true);
    if (result != 1) {
        printf("ERROR: Fallo en escritura I2C (dirección de registro múltiple)\n");
        return false;
    }
    
    result = i2c_read_blocking(LSM6DS3_I2C_PORT, LSM6DS3_I2C_ADDR, 
                              data, length, false);
    if (result != (int)length) {
        printf("ERROR: Fallo en lectura I2C múltiple (esperado %zu, recibido %d)\n", 
               length, result);
        return false;
    }
    
    return true;
}

