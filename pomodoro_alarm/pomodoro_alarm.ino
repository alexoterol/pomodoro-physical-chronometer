/*
  ALARMA POMODORO - Arduino Uno (version con matriz, musica y aviso de servo)
  =================================================================================
  Cambios respecto a la version anterior:
    - Se elimino el uso de String en la pantalla (causaba fragmentacion de
      memoria y que el tiempo dejara de mostrarse tras el primer segundo).
    - Ya no se llama lcd.clear() en cada actualizacion; cada linea se
      sobreescribe con relleno de espacios (mas estable y sin parpadeo).
    - La matriz LED ahora rota caracteres katakana simples mientras corre
      una sesion, en vez de mostrar el conteo de sesiones (ese conteo se
      sigue viendo en el LCD).
    - El buzzer toca una melodia corta tipo 8-bit al cambiar de fase.
    - El servo hace un aviso rapido (bandera se sacude) al quedar 1 minuto.
    - Pantalla de bienvenida y confirmacion visual/sonora al guardar config.

  Revision de logica de temporizador y visualizacion:
    - Nueva funcion entrarAFase(): unico lugar donde se fija la fase, su
      duracion, el servo y los LEDs. Antes ese bloque de 5 lineas estaba
      duplicado 3 veces (iniciarPomodoro y las 2 ramas de finalizarFase),
      lo que hacia facil que quedaran inconsistentes al modificar una sola.
    - moverServo() ahora recibe siempre la fase real (antes, al pasar a
      descanso, se llamaba literalmente moverServo(FASE_DESCANSO) incluso
      en el caso de descanso largo; funcionaba por coincidencia pero no
      reflejaba la intencion del codigo).
    - Nueva variable duracionFaseSegundos: guarda cuanto dura la fase en
      curso para poder calcular el progreso transcurrido.
    - La linea 2 del LCD ahora muestra una barra de progreso de 10
      segmentos ("[###-------] 2/4") en vez de solo el texto "Sesion 2/4",
      usando un caracter personalizado de bloque solido.
    - Se elimino el doble padding de nombreFase() (antes la cadena ya
      venia rellena a 8 caracteres y luego se volvia a rellenar con %-8s).

  Boton SELECT (version simplificada, sin salida por hold):
    - SELECT ya NO tiene funcion de "mantener presionado para salir al
      menu". Se elimino esa logica por completo a pedido: mientras hay
      una sesion en curso (EJECUTANDO o PAUSADO), SELECT solo pausa o
      reanuda. No existe ninguna forma de volver al menu principal desde
      una sesion activa; el temporizador se queda corriendo hasta que
      termine todo el ciclo Pomodoro.
    - SELECT usa el mismo antirrebote por estabilidad que UP/DOWN (un
      cambio de pin solo se acepta si se mantiene fijo DEBOUNCE_MS), asi
      que sigue siendo robusto contra ruido/rebotes.

  Componentes y pines (sin cambios de cableado):
    LCD 16x2 I2C (PCF8574T): SDA=A4, SCL=A5, direccion 0x27
    Botones (pull-up interno, SIN resistencia externa):
      SELECT = A0, UP = A1, DOWN = A2
    Buzzer: pin 7 (+), GND (-)
    Servo (bandera indicadora de fase): senal -> pin 9
    Matriz LED 8x8 (MAX7219): DIN=10, CLK=13, CS=8
    LED rojo (estudio): resistencia 220 ohm -> pin 4 -> GND
    LED verde (descanso): resistencia 220 ohm -> pin 5 -> GND

  Librerias necesarias: LiquidCrystal_I2C, Servo, LedControl, EEPROM
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <LedControl.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>

// Descomenta la siguiente linea para imprimir por el Monitor Serial
// (9600 baudios) el estado crudo de los 3 botones, una vez por segundo.
// Sirve para confirmar si el pin de SELECT esta leyendo LOW (1) sin que
// nadie lo toque, lo que indicaria un problema de cableado y no de codigo.
// #define DEBUG_BOTONES

// ---------- Pines ----------
#define PIN_SERVO 9

#define MATRIZ_DIN 10
#define MATRIZ_CLK 13
#define MATRIZ_CS  8

#define PIN_BUZZER 7

#define PIN_BTN_SELECT A0
#define PIN_BTN_UP     A1
#define PIN_BTN_DOWN   A2

#define PIN_LED_ROJO  4
#define PIN_LED_VERDE 5

// ---------- Objetos ----------
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servoBandera;
LedControl matriz(MATRIZ_DIN, MATRIZ_CLK, MATRIZ_CS, 1);

// ---------- Iconos personalizados del LCD (flechas + bloque de progreso) ----------
byte flechaArriba[8] = {B00100, B01110, B11111, B00100, B00100, B00100, B00100, B00000};
byte flechaAbajo[8]  = {B00100, B00100, B00100, B00100, B00100, B11111, B01110, B00100};
byte bloqueLleno[8]  = {B11111, B11111, B11111, B11111, B11111, B11111, B11111, B11111};
#define LCD_CHAR_ARRIBA 0
#define LCD_CHAR_ABAJO  1
#define LCD_CHAR_BLOQUE 2

// ---------- Katakana simplificados para la matriz (8x8, PROGMEM) ----------
#define NUM_KATAKANA 6
const byte katakana[NUM_KATAKANA][8] PROGMEM = {
  {B11111111, B10000001, B10000001, B10000001, B10000001, B10000001, B10000001, B11111111}, // RO
  {B00000000, B01111110, B00000000, B00000000, B00000000, B01111110, B00000000, B00000000}, // NI
  {B11111110, B10000000, B10000000, B10000000, B10000000, B10000000, B10000000, B11111110}, // KO
  {B00100000, B00100000, B00100000, B01111100, B00100000, B00100000, B00100000, B00100000}, // TO
  {B01000010, B01000010, B01000010, B01000010, B01000010, B01000010, B01000100, B01001000}, // RI
  {B00000000, B00111100, B00000000, B00011110, B00000000, B00001111, B00000000, B00000000}  // MI
};
byte indiceKana = 0;
unsigned long ultimoCambioKana = 0;
const unsigned long INTERVALO_KANA = 2000;

// ---------- Notas y melodia (8-bit, arpegio ascendente original) ----------
#define NOTA_C5 523
#define NOTA_E5 659
#define NOTA_G5 784
#define NOTA_C6 1047
const int melodiaNotas[]    = { NOTA_C5, NOTA_E5, NOTA_G5, NOTA_C6 };
const int melodiaDuracion[] = { 100, 100, 100, 220 };
const byte NUM_NOTAS_MELODIA = 4;

// ---------- Configuracion (EEPROM) ----------
struct Configuracion {
  byte minEstudio;
  byte minDescanso;
  byte sesionesParaDescansoLargo;
  byte minDescansoLargo;
};
Configuracion config;
const int EEPROM_ADDR = 0;
const byte EEPROM_MAGIC = 0xA5;

// ---------- Estados ----------
enum EstadoApp { MENU_PRINCIPAL, CONFIGURANDO, EJECUTANDO, PAUSADO };
EstadoApp estado = MENU_PRINCIPAL;

enum Fase { FASE_ESTUDIO, FASE_DESCANSO, FASE_DESCANSO_LARGO };
Fase faseActual = FASE_ESTUDIO;

byte cursorMenuPrincipal = 0;
byte pasoConfig = 0;

// ---------- Temporizador ----------
unsigned long segundosRestantes;
unsigned long duracionFaseSegundos;   // duracion total de la fase en curso (para la barra de progreso)
unsigned long ultimoTick;
byte sesionesCompletadas = 0;

// ---------- Botones (pull-up interno, antirrebote por estabilidad) ----------
// Antirrebote robusto: un cambio en el pin solo se acepta cuando la
// lectura se mantiene FIJA durante DEBOUNCE_MS. Esto es mas resistente
// a rebotes electricos que solo medir "tiempo desde el ultimo cambio
// aceptado", que puede dejar pasar un rebote si ocurre justo cuando ya
// paso ese tiempo (aunque el boton siga fisicamente presionado).
struct Boton {
  int pin;
  bool lecturaCruda;             // ultima lectura sin filtrar (true = presionado)
  bool estadoEstable;            // estado ya confirmado/debounced
  unsigned long tiempoCambioLectura; // cuando cambio por ultima vez lecturaCruda
};
Boton btnSelect = {PIN_BTN_SELECT, false, false, 0};
Boton btnUp     = {PIN_BTN_UP, false, false, 0};
Boton btnDown   = {PIN_BTN_DOWN, false, false, 0};
const unsigned long DEBOUNCE_MS = 50;

// =====================================================
void setup() {
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);
  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

#ifdef DEBUG_BOTONES
  Serial.begin(9600);
  Serial.println(F("DEBUG_BOTONES activo. 1 = presionado/LOW, 0 = suelto/HIGH."));
#endif

  lcd.init();
  lcd.backlight();
  lcd.createChar(LCD_CHAR_ARRIBA, flechaArriba);
  lcd.createChar(LCD_CHAR_ABAJO, flechaAbajo);
  lcd.createChar(LCD_CHAR_BLOQUE, bloqueLleno);

  servoBandera.attach(PIN_SERVO);
  servoBandera.write(0);
  delay(400);
  servoBandera.detach();

  matriz.shutdown(0, false);
  matriz.setIntensity(0, 8);
  matriz.clearDisplay(0);

  cargarConfiguracion();

  imprimirLinea(0, "ALARMA POMODORO");
  imprimirLinea(1, "Iniciando...");
  animacionBienvenidaMatriz();
  matriz.clearDisplay(0);

  mostrarMenuPrincipal();
}

void loop() {
  leerBotones();

#ifdef DEBUG_BOTONES
  static unsigned long ultimoDebug = 0;
  if (millis() - ultimoDebug >= 1000) {
    ultimoDebug = millis();
    Serial.print(F("SELECT="));
    Serial.print(digitalRead(PIN_BTN_SELECT) == LOW ? 1 : 0);
    Serial.print(F(" UP="));
    Serial.print(digitalRead(PIN_BTN_UP) == LOW ? 1 : 0);
    Serial.print(F(" DOWN="));
    Serial.print(digitalRead(PIN_BTN_DOWN) == LOW ? 1 : 0);
    Serial.print(F(" estado="));
    Serial.println(estado);
  }
#endif

  if (estado == EJECUTANDO) {
    actualizarTemporizador();
    actualizarMatrizKatakana();
  }
}

// ===================== Pantalla LCD (utilidad) =========================
void imprimirLinea(int fila, const char *texto) {
  char buffer[17];
  snprintf(buffer, sizeof(buffer), "%-16s", texto);
  lcd.setCursor(0, fila);
  lcd.print(buffer);
}

// ===================== EEPROM =========================
void cargarConfiguracion() {
  byte magic = EEPROM.read(EEPROM_ADDR);
  if (magic == EEPROM_MAGIC) {
    EEPROM.get(EEPROM_ADDR + 1, config);
  } else {
    config.minEstudio = 25;
    config.minDescanso = 5;
    config.sesionesParaDescansoLargo = 4;
    config.minDescansoLargo = 15;
    guardarConfiguracion();
  }
}

void guardarConfiguracion() {
  EEPROM.write(EEPROM_ADDR, EEPROM_MAGIC);
  EEPROM.put(EEPROM_ADDR + 1, config);
}

// ===================== Botones =========================
bool detectarPulsacion(Boton &b) {
  bool lectura = digitalRead(b.pin) == LOW; // true = presionado

  if (lectura != b.lecturaCruda) {
    b.lecturaCruda = lectura;
    b.tiempoCambioLectura = millis();
  }

  bool pulsado = false;
  if (millis() - b.tiempoCambioLectura > DEBOUNCE_MS && lectura != b.estadoEstable) {
    b.estadoEstable = lectura;
    if (lectura) pulsado = true; // se acaba de confirmar la pulsacion
  }
  return pulsado;
}

void leerBotones() {
  bool selPulsado = detectarPulsacion(btnSelect);
  bool upPulsado = detectarPulsacion(btnUp);
  bool downPulsado = detectarPulsacion(btnDown);

  if (!selPulsado && !upPulsado && !downPulsado) return;

  switch (estado) {
    case MENU_PRINCIPAL:
      if (upPulsado || downPulsado) {
        cursorMenuPrincipal = 1 - cursorMenuPrincipal;
        mostrarMenuPrincipal();
      }
      if (selPulsado) {
        if (cursorMenuPrincipal == 0) {
          iniciarPomodoro();
        } else {
          pasoConfig = 0;
          estado = CONFIGURANDO;
          mostrarPasoConfig();
        }
      }
      break;

    case CONFIGURANDO:
      manejarConfig(upPulsado, downPulsado, selPulsado);
      break;

    case EJECUTANDO:
    case PAUSADO:
      // Unica accion posible: SELECT pausa o reanuda. No hay forma de
      // volver al menu principal mientras hay una sesion en curso.
      if (selPulsado) alternarPausa();
      break;
  }
}

// Distingue una pulsacion corta (tap) de una sostenida (hold) del boton
// ===================== Menu principal =========================
void mostrarMenuPrincipal() {
  imprimirLinea(0, "ALARMA POMODORO");
  imprimirLinea(1, cursorMenuPrincipal == 0 ? "> Iniciar" : "> Configurar");
}

// ===================== Configuracion =========================
void manejarConfig(bool up, bool down, bool sel) {
  byte *valor;
  byte minimo, maximo;

  switch (pasoConfig) {
    case 0: valor = &config.minEstudio; minimo = 5; maximo = 90; break;
    case 1: valor = &config.minDescanso; minimo = 1; maximo = 30; break;
    case 2: valor = &config.sesionesParaDescansoLargo; minimo = 2; maximo = 8; break;
    default: valor = &config.minDescansoLargo; minimo = 5; maximo = 45; break;
  }

  if (up && *valor < maximo) (*valor)++;
  if (down && *valor > minimo) (*valor)--;

  if (sel) {
    pasoConfig++;
    if (pasoConfig > 3) {
      guardarConfiguracion();
      tone(PIN_BUZZER, NOTA_G5, 80); delay(100); noTone(PIN_BUZZER);
      tone(PIN_BUZZER, NOTA_C6, 120); delay(150); noTone(PIN_BUZZER);
      imprimirLinea(0, "Configuracion");
      imprimirLinea(1, "guardada!");
      delay(700);
      estado = MENU_PRINCIPAL;
      cursorMenuPrincipal = 0;
      mostrarMenuPrincipal();
      return;
    }
  }
  mostrarPasoConfig();
}

void mostrarPasoConfig() {
  char titulo[17];
  char valorTxt[14];

  switch (pasoConfig) {
    case 0:
      snprintf(titulo, sizeof(titulo), "Min. estudio");
      snprintf(valorTxt, sizeof(valorTxt), "%d min", config.minEstudio);
      break;
    case 1:
      snprintf(titulo, sizeof(titulo), "Min. descanso");
      snprintf(valorTxt, sizeof(valorTxt), "%d min", config.minDescanso);
      break;
    case 2:
      snprintf(titulo, sizeof(titulo), "Sesiones/ciclo");
      snprintf(valorTxt, sizeof(valorTxt), "%d", config.sesionesParaDescansoLargo);
      break;
    default:
      snprintf(titulo, sizeof(titulo), "Descanso largo");
      snprintf(valorTxt, sizeof(valorTxt), "%d min", config.minDescansoLargo);
      break;
  }

  imprimirLinea(0, titulo);

  char linea2[17];
  snprintf(linea2, sizeof(linea2), "%-13s", valorTxt);
  lcd.setCursor(0, 1);
  lcd.print(linea2);
  lcd.setCursor(14, 1);
  lcd.write(byte(LCD_CHAR_ARRIBA));
  lcd.write(byte(LCD_CHAR_ABAJO));
}

// ===================== Pomodoro: ejecucion =========================

// Aplica una nueva fase: guarda su duracion, mueve el servo, prende los LEDs
// correspondientes y deja el cronometro listo para arrancar a contar.
void entrarAFase(Fase nuevaFase, byte minutos) {
  faseActual = nuevaFase;
  duracionFaseSegundos = (unsigned long)minutos * 60;
  segundosRestantes = duracionFaseSegundos;

  moverServo(faseActual);

  bool esEstudio = (faseActual == FASE_ESTUDIO);
  digitalWrite(PIN_LED_ROJO, esEstudio ? HIGH : LOW);
  digitalWrite(PIN_LED_VERDE, esEstudio ? LOW : HIGH);
}

void iniciarPomodoro() {
  sesionesCompletadas = 0;
  entrarAFase(FASE_ESTUDIO, config.minEstudio);
  ultimoTick = millis();
  estado = EJECUTANDO;

  indiceKana = 0;
  ultimoCambioKana = millis();
  mostrarKatakana(indiceKana);

  mostrarEjecucion();
}

// Se llama en cada vuelta del loop() mientras EJECUTANDO. Usa
// "ultimoTick += 1000" (en vez de "= millis()") para no acumular
// desfase: si un segundo se procesa un poco tarde, el siguiente no
// espera de mas, se mantiene alineado al segundero real.
void actualizarTemporizador() {
  if (millis() - ultimoTick < 1000) return;
  ultimoTick += 1000;

  if (segundosRestantes == 0) {
    finalizarFase();
    return;
  }

  segundosRestantes--;
  if (segundosRestantes == 60) {
    avisoServoUnMinuto();
  }
  mostrarEjecucion();
}

// Se llama cuando segundosRestantes llega a 0: suena la alarma y
// decide cual es la siguiente fase del ciclo Pomodoro.
void finalizarFase() {
  sonarAlarma();

  if (faseActual == FASE_ESTUDIO) {
    sesionesCompletadas++;
    bool tocaDescansoLargo = (sesionesCompletadas % config.sesionesParaDescansoLargo == 0);
    if (tocaDescansoLargo) {
      entrarAFase(FASE_DESCANSO_LARGO, config.minDescansoLargo);
    } else {
      entrarAFase(FASE_DESCANSO, config.minDescanso);
    }
  } else {
    if (faseActual == FASE_DESCANSO_LARGO) {
      sesionesCompletadas = 0;
    }
    entrarAFase(FASE_ESTUDIO, config.minEstudio);
  }

  ultimoTick = millis();
  mostrarEjecucion();
}

void alternarPausa() {
  if (estado == EJECUTANDO) {
    estado = PAUSADO;
    imprimirLinea(0, "PAUSADO");
  } else if (estado == PAUSADO) {
    estado = EJECUTANDO;
    ultimoTick = millis();
    mostrarEjecucion();
  }
}

// ===================== Servo =========================
void moverServo(Fase f) {
  servoBandera.attach(PIN_SERVO);
  servoBandera.write(f == FASE_ESTUDIO ? 0 : 90);
  delay(400);
  servoBandera.detach();
}

void avisoServoUnMinuto() {
  int base = (faseActual == FASE_ESTUDIO) ? 0 : 90;
  servoBandera.attach(PIN_SERVO);
  for (byte i = 0; i < 3; i++) {
    servoBandera.write(base + 20);
    delay(150);
    servoBandera.write(base);
    delay(150);
  }
  delay(200);
  servoBandera.detach();
}

// ===================== Buzzer =========================
void sonarAlarma() {
  for (byte i = 0; i < NUM_NOTAS_MELODIA; i++) {
    tone(PIN_BUZZER, melodiaNotas[i], melodiaDuracion[i]);
    delay(melodiaDuracion[i] + 30);
  }
  noTone(PIN_BUZZER);
}

// ===================== Matriz LED (katakana) =========================
void mostrarKatakana(byte indice) {
  for (byte fila = 0; fila < 8; fila++) {
    byte valor = pgm_read_byte(&(katakana[indice][fila]));
    matriz.setRow(0, fila, valor);
  }
}

void actualizarMatrizKatakana() {
  if (millis() - ultimoCambioKana >= INTERVALO_KANA) {
    ultimoCambioKana = millis();
    indiceKana = (indiceKana + 1) % NUM_KATAKANA;
    mostrarKatakana(indiceKana);
  }
}

void animacionBienvenidaMatriz() {
  for (byte fila = 0; fila < 8; fila++) {
    matriz.setRow(0, fila, B11111111);
    delay(60);
  }
  delay(200);
}

// ===================== LCD (ejecucion) =========================

// Cuantos segmentos (de un total de TOTAL_SEGMENTOS_BARRA) deben verse
// llenos segun cuanto tiempo ya paso de la fase actual.
const byte TOTAL_SEGMENTOS_BARRA = 10;
byte segmentosLlenosBarra() {
  if (duracionFaseSegundos == 0) return 0;
  unsigned long transcurridos = duracionFaseSegundos - segundosRestantes;
  unsigned long llenos = (transcurridos * TOTAL_SEGMENTOS_BARRA) / duracionFaseSegundos;
  if (llenos > TOTAL_SEGMENTOS_BARRA) llenos = TOTAL_SEGMENTOS_BARRA;
  return (byte)llenos;
}

void mostrarEjecucion() {
  // Linea 0: nombre de la fase + tiempo restante en MM:SS
  char linea1[17];
  unsigned int minutos = segundosRestantes / 60;
  unsigned int segundos = segundosRestantes % 60;
  snprintf(linea1, sizeof(linea1), "%-8s %02u:%02u", nombreFase(), minutos, segundos);
  imprimirLinea(0, linea1);

  // Linea 1: barra de progreso "[####------]" + sesion actual, ej:
  //          "[###-------] 2/4"
  byte llenos = segmentosLlenosBarra();
  char linea2[17];
  byte i = 0;
  linea2[i++] = '[';
  for (byte s = 0; s < TOTAL_SEGMENTOS_BARRA; s++) {
    linea2[i++] = (s < llenos) ? (char)LCD_CHAR_BLOQUE : '-';
  }
  linea2[i++] = ']';
  linea2[i++] = ' ';
  i += snprintf(linea2 + i, sizeof(linea2) - i, "%d/%d", sesionesCompletadas, config.sesionesParaDescansoLargo);
  while (i < 16) linea2[i++] = ' ';
  linea2[i] = '\0';

  lcd.setCursor(0, 1);
  for (byte c = 0; c < 16 && linea2[c] != '\0'; c++) {
    lcd.write((byte)linea2[c]);
  }
}

const char* nombreFase() {
  if (faseActual == FASE_ESTUDIO) return "ESTUDIO ";
  if (faseActual == FASE_DESCANSO) return "DESCANSO";
  return "DESC.LRG";
}
