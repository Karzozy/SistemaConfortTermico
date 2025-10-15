🌡️ Sistema Embebido de Confort Térmico con Arduino Mega

Este proyecto implementa un sistema embebido inteligente que monitorea y regula el confort térmico en un entorno cerrado, combinando lectura de sensores ambientales, autenticación por RFID y teclado, y control automático de ventilación.
Su propósito es mantener condiciones agradables de temperatura y humedad, garantizando seguridad y eficiencia energética.

El sistema utiliza un sensor DHT para obtener temperatura y humedad, un módulo RFID RC522 para identificar usuarios registrados, y un teclado matricial para autenticación por contraseña. Según las condiciones medidas, el sistema activa un ventilador y un servomotor, además de mostrar la información y alertas en una pantalla LCD. Se emplea una máquina de estados finita (FSM) para gestionar el flujo lógico del sistema.

🚀 Objetivos

Medir temperatura y humedad en tiempo real.

Identificar usuarios mediante tarjeta RFID.

Solicitar autenticación mediante contraseña.

Activar ventiladores y servomotores para regular el ambiente.

Mostrar información en pantalla LCD.

Alertar visual y sonoramente ante condiciones fuera del rango.

Estructurar el sistema en una máquina de estados confiable y modular.


🔧 Componentes Principales

Componente / Descripción

🧠 Arduino Mega 2560	Microcontrolador principal

🌡️ DHT11 / DHT22	Sensor de temperatura y humedad

🖲️ RFID RC522	Identificación de usuarios con tarjeta

⌨️ Keypad 4x4	Ingreso de contraseña

🖥️ LCD 16x2	Interfaz para mostrar información

💡 LED RGB	Indicador visual del estado del sistema

🔊 Buzzer	Alerta sonora ante errores o bloqueos

💨 Ventilador + Relay	Control de enfriamiento

⚙️ Servomotor	Control de flujo de aire

🧠 Máquina de Estados (FSM)

El sistema se estructura en una máquina de estados finita que gestiona las distintas fases del control térmico:

Inicio: Inicializa componentes y espera autenticación del usuario.

Lectura: Obtiene temperatura y humedad del sensor DHT.

Verificación: Comprueba credenciales RFID y contraseña.

ControlVentilador: Activa o desactiva el ventilador según los umbrales definidos.

Alerta: Emite señales visuales y sonoras en caso de error o exceso térmico.

Bloqueo: Estado de seguridad tras múltiples intentos fallidos.

🔐 Autenticación

RFID: cada usuario autorizado tiene una tarjeta asociada.

Contraseña: se valida mediante el teclado matricial.

Si la tarjeta o la clave son incorrectas, se activa un temporizador de bloqueo.

El LED RGB y el buzzer indican los diferentes estados del proceso de autenticación.

📊 Librerías Utilizadas

DHT – Lectura del sensor de temperatura y humedad.

MFRC522 – Control del lector RFID.

Keypad – Manejo del teclado matricial 4x4.

LiquidCrystal – Visualización en pantalla LCD.

Servo – Control del servomotor.

SPI – Comunicación con el módulo RFID.

📝 Archivos Relevantes

ConfortTermico_Arq.ino: Código principal del sistema Arduino.

Doxyfile: Configuración para generar documentación técnica con Doxygen.

/docs/html: Carpeta que contiene la documentación HTML generada.

README.md: Documento descriptivo del proyecto.

⚠️ Advertencias y Recomendaciones

Asegurar una conexión GND común entre todos los módulos.

El ventilador debe alimentarse con fuente externa (12V).

Conectar el relay según las especificaciones NO/NC del módulo.

Los pines del buzzer y LED RGB deben respetar las configuraciones del código.

Se recomienda verificar la lectura del sensor DHT antes del despliegue final.



👨‍💻 Autores

David Santiago Arias Narváez

Kevin Yesid Castaño Herrera

Julian David Narváez Canchala

Santiago Maje Bonilla
