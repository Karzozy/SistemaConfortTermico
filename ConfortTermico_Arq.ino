/**
 * @file ConfortTermico_Arq.ino
 * @author Kevin Castaño, David Arias
 * @brief Sistema de confort térmico 
 * @version 1.0
 * @date 2025
 * 
 * @details
 * Sistema completo de control ambiental que incluye:
 * - Autenticación por RFID y teclado matricial
 * - Monitoreo de temperatura (DHT11 y sensor analógico)
 * - Medición de humedad ambiental
 * - Sensor de luz ambiental (LDR)
 * - Cálculo de índice PMV (Predicted Mean Vote) para confort térmico
 * - Sistema de alarmas múltiples con buzzer y LED RGB
 * - Control de actuadores (relé para ventilación, servo para persianas)
 * - Interfaz LCD 16x2 para visualización
 * - Gestión de usuarios con tarjetas RFID
 */

#include <LiquidCrystal.h>
#include <Keypad.h>
#include <SPI.h>
#include <MFRC522.h>
#include <DHT.h>
#include <Servo.h>

// ---------------- Pines ----------------
#define DHTPIN 7                   ///< Pin digital para sensor DHT11 (temperatura y humedad)
#define DHTTYPE DHT11              ///< Tipo de sensor DHT (DHT11)
#define TEMP_ANALOG_PIN A1         ///< Pin analógico para sensor adicional de temperatura
#define LDR_PIN A0                 ///< Pin analógico para sensor de luz ambiental (LDR)
#define RELAY_PIN 20               ///< Pin digital para relé de control de ventilación/calefacción
#define SERVO_PIN 13               ///< Pin digital para servo motor (control de persianas/ventilación)
#define RED_PIN 23                 ///< Pin digital para LED rojo (componente RGB)
#define GREEN_PIN 25               ///< Pin digital para LED verde (componente RGB)
#define BLUE_PIN 27                ///< Pin digital para LED azul (componente RGB)
#define BUZZER_PIN 10              ///< Pin digital para buzzer de alarmas sonoras
#define SS_PIN 53                  ///< Pin Slave Select para módulo RFID MFRC522
#define RST_PIN 49                 ///< Pin Reset para módulo RFID MFRC522

// ---------------- Objetos ----------------
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);  ///< Objeto para control de pantalla LCD 16x2

/**
 * @brief Configuración del teclado matricial 4x4
 * 
 * Distribución de teclas:
 * [1] [2] [3] [A]
 * [4] [5] [6] [B] 
 * [7] [8] [9] [C]
 * [*] [0] [#] [D]
 */
const byte ROWS = 4;               ///< Número de filas del teclado matricial
const byte COLS = 4;               ///< Número de columnas del teclado matricial
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {36, 34, 32, 30};  ///< Pines de Arduino conectados a las filas del teclado
byte colPins[COLS] = {28, 26, 24, 22};  ///< Pines de Arduino conectados a las columnas del teclado
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);  ///< Objeto del teclado matricial

MFRC522 mfrc522(SS_PIN, RST_PIN);  ///< Objeto lector RFID MFRC522
DHT dht(DHTPIN, DHTTYPE);          ///< Objeto sensor DHT11 (temperatura y humedad)
Servo servo;                       ///< Objeto servo motor para control de actuador

// ---------------- Estructuras ----------------

/**
 * @struct Usuario
 * @brief Estructura para almacenar datos de usuarios autorizados en el sistema
 */
struct Usuario {
  String nombre;     ///< Nombre identificativo del usuario
  String tag;        ///< ID único de la tarjeta RFID en formato hexadecimal
  String clave;      ///< Clave de acceso de 4 dígitos para autenticación
};

/**
 * @brief Base de datos de usuarios autorizados en el sistema
 * 
 * Usuarios pre-registrados con sus respectivas tarjetas RFID y claves de acceso.
 */
Usuario usuarios[2] = {
  {"Kevin", "532E7C2E", "1234"},
  {"Karzo", "0A320673", "5678"}
};

