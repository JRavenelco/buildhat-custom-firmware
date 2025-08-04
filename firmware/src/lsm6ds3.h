/**
 * @file lsm6ds3.h
 * @brief Driver para el sensor LSM6DS3 6-axis IMU
 * @author Manus AI
 * @date Enero 2025
 * 
 * Driver completo para el sensor LSM6DS3 utilizado en el módulo Grove 6-Axis 
 * Accelerometer&Gyroscope (SKU 105020012). Este driver implementa todas las
 * funcionalidades necesarias para configuración, lectura de datos, y manejo
 * de interrupciones del sensor.
 * 
 * Basado en las especificaciones del datasheet LSM6DS3TR-C y la documentación
 * del módulo Grove 105020012_Web.pdf.
 */

#ifndef LSM6DS3_H
#define LSM6DS3_H

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include <stdint.h>
#include <stdbool.h>

// =============================================================================
// CONFIGURACIÓN DE HARDWARE
// =============================================================================

/**
 * @brief Dirección I2C del sensor LSM6DS3
 * 
 * La dirección I2C del LSM6DS3 puede ser 0x6A o 0x6B dependiendo del estado
 * del pin SA0. En el módulo Grove, la dirección está fijada en 0x6A.
 */
#define LSM6DS3_I2C_ADDR        0x6A

/**
 * @brief Puerto I2C utilizado (Puerto C del Build HAT)
 */
#define LSM6DS3_I2C_PORT        i2c1

/**
 * @brief Pin SDA del I2C (GP2 en Puerto C)
 */
#define LSM6DS3_I2C_SDA_PIN     2

/**
 * @brief Pin SCL del I2C (GP3 en Puerto C)
 */
#define LSM6DS3_I2C_SCL_PIN     3

/**
 * @brief Pin de interrupción INT1 (GP4)
 */
#define LSM6DS3_INT1_PIN        4

/**
 * @brief Frecuencia del bus I2C (400 kHz para modo rápido)
 */
#define LSM6DS3_I2C_FREQ        (400 * 1000)

// =============================================================================
// REGISTROS DEL LSM6DS3
// =============================================================================

/**
 * @brief Registro WHO_AM_I - Identificación del dispositivo
 */
#define LSM6DS3_WHO_AM_I        0x0F

/**
 * @brief Valor esperado del registro WHO_AM_I para LSM6DS3
 */
#define LSM6DS3_WHO_AM_I_VALUE  0x69

/**
 * @brief Registros de control del acelerómetro
 */
#define LSM6DS3_CTRL1_XL        0x10
#define LSM6DS3_CTRL2_G         0x11
#define LSM6DS3_CTRL3_C         0x12
#define LSM6DS3_CTRL4_C         0x13
#define LSM6DS3_CTRL5_C         0x14
#define LSM6DS3_CTRL6_C         0x15
#define LSM6DS3_CTRL7_G         0x16
#define LSM6DS3_CTRL8_XL        0x17
#define LSM6DS3_CTRL9_XL        0x18
#define LSM6DS3_CTRL10_C        0x19

/**
 * @brief Registros de configuración de interrupciones
 */
#define LSM6DS3_INT1_CTRL       0x0D
#define LSM6DS3_INT2_CTRL       0x0E

/**
 * @brief Registros de estado
 */
#define LSM6DS3_STATUS_REG      0x1E

/**
 * @brief Registros de salida del acelerómetro (16-bit, little endian)
 */
#define LSM6DS3_OUTX_L_XL       0x28
#define LSM6DS3_OUTX_H_XL       0x29
#define LSM6DS3_OUTY_L_XL       0x2A
#define LSM6DS3_OUTY_H_XL       0x2B
#define LSM6DS3_OUTZ_L_XL       0x2C
#define LSM6DS3_OUTZ_H_XL       0x2D

/**
 * @brief Registros de salida del giroscopio (16-bit, little endian)
 */
#define LSM6DS3_OUTX_L_G        0x22
#define LSM6DS3_OUTX_H_G        0x23
#define LSM6DS3_OUTY_L_G        0x24
#define LSM6DS3_OUTY_H_G        0x25
#define LSM6DS3_OUTZ_L_G        0x26
#define LSM6DS3_OUTZ_H_G        0x27

/**
 * @brief Registro de temperatura (16-bit, little endian)
 */
#define LSM6DS3_OUT_TEMP_L      0x20
#define LSM6DS3_OUT_TEMP_H      0x21

// =============================================================================
// CONFIGURACIONES DE ESCALA Y FRECUENCIA
// =============================================================================

/**
 * @brief Configuraciones de Output Data Rate (ODR) para acelerómetro
 */
