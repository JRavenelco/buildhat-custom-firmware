# Guía de Configuración de Hardware

**Autor**: Manus AI  
**Versión**: 1.0.0  
**Fecha**: Enero 2025

## Introducción

Esta guía proporciona instrucciones detalladas para configurar todo el hardware necesario para el desarrollo y depuración del firmware personalizado del Raspberry Pi Build HAT. La configuración incluye la preparación del entorno de desarrollo, la configuración del hardware de depuración Picoprobe, y las conexiones físicas de todos los componentes del sistema.

El sistema de desarrollo está diseñado para proporcionar un entorno profesional de desarrollo de sistemas embebidos que permite depuración en tiempo real, carga rápida de firmware en RAM, y pruebas exhaustivas de funcionalidad. Esta configuración es especialmente valiosa para el desarrollo iterativo, donde la velocidad de compilación-carga-prueba es crítica para la productividad.

## Componentes Necesarios

### Hardware Principal

La configuración de hardware requiere varios componentes específicos que han sido cuidadosamente seleccionados para proporcionar la mejor experiencia de desarrollo posible mientras mantienen la compatibilidad y confiabilidad del sistema.

**Host de Desarrollo**: Una Raspberry Pi 4B o superior es necesaria como host de desarrollo. Se recomienda encarecidamente una Raspberry Pi 5 debido a su mayor potencia de procesamiento, que acelera significativamente los tiempos de compilación. El host debe ejecutar Raspberry Pi OS (preferiblemente la versión más reciente) y debe tener al menos 4GB de RAM para manejar cómodamente la compilación de proyectos grandes y la ejecución simultánea de herramientas de desarrollo como OpenOCD, GDB, y el entorno de compilación.

La tarjeta microSD debe ser de al menos 32GB con clase 10 o superior para garantizar velocidades de I/O adecuadas durante la compilación y transferencia de archivos. Se recomienda una tarjeta de clase A2 para mejor rendimiento con aplicaciones que realizan muchas operaciones de archivos pequeños, como es típico en el desarrollo de software.

**Placa Objetivo**: El Raspberry Pi Build HAT actúa como el dispositivo objetivo donde se ejecutará el firmware personalizado. Esta placa debe estar en perfectas condiciones de funcionamiento y debe ser accesible para conexiones de depuración. Es importante verificar que la placa no tenga daños físicos en los conectores, especialmente en el puerto de depuración SWD de 3 pines, ya que este será utilizado intensivamente durante el desarrollo.

**Hardware de Depuración**: Una Raspberry Pi Pico adicional será convertida en un Picoprobe, que es un dispositivo de depuración especializado. Esta Pico debe ser dedicada exclusivamente para depuración y no debe tener otros firmwares o aplicaciones instaladas. Se recomienda etiquetar claramente esta Pico como "Picoprobe" para evitar confusiones con otras Picos que puedan estar en el entorno de desarrollo.

### Periféricos de Prueba

**Sensor IMU**: El módulo Grove - 6-Axis Accelerometer&Gyroscope (SKU 105020012) es necesario para probar la funcionalidad del driver del sensor. Este módulo específico está basado en el chip LSM6DS3 y es compatible con el driver desarrollado en este proyecto. Es importante verificar que el módulo sea auténtico y esté en buenas condiciones, ya que módulos defectuosos o falsificaciones pueden causar problemas difíciles de diagnosticar.

**Motor de Prueba**: Al menos un motor LEGO Technic compatible con LWP3 es necesario para probar el controlador de motor. Los motores compatibles incluyen aquellos del ecosistema LEGO SPIKE Prime y MINDSTORMS Robot Inventor. Estos motores implementan el protocolo LWP3 y proporcionan retroalimentación de posición, velocidad, y estado, lo que es esencial para probar todas las funcionalidades del controlador.

### Cables y Conectores