int totalUsuarios = 2;              ///< Número total de usuarios registrados en el sistema
Usuario* usuarioActivo = nullptr;   ///< Puntero al usuario actualmente autenticado (nullptr si no hay usuario activo)
float pmv = 0.0;                    ///< Valor actual del índice PMV (Predicted Mean Vote) de confort térmico
int intentosFallidos = 0;           ///< Contador de intentos fallidos de autenticación consecutivos

// ---------------- Parámetros de alarma ----------------
const float PMV_ALARM_THRESHOLD = 0.3;  ///< Umbral de PMV para activar la alarma térmica
bool alarmActive = false;               ///< Estado de la alarma (true = activa, false = inactiva)
bool alarmSilenced = false;             ///< Estado de silenciado temporal de la alarma
unsigned long alarmSilenceUntil = 0;    ///< Tiempo (millis) hasta que la alarma se reactive después de silenciar
unsigned long lastAlarmToggle = 0;      ///< Último tiempo de alternancia para parpadeo de alarma
const unsigned long alarmInterval = 500; ///< Intervalo en milisegundos para parpadeo de indicadores de alarma
bool alarmToggleState = false;          ///< Estado actual de alternancia para efectos visuales/sonoros

// ---------------- Prototipos de funciones ----------------
void setColor(bool r, bool g, bool b);
void beep(int n);
String leerClave();
String leerTag();
String leerTexto(String prompt);
float calcularPMV(float tDHT, float tAnalog, int luz);
void setActuador(float pmv);
void registrarUsuario();
float leerTempAnalogica();
void bloqueoSistema();
void checkAlarm(float pmv);
void alarmHandler();
void triggerAlarm();
void stopAlarm();

// ---------------- Estados del sistema ----------------

/**
 * @enum Estado
 * @brief Estados principales de la máquina de estados del sistema
 */
enum Estado { 
  LOGIN,     ///< Estado de autenticación (esperando RFID y clave)
  CONFORT    ///< Estado de monitoreo ambiental y control térmico
};

Estado estado = LOGIN;  ///< Estado actual del sistema

// ---------------- Setup ----------------

/**
 * @brief Función de configuración inicial del Arduino
 * 
 * Se ejecuta una vez al encender o reiniciar el dispositivo.
 * Configura todos los periféricos y establece el estado inicial del sistema.
 */
void setup() {
  Serial.begin(9600);              // Inicializar comunicación serial para debugging
  SPI.begin();                     // Inicializar bus SPI para comunicación con RFID
  mfrc522.PCD_Init();              // Inicializar lector RFID MFRC522
  dht.begin();                     // Inicializar sensor DHT11
  servo.attach(SERVO_PIN);         // Vincular servo al pin correspondiente

  // Configurar pines de salida
  pinMode(RELAY_PIN, OUTPUT);      // Pin del relé como salida
  pinMode(RED_PIN, OUTPUT);        // Pin LED rojo como salida
  pinMode(GREEN_PIN, OUTPUT);      // Pin LED verde como salida
  pinMode(BLUE_PIN, OUTPUT);       // Pin LED azul como salida
  pinMode(BUZZER_PIN, OUTPUT);     // Pin del buzzer como salida

  // Estado inicial del sistema
  digitalWrite(RELAY_PIN, LOW);    // Relé desactivado inicialmente
  setColor(false, false, true);    // LED azul indicando "esperando acción"
  
  lcd.begin(16, 2);                // Inicializar LCD 16 columnas x 2 filas
  lcd.print("Sistema RFID");       // Mensaje de bienvenida
  delay(1500);                     // Espera para visualización
  lcd.clear();                     // Limpiar pantalla para siguiente estado
}

// ---------------- Loop principal ----------------

/**
 * @brief Bucle principal del programa
 * 
 * Se ejecuta continuamente después de setup().
 * Implementa la máquina de estados principal del sistema.
 */
void loop() {
  switch (estado) {
    case LOGIN: {
      estadoLogin();               // Manejar estado de autenticación
    } break;

    case CONFORT: {
      estadoConfort();             // Manejar estado de monitoreo ambiental
    } break;
  }
}

