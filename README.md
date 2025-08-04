# Firmware Personalizado para Raspberry Pi Build HAT

**Autor**: Manus AI  
**Versión**: 1.0.0  
**Fecha**: Enero 2025

## Descripción General

Este repositorio contiene el código fuente completo y la documentación técnica para desarrollar un firmware personalizado para el Raspberry Pi Build HAT, ejecutándose en el microcontrolador RP2040. El proyecto está específicamente diseñado para ser compilado y depurado desde una Raspberry Pi 5 como host de desarrollo, implementando un flujo de trabajo avanzado de carga en RAM para acelerar significativamente el ciclo de desarrollo y depuración.

El firmware implementa una arquitectura dual-core optimizada que aprovecha al máximo las capacidades del RP2040, separando las responsabilidades entre lógica de aplicación de alto nivel y operaciones de tiempo real críticas. Esta separación permite un rendimiento superior en aplicaciones que requieren respuesta inmediata a eventos de sensores y control preciso de actuadores.

## Características Principales

### Arquitectura Dual-Core Avanzada

El firmware utiliza una arquitectura dual-core sofisticada que maximiza el rendimiento del RP2040 mediante la distribución inteligente de tareas entre los dos núcleos ARM Cortex-M0+. Esta arquitectura no solo mejora el rendimiento general del sistema, sino que también garantiza que las operaciones críticas en tiempo real no se vean comprometidas por la carga de procesamiento de las tareas de alto nivel.

**Core 0 - Lógica Principal y Comunicación Host**: El primer núcleo se encarga de toda la lógica de aplicación de alto nivel, incluyendo la gestión de la comunicación UART con la Raspberry Pi principal a través del protocolo estándar del Build HAT. Este núcleo procesa comandos del host, toma decisiones de control basadas en los datos de sensores, y coordina las operaciones generales del sistema. También maneja la interfaz de usuario, el logging de eventos, y cualquier operación que no requiera timing crítico estricto.

**Core 1 - Operaciones de Tiempo Real**: El segundo núcleo está dedicado exclusivamente a las tareas que demandan respuesta en tiempo real determinístico. Esto incluye la gestión completa del sensor IMU mediante interrupciones, el procesamiento inmediato de datos de aceleración y giroscopio, y la comunicación UART de baja latencia con los motores LEGO utilizando el protocolo LWP3. Esta dedicación exclusiva garantiza que las operaciones críticas mantengan su timing independientemente de la carga del sistema principal.

### Soporte Completo para Sensor IMU

El firmware incluye un driver completo y optimizado para el sensor Grove 6-Axis Accelerometer & Gyroscope basado en el chip LSM6DS3. Este driver no es simplemente una implementación básica, sino una solución robusta que aprovecha todas las capacidades avanzadas del sensor para proporcionar datos precisos y confiables.

**Configuración Avanzada del Sensor**: El driver configura el LSM6DS3 para operación óptima con una frecuencia de muestreo de 104 Hz tanto para el acelerómetro como para el giroscopio. El rango de escala completa se establece en ±4g para mediciones de aceleración y ±2000 dps para mediciones de velocidad angular, proporcionando un equilibrio ideal entre sensibilidad y rango dinámico para aplicaciones robóticas.

**Manejo de Interrupciones Optimizado**: La implementación utiliza la línea de interrupción INT1 del sensor, conectada al pin GP4 del Build HAT, para detectar cuando nuevos datos están disponibles. Esto elimina la necesidad de polling continuo, reduciendo significativamente el uso de CPU y mejorando la eficiencia energética del sistema. La rutina de servicio de interrupción está optimizada para mínima latencia y máximo throughput de datos.

**Conectividad I2C Robusta**: El sensor se conecta al Puerto C del Build HAT a través del bus I2C1, utilizando los pines GP2 (SDA) y GP3 (SCL). La implementación incluye manejo robusto de errores, recuperación automática de fallos de comunicación, y configuración automática de pull-ups para garantizar comunicación confiable en diversas condiciones ambientales.

### Control Avanzado de Motores LEGO

El firmware implementa un controlador completo para motores LEGO Technic que utiliza el protocolo LWP3 (LEGO Wireless Protocol 3.0), proporcionando compatibilidad total con el ecosistema LEGO SPIKE Prime y MINDSTORMS. Esta implementación va más allá de un control básico, ofreciendo capacidades avanzadas de control de movimiento.