**Cables USB**: Se necesitan cables USB-C de buena calidad para las conexiones de alimentación y datos. Es importante utilizar cables que soporten tanto alimentación como datos, ya que algunos cables USB-C están diseñados solo para carga y no funcionarán para transferencia de datos.

**Cables de Puente**: Cables de puente (jumper wires) de alta calidad son esenciales para las conexiones de depuración SWD. Se recomienda utilizar cables con conectores dupont hembra-macho para facilitar las conexiones. Los cables deben ser lo suficientemente cortos para minimizar la interferencia pero lo suficientemente largos para permitir una disposición cómoda del hardware.

**Cables Grove**: Para la conexión del sensor, se necesita un cable Grove estándar de 4 pines. Estos cables están disponibles en diferentes longitudes; se recomienda una longitud de 20-30cm para proporcionar flexibilidad en la disposición del hardware sin introducir ruido excesivo en las señales.

## Preparación del Entorno de Desarrollo

### Configuración del Sistema Operativo

La preparación del entorno de desarrollo en la Raspberry Pi host es un proceso crítico que debe realizarse cuidadosamente para garantizar que todas las herramientas funcionen correctamente en conjunto. Este proceso incluye la instalación de herramientas de desarrollo, la configuración de variables de entorno, y la verificación de que todos los componentes estén funcionando correctamente.

Comience asegurándose de que su Raspberry Pi esté ejecutando la versión más reciente de Raspberry Pi OS. Esto es importante porque las versiones más recientes incluyen correcciones de errores y mejoras de rendimiento que pueden ser críticas para el desarrollo. Actualice el sistema completamente utilizando los comandos estándar de actualización del sistema.

```bash
sudo apt update && sudo apt upgrade -y
sudo apt install -y build-essential cmake git
```

La instalación de las herramientas básicas de desarrollo es el primer paso esencial. El paquete build-essential incluye el compilador GCC, make, y otras herramientas fundamentales. CMake es necesario para el sistema de compilación del proyecto, y Git es esencial para el control de versiones y la clonación de repositorios.

### Instalación de Herramientas Especializadas

Las herramientas especializadas para el desarrollo de sistemas embebidos requieren una instalación cuidadosa y configuración específica. Estas herramientas incluyen el compilador cruzado para ARM, las herramientas de depuración, y el SDK del Pico.

```bash
sudo apt install -y gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
sudo apt install -y openocd gdb-multiarch
```

El compilador gcc-arm-none-eabi es específicamente diseñado para compilar código para microcontroladores ARM Cortex-M, como el RP2040 utilizado en el Build HAT. Las bibliotecas asociadas proporcionan implementaciones optimizadas de funciones estándar de C para sistemas embebidos.

OpenOCD (Open On-Chip Debugger) es una herramienta fundamental que proporciona la interfaz entre el hardware de depuración (Picoprobe) y las herramientas de software de depuración. GDB-multiarch es una versión de GDB que soporta múltiples arquitecturas, incluyendo ARM, y es esencial para la depuración interactiva del código.

### Configuración del Pico SDK

El Pico SDK es fundamental para el desarrollo en RP2040 y debe ser configurado correctamente para que el proyecto compile sin problemas. La configuración incluye la clonación del repositorio, la configuración de variables de entorno, y la verificación de que todas las dependencias estén disponibles.

```bash
cd ~
git clone https://github.com/raspberrypi/pico-sdk.git
cd pico-sdk
git submodule update --init
```

La clonación del SDK incluye la descarga de todos los submódulos necesarios, que contienen bibliotecas adicionales y herramientas específicas para el RP2040. Este proceso puede tomar varios minutos dependiendo de la velocidad de la conexión a internet.

```bash
echo 'export PICO_SDK_PATH=~/pico-sdk' >> ~/.bashrc
source ~/.bashrc
```

La configuración de la variable de entorno PICO_SDK_PATH es crítica porque el sistema de compilación la utiliza para localizar las bibliotecas y herramientas del SDK. Esta variable debe estar disponible en todas las sesiones de terminal, por lo que se agrega al archivo .bashrc.