/**
 * @brief Maneja el estado de autenticación (LOGIN)
 * 
 * Gestiona la lectura de tarjetas RFID, validación de usuarios
 * y control de acceso al sistema. Incluye protección contra
 * intentos fallidos repetidos.
 */
void estadoLogin() {
  setColor(false, false, true);    // LED azul - esperando acción de usuario
  lcd.clear();
  lcd.print("Acerque su tag");     // Solicitar tarjeta RFID

  String tag = leerTag();          // Leer tarjeta RFID
  if (tag != "") {
    // Buscar usuario en la base de datos
    for (int i = 0; i < totalUsuarios; i++) {
      if (usuarios[i].tag == tag) {
        usuarioActivo = &usuarios[i];  // Usuario encontrado
        lcd.clear();
        lcd.print("Hola ");
        lcd.print(usuarioActivo->nombre);  // Saludar al usuario
        delay(1000);

        lcd.clear();
        lcd.print("Clave:");       // Solicitar clave de acceso
        String clave = leerClave(); // Leer clave del teclado

        if (clave == usuarioActivo->clave) {
          // Autenticación exitosa
          intentosFallidos = 0;    // Reiniciar contador de intentos fallidos
          setColor(false, true, false); // LED verde - acceso concedido
          lcd.clear();
          lcd.print("Acceso OK");
          delay(1500);
          estado = CONFORT;        // Cambiar a estado de monitoreo
        } else {
          // Clave incorrecta
          intentosFallidos++;      // Incrementar contador de intentos fallidos
          setColor(true, false, false); // LED rojo - acceso denegado
          lcd.clear();
          lcd.print("Clave Erronea");
          delay(1500);
          if (intentosFallidos >= 3) {
            bloqueoSistema();      // Bloquear sistema por seguridad
          }
          estado = LOGIN;          // Permanecer en estado de login
        }
        return;
      }
    }
    // Tarjeta no registrada
    setColor(true, false, false);  // LED rojo - tag no registrado
    lcd.clear();
    lcd.print("Tag no reg.");
    delay(1500);
    estado = LOGIN;                // Permanecer en estado de login
  }
}

/**
 * @brief Maneja el estado de monitoreo ambiental (CONFORT)
 * 
 * Realiza lecturas de sensores, cálculo de PMV, control de actuadores
 * y gestión de alarmas térmicas.
 */
void estadoConfort() {
  // Leer valores de sensores
  float tDHT = dht.readTemperature();    // Temperatura del DHT11 (°C)
  float h = dht.readHumidity();          // Humedad relativa del DHT11 (%)
  float tAnalog = leerTempAnalogica();   // Temperatura del sensor analógico (°C)
  int luz = analogRead(LDR_PIN);         // Nivel de luz ambiental (0-1023)

  // Calcular índice de confort térmico
  pmv = calcularPMV(tDHT, tAnalog, luz);
  
  // Controlar actuadores según PMV
  setActuador(pmv);

  // Verificar y manejar alarmas
  checkAlarm(pmv);
  if (alarmActive) {
    alarmHandler();               // Manejar alarma activa
  }

  if (!alarmActive) {
    // Mostrar información normal del sistema
    lcd.clear();
    lcd.setCursor(0,0);
    if (usuarioActivo) lcd.print(usuarioActivo->nombre);
    else lcd.print("Usuario");
    lcd.print(" PMV:");
    lcd.print(pmv, 2);           // Mostrar PMV con 2 decimales

    lcd.setCursor(0,1);
    lcd.print("T1:");
    lcd.print(tDHT,1);           // Temperatura DHT
    lcd.print(" T2:");
    lcd.print(tAnalog,1);        // Temperatura analógica
    delay(2500);

    lcd.clear();
    lcd.print("H:");
    lcd.print(h,0);              // Humedad (sin decimales)
    lcd.print("% L:");
    lcd.print(luz);              // Nivel de luz
    delay(2500);
  } else {
    // Manejar interfaz durante alarma
    char k = keypad.getKey();
    if (k == '*') {
      stopAlarm();               // Silenciar alarma
      alarmSilenced = true;
      alarmSilenceUntil = millis() + 60000;  // Silenciar por 60 segundos
    }
    if (alarmSilenced && millis() > alarmSilenceUntil) {
      alarmSilenced = false;     // Reactivar alarma después del tiempo
    }
    delay(200);
  }
}