typedef enum {
    LSM6DS3_XL_ODR_POWER_DOWN = 0x00,
    LSM6DS3_XL_ODR_12_5_HZ    = 0x10,
    LSM6DS3_XL_ODR_26_HZ      = 0x20,
    LSM6DS3_XL_ODR_52_HZ      = 0x30,
    LSM6DS3_XL_ODR_104_HZ     = 0x40,
    LSM6DS3_XL_ODR_208_HZ     = 0x50,
    LSM6DS3_XL_ODR_416_HZ     = 0x60,
    LSM6DS3_XL_ODR_833_HZ     = 0x70,
    LSM6DS3_XL_ODR_1666_HZ    = 0x80,
    LSM6DS3_XL_ODR_3333_HZ    = 0x90,
    LSM6DS3_XL_ODR_6666_HZ    = 0xA0
} lsm6ds3_xl_odr_t;

/**
 * @brief Configuraciones de escala completa para acelerómetro
 */
typedef enum {
    LSM6DS3_XL_FS_2G  = 0x00,  // ±2g
    LSM6DS3_XL_FS_4G  = 0x08,  // ±4g
    LSM6DS3_XL_FS_8G  = 0x0C,  // ±8g
    LSM6DS3_XL_FS_16G = 0x04   // ±16g
} lsm6ds3_xl_fs_t;

/**
 * @brief Configuraciones de Output Data Rate (ODR) para giroscopio
 */
typedef enum {
    LSM6DS3_G_ODR_POWER_DOWN = 0x00,
    LSM6DS3_G_ODR_12_5_HZ    = 0x10,
    LSM6DS3_G_ODR_26_HZ      = 0x20,
    LSM6DS3_G_ODR_52_HZ      = 0x30,
    LSM6DS3_G_ODR_104_HZ     = 0x40,
    LSM6DS3_G_ODR_208_HZ     = 0x50,
    LSM6DS3_G_ODR_416_HZ     = 0x60,
    LSM6DS3_G_ODR_833_HZ     = 0x70,
    LSM6DS3_G_ODR_1666_HZ    = 0x80
} lsm6ds3_g_odr_t;

/**
 * @brief Configuraciones de escala completa para giroscopio
 */
typedef enum {
    LSM6DS3_G_FS_250_DPS  = 0x00,  // ±250 dps
    LSM6DS3_G_FS_500_DPS  = 0x04,  // ±500 dps
    LSM6DS3_G_FS_1000_DPS = 0x08,  // ±1000 dps
    LSM6DS3_G_FS_2000_DPS = 0x0C   // ±2000 dps
} lsm6ds3_g_fs_t;

// =============================================================================
// ESTRUCTURAS DE DATOS
// =============================================================================

/**
 * @brief Estructura para datos del acelerómetro
 */
typedef struct {
    int16_t x;  ///< Aceleración en eje X (raw)
    int16_t y;  ///< Aceleración en eje Y (raw)
    int16_t z;  ///< Aceleración en eje Z (raw)
} lsm6ds3_accel_data_t;

/**
 * @brief Estructura para datos del giroscopio
 */
typedef struct {
    int16_t x;  ///< Velocidad angular en eje X (raw)
    int16_t y;  ///< Velocidad angular en eje Y (raw)
    int16_t z;  ///< Velocidad angular en eje Z (raw)
} lsm6ds3_gyro_data_t;

/**
 * @brief Estructura para datos de temperatura
 */
typedef struct {
    int16_t raw;        ///< Valor raw de temperatura
    float celsius;      ///< Temperatura en grados Celsius
} lsm6ds3_temp_data_t;

/**
 * @brief Estructura de configuración del sensor
 */
typedef struct {
    lsm6ds3_xl_odr_t xl_odr;    ///< ODR del acelerómetro
    lsm6ds3_xl_fs_t xl_fs;      ///< Escala completa del acelerómetro
    lsm6ds3_g_odr_t g_odr;      ///< ODR del giroscopio
    lsm6ds3_g_fs_t g_fs;        ///< Escala completa del giroscopio
    bool enable_interrupts;      ///< Habilitar interrupciones
} lsm6ds3_config_t;

// =============================================================================
// PROTOTIPOS DE FUNCIONES
// =============================================================================

/**
 * @brief Inicializa el driver del sensor LSM6DS3
 * 
 * Esta función configura el bus I2C, verifica la comunicación con el sensor,
 * y aplica la configuración por defecto. Debe ser llamada antes de cualquier
 * otra función del driver.
 * 
 * @return true si la inicialización fue exitosa, false en caso contrario
 */
bool lsm6ds3_init(void);

/**
 * @brief Inicializa el sensor con configuración personalizada
 * 
 * @param config Puntero a la estructura de configuración
 * @return true si la configuración fue exitosa, false en caso contrario
 */
bool lsm6ds3_init_with_config(const lsm6ds3_config_t *config);