### Clonación del Código del Build HAT

Aunque no es estrictamente necesario para la compilación del firmware personalizado, tener acceso al código fuente oficial del Build HAT puede ser valioso como referencia y para comprender mejor el hardware y sus capacidades.

```bash
cd ~
git clone https://github.com/raspberrypi/build-hat.git
```

Este repositorio contiene el firmware oficial, documentación técnica, y ejemplos que pueden ser útiles durante el desarrollo. También proporciona información sobre la configuración de pines y las capacidades específicas del hardware.

## Configuración del Picoprobe

### Preparación del Hardware

La conversión de una Raspberry Pi Pico estándar en un Picoprobe es un proceso que requiere atención cuidadosa a los detalles. El Picoprobe es esencialmente un firmware especializado que convierte la Pico en un dispositivo de depuración compatible con OpenOCD, proporcionando capacidades de depuración SWD y UART.

El proceso comienza con la descarga del firmware oficial del Picoprobe desde el repositorio de Raspberry Pi. Es importante utilizar la versión más reciente del firmware para garantizar compatibilidad y estabilidad. El firmware está disponible como un archivo .uf2 que puede ser cargado directamente en la Pico.

```bash
cd ~/Downloads
wget https://github.com/raspberrypi/picoprobe/releases/latest/download/picoprobe.uf2
```

### Instalación del Firmware Picoprobe

La instalación del firmware Picoprobe en la Raspberry Pi Pico es un proceso straightforward pero que requiere seguir los pasos exactos para evitar problemas.

Conecte la Raspberry Pi Pico que será convertida en Picoprobe a su Raspberry Pi host mientras mantiene presionado el botón BOOTSEL en la Pico. Esto hace que la Pico aparezca como un dispositivo de almacenamiento masivo USB, permitiendo la carga directa del firmware.

```bash
# La Pico aparecerá como /media/pi/RPI-RP2 o similar
cp ~/Downloads/picoprobe.uf2 /media/pi/RPI-RP2/
```

Una vez que el archivo .uf2 es copiado al dispositivo, la Pico se reiniciará automáticamente con el nuevo firmware Picoprobe. El dispositivo ya no aparecerá como un dispositivo de almacenamiento, sino como un dispositivo de depuración que puede ser utilizado por OpenOCD.

### Verificación del Picoprobe

Después de la instalación del firmware, es importante verificar que el Picoprobe esté funcionando correctamente. Esto se puede hacer verificando que el dispositivo sea reconocido por el sistema y que OpenOCD pueda comunicarse con él.

```bash
lsusb | grep "Raspberry Pi"
```

El comando debe mostrar el Picoprobe como un dispositivo conectado. Si el dispositivo no aparece, puede ser necesario verificar las conexiones USB o repetir el proceso de instalación del firmware.

```bash
openocd -f interface/picoprobe.cfg -f target/rp2040.cfg -c "init; exit"
```

Este comando de prueba intenta inicializar OpenOCD con el Picoprobe. Si el comando se ejecuta sin errores, el Picoprobe está funcionando correctamente y listo para ser utilizado.

## Conexiones Físicas Detalladas

### Conexión de Depuración SWD

La conexión de depuración SWD entre el Picoprobe y el Build HAT es crítica para el funcionamiento del sistema de depuración. Esta conexión debe realizarse con cuidado extremo, ya que errores en el cableado pueden causar daños al hardware o problemas difíciles de diagnosticar.

El Build HAT tiene un conector de depuración SWD de 3 pines que proporciona acceso a las señales de depuración del RP2040. Este conector está típicamente ubicado cerca del procesador principal y puede estar etiquetado como "DEBUG" o "SWD".

**Tabla de Conexiones SWD**

| Pin en Picoprobe | Función | Pin en Build HAT | Descripción |
|------------------|---------|------------------|-------------|
| GND | Tierra | GND (Pin 1) | Referencia común de tierra |
| GP2 | SWCLK | SWCLK (Pin 2) | Señal de reloj de depuración |
| GP3 | SWDIO | SWDIO (Pin 3) | Señal de datos bidireccional |