// ---------------- Funciones auxiliares ----------------

/**
 * @brief Controla el color del LED RGB
 * 
 * @param r Estado del color rojo (true = encendido, false = apagado)
 * @param g Estado del color verde (true = encendido, false = apagado)
 * @param b Estado del color azul (true = encendido, false = apagado)
 */
void setColor(bool r, bool g, bool b) {
  digitalWrite(RED_PIN,   r ? HIGH : LOW);
  digitalWrite(GREEN_PIN, g ? HIGH : LOW);
  digitalWrite(BLUE_PIN,  b ? HIGH : LOW);
}

/**
 * @brief Genera sonidos de beep con el buzzer
 * 
 * @param n Número de beeps a generar
 */
void beep(int n) {
  for (int i = 0; i < n; i++) {
    tone(BUZZER_PIN, 1000, 200);  // Beep de 1000Hz por 200ms
    delay(250);                   // Pausa entre beeps
  }
}

/**
 * @brief Lee una clave de 4 dígitos del teclado matricial
 * 
 * @return String La clave ingresada por el usuario
 * 
 * @note Muestra asteriscos en lugar de los dígitos reales
 * @note Tecla '#' confirma, tecla '*' borra la entrada
 */
String leerClave() {
  String clave = "";
  lcd.setCursor(0,1);
  while (true) {
    char key = keypad.getKey();
    if (key) {
      if (key == '#') break;      // Tecla # confirma la clave
      if (key == '*') {
        clave = "";               // Tecla * borra la entrada
        lcd.setCursor(0,1);
        lcd.print("                ");  // Limpiar línea
        lcd.setCursor(0,1);
      } else if (clave.length() < 4) {
        clave += key;             // Agregar dígito a la clave
        lcd.print('*');           // Mostrar asterisco por seguridad
      }
    }
  }
  return clave;
}

/**
 * @brief Lee el UID de una tarjeta RFID presente
 * 
 * @return String El UID de la tarjeta en formato hexadecimal, o string vacío si no hay tarjeta
 */
String leerTag() {
  if (!mfrc522.PICC_IsNewCardPresent()) return "";  // Verificar si hay tarjeta presente
  if (!mfrc522.PICC_ReadCardSerial()) return "";    // Leer tarjeta
  
  String content = "";
  // Construir UID en formato hexadecimal
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    content.concat(String(mfrc522.uid.uidByte[i], HEX));
  }
  content.toUpperCase();          // Convertir a mayúsculas
  return content;
}

/**
 * @brief Lee la temperatura del sensor analógico
 * 
 * @return float Temperatura en grados Celsius
 * 
 * @note Asume sensor con salida 10mV/°C y referencia de 5V
 */
float leerTempAnalogica() {
  int valor = analogRead(TEMP_ANALOG_PIN);    // Leer valor ADC (0-1023)
  float voltaje = valor * (5.0 / 1023.0);     // Convertir a voltaje (0-5V)
  return voltaje * 10.0;                      // Convertir a temperatura (10mV/°C)
}

/**
 * @brief Calcula el índice PMV (Predicted Mean Vote) de confort térmico
 * 
 * @param tDHT Temperatura del sensor DHT11 (°C)
 * @param tAnalog Temperatura del sensor analógico (°C)
 * @param luz Nivel de luz ambiental (0-1023)
 * @return float Valor del índice PMV
 * 
 * @note PMV positivo indica ambiente cálido, negativo indica ambiente frío
 * @note Valores entre -0.5 y +0.5 generalmente indican confort térmico
 */