/**
 * @brief Verifica la comunicación con el sensor
 * 
 * Lee el registro WHO_AM_I y verifica que el valor corresponda al LSM6DS3.
 * 
 * @return true si el sensor responde correctamente, false en caso contrario
 */
bool lsm6ds3_check_device_id(void);

/**
 * @brief Lee los datos del acelerómetro
 * 
 * Lee los 6 bytes de datos del acelerómetro (X, Y, Z) y los convierte
 * a valores de 16 bits con signo.
 * 
 * @param data Puntero a la estructura donde se almacenarán los datos
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_accel(lsm6ds3_accel_data_t *data);

/**
 * @brief Lee los datos del giroscopio
 * 
 * Lee los 6 bytes de datos del giroscopio (X, Y, Z) y los convierte
 * a valores de 16 bits con signo.
 * 
 * @param data Puntero a la estructura donde se almacenarán los datos
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_gyro(lsm6ds3_gyro_data_t *data);

/**
 * @brief Lee la temperatura del sensor
 * 
 * @param data Puntero a la estructura donde se almacenarán los datos
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_temperature(lsm6ds3_temp_data_t *data);

/**
 * @brief Lee todos los datos del sensor (acelerómetro, giroscopio y temperatura)
 * 
 * @param accel_data Puntero para datos del acelerómetro (puede ser NULL)
 * @param gyro_data Puntero para datos del giroscopio (puede ser NULL)
 * @param temp_data Puntero para datos de temperatura (puede ser NULL)
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_all(lsm6ds3_accel_data_t *accel_data, 
                      lsm6ds3_gyro_data_t *gyro_data,
                      lsm6ds3_temp_data_t *temp_data);

/**
 * @brief Configura las interrupciones del sensor
 * 
 * Configura el pin INT1 para generar interrupciones cuando hay nuevos datos
 * disponibles del acelerómetro y/o giroscopio.
 * 
 * @param gpio_pin Pin GPIO donde está conectado INT1 (normalmente GP4)
 * @param callback Función callback para manejar la interrupción
 * @return true si la configuración fue exitosa, false en caso contrario
 */
bool lsm6ds3_setup_interrupts(uint gpio_pin, gpio_irq_callback_t callback);

/**
 * @brief Habilita/deshabilita interrupciones específicas
 * 
 * @param accel_drdy Habilitar interrupción por datos listos del acelerómetro
 * @param gyro_drdy Habilitar interrupción por datos listos del giroscopio
 * @return true si la configuración fue exitosa, false en caso contrario
 */
bool lsm6ds3_configure_interrupts(bool accel_drdy, bool gyro_drdy);

/**
 * @brief Convierte datos raw del acelerómetro a valores en g
 * 
 * @param raw_data Datos raw del acelerómetro
 * @param fs Configuración de escala completa utilizada
 * @param g_data Array de 3 elementos para almacenar los valores en g [x, y, z]
 */
void lsm6ds3_accel_raw_to_g(const lsm6ds3_accel_data_t *raw_data, 
                            lsm6ds3_xl_fs_t fs, 
                            float g_data[3]);

/**
 * @brief Convierte datos raw del giroscopio a valores en dps
 * 
 * @param raw_data Datos raw del giroscopio
 * @param fs Configuración de escala completa utilizada
 * @param dps_data Array de 3 elementos para almacenar los valores en dps [x, y, z]
 */
void lsm6ds3_gyro_raw_to_dps(const lsm6ds3_gyro_data_t *raw_data, 
                             lsm6ds3_g_fs_t fs, 
                             float dps_data[3]);

/**
 * @brief Pone el sensor en modo de bajo consumo
 * 
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool lsm6ds3_power_down(void);

/**
 * @brief Despierta el sensor del modo de bajo consumo
 * 
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool lsm6ds3_wake_up(void);

/**
 * @brief Realiza un reset por software del sensor
 * 
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool lsm6ds3_soft_reset(void);

// =============================================================================
// FUNCIONES DE UTILIDAD
// =============================================================================

/**
 * @brief Lee un registro del sensor
 * 
 * @param reg_addr Dirección del registro a leer
 * @param data Puntero donde almacenar el dato leído
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_register(uint8_t reg_addr, uint8_t *data);

/**
 * @brief Escribe un registro del sensor
 * 
 * @param reg_addr Dirección del registro a escribir
 * @param data Dato a escribir
 * @return true si la escritura fue exitosa, false en caso contrario
 */
bool lsm6ds3_write_register(uint8_t reg_addr, uint8_t data);

/**
 * @brief Lee múltiples registros consecutivos
 * 
 * @param reg_addr Dirección del primer registro a leer
 * @param data Buffer donde almacenar los datos leídos
 * @param length Número de bytes a leer
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool lsm6ds3_read_registers(uint8_t reg_addr, uint8_t *data, size_t length);

#endif // LSM6DS3_H