La conexión de tierra (GND) es fundamental y debe realizarse primero. Esta conexión proporciona la referencia común necesaria para que las señales digitales funcionen correctamente. Sin una conexión de tierra sólida, las señales de depuración pueden ser inestables o no funcionar en absoluto.

La señal SWCLK (Serial Wire Clock) es generada por el Picoprobe y proporciona la sincronización para la comunicación de depuración. Esta señal debe conectarse al pin SWCLK del Build HAT utilizando un cable de buena calidad para minimizar la interferencia y garantizar la integridad de la señal.

La señal SWDIO (Serial Wire Data Input/Output) es una línea bidireccional que transporta tanto comandos como datos entre el Picoprobe y el RP2040. Esta conexión es particularmente crítica y debe realizarse con un cable de alta calidad y la longitud más corta posible.

### Conexión UART para Depuración

Además de la conexión SWD, es recomendable establecer una conexión UART entre el Picoprobe y el Build HAT para proporcionar una salida de depuración adicional. Esta conexión permite ver mensajes de printf y otra salida de depuración directamente desde el firmware.

**Tabla de Conexiones UART**

| Pin en Picoprobe | Función | Pin en Build HAT | Descripción |
|------------------|---------|------------------|-------------|
| GP4 | UART TX | GP1 (UART RX) | Transmisión de datos del Picoprobe |
| GP5 | UART RX | GP0 (UART TX) | Recepción de datos al Picoprobe |

Esta conexión UART es opcional pero altamente recomendada, especialmente durante las fases iniciales de desarrollo cuando la salida de depuración es crítica para diagnosticar problemas.

### Conexión del Sensor IMU

La conexión del sensor Grove al Build HAT debe realizarse utilizando el Puerto C, que está configurado para comunicación I2C. El Puerto C proporciona alimentación, tierra, y las señales I2C necesarias para la comunicación con el sensor.

**Configuración del Puerto C**

| Pin del Puerto C | Función | Conexión del Sensor | Descripción |
|------------------|---------|---------------------|-------------|
| Pin 1 | VCC (3.3V) | VCC del Grove | Alimentación del sensor |
| Pin 2 | GND | GND del Grove | Tierra del sensor |
| Pin 3 | GP2 (SDA) | SDA del Grove | Datos I2C |
| Pin 4 | GP3 (SCL) | SCL del Grove | Reloj I2C |

La conexión del sensor es relativamente straightforward utilizando un cable Grove estándar. Sin embargo, es importante verificar que el cable esté en buenas condiciones y que las conexiones sean sólidas, ya que problemas de conectividad pueden causar errores intermitentes difíciles de diagnosticar.

**Conexión de Interrupción**

Adicionalmente a las conexiones I2C estándar, el sensor requiere una conexión de interrupción para el funcionamiento óptimo del driver. Esta conexión debe realizarse manualmente conectando el pin INT1 del sensor al pin GP4 del Build HAT.

| Sensor Pin | Build HAT Pin | Función |
|------------|---------------|---------|
| INT1 | GP4 | Señal de interrupción |

Esta conexión permite que el sensor notifique al firmware cuando nuevos datos están disponibles, eliminando la necesidad de polling continuo y mejorando la eficiencia del sistema.

### Conexión del Motor LEGO

La conexión del motor LEGO al Build HAT se realiza a través del Puerto A, que está configurado para comunicación UART. Los motores LEGO Technic compatibles con LWP3 utilizan un conector especializado que se conecta directamente al puerto.

**Configuración del Puerto A**

| Pin del Puerto A | Función | Descripción |
|------------------|---------|-------------|
| Pin 1 | VCC | Alimentación del motor (variable) |
| Pin 2 | GND | Tierra del motor |
| Pin 3 | GP0 (TX) | Transmisión de datos al motor |
| Pin 4 | GP1 (RX) | Recepción de datos del motor |