float calcularPMV(float tDHT, float tAnalog, int luz) {
  float tProm = (tDHT + tAnalog) / 2.0;              // Temperatura promedio
  float factorLuz = map(luz, 0, 1023, -1, 1);        // Factor de influencia de la luz
  return 0.3 * (tProm - 24) + 0.05 * factorLuz;      // Fórmula simplificada de PMV
}

/**
 * @brief Controla los actuadores según el valor de PMV
 * 
 * @param pmv Valor del índice PMV de confort térmico
 * 
 * @note PMV > 0.5: Activa ventilación (relé HIGH), servo en 0°, LED rojo
 * @note PMV < -0.5: Desactiva ventilación, servo en 180°, LED azul  
 * @note PMV entre -0.5 y 0.5: Estado neutral, LED verde
 */
void setActuador(float pmv) {
  if (pmv > 0.5) {
    // Ambiente muy cálido - activar enfriamiento
    digitalWrite(RELAY_PIN, HIGH);  // Encender ventilación/refrigeración
    servo.write(0);                 // Posición servo para máximo flujo de aire
    setColor(true, false, false);   // LED rojo - alerta de calor
  } else if (pmv < -0.5) {
    // Ambiente muy frío - desactivar enfriamiento
    digitalWrite(RELAY_PIN, LOW);   // Apagar ventilación
    servo.write(180);               // Posición servo para mínimo flujo de aire
    setColor(false, false, true);   // LED azul - alerta de frío
  } else {
    // Ambiente en rango de confort
    digitalWrite(RELAY_PIN, LOW);   // Ventilación apagada
    servo.write(90);                // Posición neutral del servo
    setColor(false, true, false);   // LED verde - condiciones óptimas
  }
}

/**
 * @brief Registra un nuevo usuario en el sistema
 * 
 * Guía al usuario through el proceso de registro:
 * 1. Lectura de tarjeta RFID
 * 2. Ingreso de nombre
 * 3. Configuración de clave
 */
void registrarUsuario() {
  lcd.clear();
  lcd.print("Acerque su tag");     // Solicitar nueva tarjeta
  String tag = "";
  while (tag == "") tag = leerTag();  // Esperar hasta leer tarjeta válida

  String nombre = leerTexto("Nombre:");  // Solicitar nombre del usuario
  String clave = leerClave();            // Solicitar clave del usuario

  // Guardar nuevo usuario en el arreglo
  usuarios[totalUsuarios].tag = tag;
  usuarios[totalUsuarios].nombre = nombre;
  usuarios[totalUsuarios].clave = clave;
  totalUsuarios++;                 // Incrementar contador de usuarios

  lcd.clear();
  lcd.print("Usuario Guardado");   // Confirmar registro exitoso
  delay(1500);
}

/**
 * @brief Lee texto ingresado por el usuario desde el teclado
 * 
 * @param prompt Mensaje a mostrar para solicitar el texto
 * @return String Texto ingresado por el usuario
 * 
 * @note Tecla '#' confirma, tecla '*' borra la entrada
 */
String leerTexto(String prompt) {
  lcd.clear();
  lcd.print(prompt);               // Mostrar prompt al usuario
  lcd.setCursor(0,1);
  String texto = "";
  while (true) {
    char key = keypad.getKey();
    if (key) {
      if (key == '#') break;       // Tecla # confirma el texto
      if (key == '*') {
        texto = "";                // Tecla * borra el texto
        lcd.setCursor(0,1);
        lcd.print("                ");  // Limpiar línea
        lcd.setCursor(0,1);
      } else {
        texto += key;              // Agregar carácter al texto
        lcd.print(key);            // Mostrar carácter en pantalla
      }
    }
  }
  return texto;
}

/**
 * @brief Bloquea el sistema por seguridad después de múltiples intentos fallidos
 * 
 * Activa alarma sonora y visual, impidiendo el acceso temporalmente.
 * Requiere reinicio manual del sistema para recuperar funcionalidad.
 */