**Protocolo LWP3 Completo**: La implementación del protocolo LWP3 incluye todas las funciones esenciales para el control de motores, incluyendo arranque y parada, control de velocidad variable, control de posición absoluta y relativa, y lectura de estado del motor en tiempo real. El protocolo maneja automáticamente el handshake inicial, la negociación de velocidad de comunicación, y el mantenimiento de la conexión.

**Comunicación UART Optimizada**: Los motores se conectan al Puerto A del Build HAT a través de UART0, utilizando los pines GP0 (TX) y GP1 (RX). La implementación maneja automáticamente la configuración inicial a 2400 baudios para el handshake, seguida de un cambio automático a velocidades superiores para la operación normal, maximizando el throughput de datos mientras mantiene la compatibilidad.

**Construcción Automática de Paquetes**: El controlador incluye funciones para la construcción automática de paquetes de comando LWP3 válidos, incluyendo el cálculo correcto del checksum, la gestión de secuencias de comando, y el manejo de respuestas del motor. Esto simplifica significativamente el desarrollo de aplicaciones que requieren control preciso de motores.

### Flujo de Depuración Profesional

Una de las características más distintivas de este proyecto es su flujo de depuración avanzado que utiliza herramientas profesionales de desarrollo de sistemas embebidos. Este flujo está diseñado para maximizar la productividad del desarrollador y minimizar el tiempo entre iteraciones de código.

**Carga Directa en RAM**: El firmware se carga directamente en la RAM del Build HAT utilizando un Picoprobe y OpenOCD, eliminando completamente la necesidad de flashear la memoria no volátil en cada iteración. Esto reduce el tiempo de carga de varios segundos a menos de un segundo, acelerando dramáticamente el ciclo de desarrollo.

**Depuración en Tiempo Real**: La configuración permite depuración completa en tiempo real utilizando GDB, incluyendo puntos de interrupción, ejecución paso a paso, inspección de variables y memoria, y análisis de stack traces. Esto proporciona capacidades de depuración equivalentes a las de sistemas de desarrollo profesionales.

**Integración con Herramientas Estándar**: El flujo utiliza herramientas estándar de la industria como OpenOCD y GDB, garantizando compatibilidad con IDEs modernos y herramientas de desarrollo avanzadas. Esto permite a los desarrolladores utilizar sus herramientas favoritas sin comprometer la funcionalidad.

## Requisitos del Sistema

### Hardware Necesario

El proyecto requiere una configuración específica de hardware que ha sido cuidadosamente seleccionada para proporcionar la mejor experiencia de desarrollo posible mientras mantiene la compatibilidad y confiabilidad.

**Host de Desarrollo**: Una Raspberry Pi 4B o superior (recomendado Raspberry Pi 5) ejecutando Raspberry Pi OS. El host debe tener al menos 4GB de RAM para manejar cómodamente la compilación de proyectos grandes y la ejecución simultánea de herramientas de desarrollo. Se recomienda una tarjeta microSD de al menos 32GB con clase 10 o superior para garantizar velocidades de I/O adecuadas.

**Placa Objetivo**: Raspberry Pi Build HAT como dispositivo objetivo donde se ejecutará el firmware personalizado. Esta placa debe estar en condiciones de funcionamiento y accesible para conexiones de depuración.

**Hardware de Depuración**: Una Raspberry Pi Pico adicional que será convertida en un Picoprobe. Esta Pico debe ser dedicada exclusivamente para depuración y no debe tener otros firmwares o aplicaciones instaladas.

**Periféricos de Prueba**: Módulo Grove - 6-Axis Accelerometer&Gyroscope (SKU 105020012) para pruebas del driver de sensor, y al menos un motor LEGO Technic compatible con LWP3 para pruebas del controlador de motor.

**Cables y Conectores**: Cables USB-C para conexiones de alimentación y datos, cables de puente (jumper wires) para conexiones de depuración SWD, y cables Grove para conexión del sensor.

### Software y Herramientas

El entorno de desarrollo requiere la instalación de varias herramientas especializadas que trabajan en conjunto para proporcionar un flujo de desarrollo completo y eficiente.

**Herramientas de Compilación**: El compilador gcc-arm-none-eabi es esencial para la compilación cruzada hacia la arquitectura ARM Cortex-M0+. CMake se utiliza para la gestión de la compilación y la configuración de dependencias. Git es necesario para el control de versiones y la clonación de repositorios de dependencias.