Los motores LEGO utilizan un protocolo de comunicación específico que incluye negociación de velocidad de comunicación y autenticación. El driver LWP3 desarrollado en este proyecto maneja automáticamente estos aspectos del protocolo.

## Verificación de Conexiones

### Pruebas de Conectividad Básica

Una vez que todas las conexiones físicas estén realizadas, es crucial verificar que estén funcionando correctamente antes de proceder con la compilación y carga del firmware. Esta verificación incluye pruebas de conectividad eléctrica, verificación de señales, y pruebas básicas de comunicación.

**Verificación de Alimentación**

Comience verificando que todas las conexiones de alimentación y tierra estén correctas. Utilice un multímetro para verificar que hay 3.3V en los pines de alimentación del sensor y que todas las conexiones de tierra tengan continuidad.

```bash
# Verificar que el Picoprobe esté conectado y reconocido
lsusb | grep "Raspberry Pi"

# Verificar que OpenOCD pueda conectarse al Build HAT
openocd -f interface/picoprobe.cfg -f target/rp2040.cfg -c "init; targets; exit"
```

**Verificación de Comunicación I2C**

Para verificar que el sensor esté conectado correctamente y respondiendo, puede utilizar herramientas de línea de comandos para escanear el bus I2C y verificar que el sensor esté presente en la dirección esperada.

```bash
# Instalar herramientas I2C si no están disponibles
sudo apt install -y i2c-tools

# Escanear el bus I2C (esto requiere que el Build HAT esté ejecutando firmware que habilite I2C)
i2cdetect -y 1
```

El sensor LSM6DS3 debe aparecer en la dirección 0x6A si está conectado correctamente y funcionando.

### Pruebas de Depuración

Antes de proceder con el desarrollo del firmware personalizado, es recomendable realizar pruebas básicas de depuración para verificar que todo el sistema de depuración esté funcionando correctamente.

```bash
# Iniciar OpenOCD en una terminal
openocd -f interface/picoprobe.cfg -f target/rp2040.cfg

# En otra terminal, conectarse con GDB
gdb-multiarch
(gdb) target extended-remote localhost:3333
(gdb) monitor reset init
(gdb) info registers
```

Si estas pruebas se ejecutan sin errores, el sistema de depuración está funcionando correctamente y listo para el desarrollo del firmware personalizado.

## Solución de Problemas Comunes

### Problemas de Conectividad

**Picoprobe No Reconocido**: Si el Picoprobe no es reconocido por el sistema, verifique que el firmware esté instalado correctamente. Puede ser necesario repetir el proceso de instalación del firmware o utilizar una Pico diferente.

**Error de Conexión SWD**: Si OpenOCD no puede conectarse al Build HAT, verifique todas las conexiones SWD. Asegúrese de que las conexiones estén sólidas y que no haya cortocircuitos. Verifique también que el Build HAT esté alimentado correctamente.

**Sensor No Detectado**: Si el sensor I2C no es detectado, verifique las conexiones del cable Grove y asegúrese de que el sensor esté recibiendo alimentación. Verifique también que no haya conflictos de dirección I2C.

### Problemas de Configuración

**Variables de Entorno**: Si el sistema de compilación no puede encontrar el Pico SDK, verifique que la variable PICO_SDK_PATH esté configurada correctamente y que apunte al directorio correcto.

**Permisos de Usuario**: Algunos problemas pueden estar relacionados con permisos de usuario para acceder a dispositivos USB. Puede ser necesario agregar el usuario al grupo dialout o configurar reglas udev específicas.

```bash
sudo usermod -a -G dialout $USER
# Cerrar sesión y volver a iniciar sesión para que los cambios tengan efecto
```

Esta configuración de hardware proporciona la base sólida necesaria para el desarrollo eficiente del firmware personalizado del Build HAT, permitiendo depuración profesional y desarrollo iterativo rápido.