void bloqueoSistema() {
  lcd.clear();
  lcd.print("!! BLOQUEADO !!");    // Mensaje de bloqueo
  setColor(true, false, false);    // LED rojo - sistema bloqueado
  
  // Alarma sonora de bloqueo
  for (int i = 0; i < 10; i++) {
    tone(BUZZER_PIN, 1000, 300);   // Beep de bloqueo
    delay(500);                    // Pausa entre beeps
  }
  
  intentosFallidos = 0;            // Reiniciar contador de intentos
  noTone(BUZZER_PIN);              // Asegurar que el buzzer se apague
  lcd.clear();
  lcd.print("Reinicie acceso");    // Instrucciones para desbloqueo
  delay(2000);
}

// ---------------- Funciones de alarma ----------------

/**
 * @brief Verifica si se debe activar la alarma basado en el valor de PMV
 * 
 * @param pmvVal Valor actual del índice PMV
 * 
 * @note Considera el estado de silenciado temporal
 */
void checkAlarm(float pmvVal) {
  // Verificar si la alarma está temporalmente silenciada
  if (alarmSilenced && millis() < alarmSilenceUntil) {
    return;  // No activar alarma durante periodo de silencio
  } else {
    alarmSilenced = false;  // Reactivar alarma después del tiempo
  }

  // Activar o desactivar alarma según umbral
  if (pmvVal > PMV_ALARM_THRESHOLD) {
    if (!alarmActive) triggerAlarm();  // Activar si no está activa
  } else {
    if (alarmActive) stopAlarm();      // Desactivar si está activa
  }
}

/**
 * @brief Activa la alarma térmica del sistema
 * 
 * Inicia secuencia de alerta visual y sonora cuando
 * se detectan condiciones térmicas fuera de rango seguro.
 */
void triggerAlarm() {
  alarmActive = true;              // Marcar alarma como activa
  alarmToggleState = false;        // Inicializar estado de parpadeo
  lastAlarmToggle = millis();      // Registrar tiempo de inicio
  setColor(true, false, false);    // LED rojo - indicador de alarma
  tone(BUZZER_PIN, 2000);          // Activar buzzer continuo
  lcd.clear();
  lcd.print("!! ALARMA PMV !!");   // Mensaje de alarma en LCD
}

/**
 * @brief Desactiva la alarma térmica del sistema
 * 
 * Detiene todas las señales de alerta y restaura
 * el estado normal de indicadores.
 */
void stopAlarm() {
  alarmActive = false;             // Marcar alarma como inactiva
  alarmToggleState = false;        // Resetear estado de parpadeo
  noTone(BUZZER_PIN);              // Apagar buzzer
  setColor(false, true, false);    // LED verde - condiciones normales
  lcd.clear();
  lcd.print("Alarma Silenciada");  // Mensaje de confirmación
  delay(800);                      // Breve muestra del mensaje
}

/**
 * @brief Maneja la secuencia de alarma activa
 * 
 * Implementa parpadeo de indicadores y alternancia
 * entre mensajes durante el estado de alarma.
 */
void alarmHandler() {
  unsigned long now = millis();
  // Verificar si es tiempo de alternar estados
  if (now - lastAlarmToggle >= alarmInterval) {
    lastAlarmToggle = now;
    alarmToggleState = !alarmToggleState;  // Alternar estado
    
    if (alarmToggleState) {
      // Estado ON - Alarma visible/sonora
      setColor(true, false, false);  // LED rojo encendido
      tone(BUZZER_PIN, 2000);        // Buzzer activo
      lcd.clear();
      lcd.print("!! ALARMA PMV !!"); // Mensaje de alerta
      lcd.setCursor(0,1);
      lcd.print("PMV:");
      lcd.print(pmv, 2);             // Mostrar valor de PMV actual
    } else {
      // Estado OFF - Mostrar instrucciones
      setColor(false, false, false); // LED apagado
      noTone(BUZZER_PIN);            // Buzzer silenciado
      lcd.clear();
      lcd.print("Presione * para");  // Instrucciones de silenciado
      lcd.setCursor(0,1);
      lcd.print("silenciar 60s");
    }
  }
}