**Herramientas de Depuración**: OpenOCD proporciona la interfaz entre el hardware de depuración y las herramientas de software. GDB-multiarch permite la depuración interactiva del código ejecutándose en el RP2040. Estas herramientas trabajan en conjunto para proporcionar capacidades de depuración profesionales.

**SDK y Bibliotecas**: El Pico SDK es fundamental para el desarrollo en RP2040, proporcionando todas las bibliotecas de bajo nivel, drivers de hardware, y herramientas de compilación necesarias. El código fuente del Build HAT oficial sirve como referencia y base para el desarrollo del firmware personalizado.

## Guía de Inicio Rápido

### Paso 1: Preparación del Entorno

La preparación del entorno de desarrollo es un proceso crítico que debe realizarse cuidadosamente para garantizar que todas las herramientas funcionen correctamente en conjunto.

Comience clonando este repositorio en su Raspberry Pi host de desarrollo. Asegúrese de que el sistema esté actualizado y que tenga suficiente espacio libre en disco para la compilación. La instalación de las herramientas de desarrollo puede requerir varios gigabytes de espacio adicional.

Configure las variables de entorno necesarias, especialmente PICO_SDK_PATH, que debe apuntar a la ubicación donde ha clonado el Pico SDK. Esta variable es utilizada por el sistema de compilación para localizar las bibliotecas y herramientas necesarias.

### Paso 2: Configuración de Hardware

La configuración de hardware requiere atención cuidadosa a los detalles de conexión para garantizar que la depuración y los periféricos funcionen correctamente.

Siga las instrucciones detalladas en HARDWARE_SETUP.md para configurar el Picoprobe, conectar los periféricos, y establecer las conexiones de depuración. Verifique cada conexión cuidadosamente, ya que errores en el cableado pueden causar problemas difíciles de diagnosticar.

Pruebe la conectividad básica antes de proceder con la compilación y depuración. Esto incluye verificar que el Picoprobe sea reconocido por el sistema host y que los periféricos respondan correctamente.

### Paso 3: Compilación y Depuración

Una vez que el hardware esté configurado correctamente, puede proceder con la compilación y depuración del firmware.

Siga la guía detallada en DEBUG_WORKFLOW.md para compilar el firmware en modo de depuración y cargarlo en la RAM del Build HAT. Este proceso incluye la configuración de OpenOCD, la conexión con GDB, y la carga del código.

Verifique que el firmware se ejecute correctamente observando la salida de depuración y probando la funcionalidad básica de sensores y motores.

## Estructura del Proyecto

La estructura del proyecto está organizada de manera lógica para facilitar el desarrollo, mantenimiento, y comprensión del código.

```
buildhat_custom_firmware/
├── firmware/                    # Código fuente del firmware
│   ├── src/                    # Archivos fuente principales
│   │   ├── main.c              # Lógica principal y coordinación dual-core
│   │   ├── lsm6ds3.h           # Interfaz del driver del sensor LSM6DS3
│   │   ├── lsm6ds3.c           # Implementación del driver del sensor
│   │   ├── lwp3_motor.h        # Interfaz del controlador de motor LWP3
│   │   └── lwp3_motor.c        # Implementación del controlador de motor
│   └── CMakeLists.txt          # Configuración de compilación
├── docs/                       # Documentación adicional
├── .gitignore                  # Archivos a ignorar en control de versiones
├── README.md                   # Este archivo
├── HARDWARE_SETUP.md           # Guía detallada de configuración de hardware
└── DEBUG_WORKFLOW.md           # Guía detallada de compilación y depuración
```

## Contribuciones y Desarrollo

Este proyecto está diseñado para ser extensible y modificable según las necesidades específicas de cada aplicación. La arquitectura modular permite la adición fácil de nuevos drivers de sensores, controladores de actuadores, y funcionalidades de aplicación.

Para contribuir al proyecto, siga las mejores prácticas de desarrollo de sistemas embebidos, incluyendo documentación completa del código, pruebas exhaustivas de funcionalidad, y validación en hardware real.

## Licencia y Reconocimientos

Este proyecto se basa en el trabajo de la comunidad Raspberry Pi y utiliza el Pico SDK bajo su licencia correspondiente. El código del proyecto está disponible bajo licencia MIT, permitiendo uso libre en proyectos comerciales y no comerciales.

Los datasheets y documentación técnica del sensor LSM6DS3 y el protocolo LWP3 son propiedad de sus respectivos fabricantes y se utilizan únicamente con fines de desarrollo e implementación de compatibilidad.

