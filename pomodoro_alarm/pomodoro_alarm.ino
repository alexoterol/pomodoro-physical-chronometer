/*
  Alarma Pomodoro - Arduino Uno
  Temporizador de estudio/descanso con menu en el dispositivo,
  configuracion guardada en EEPROM, cuenta regresiva en el LCD con
  barra de progreso, animacion en la matriz de LEDs, bandera con
  servo y alarma con buzzer. Cableado y configuracion de cada
  componente: ver README.md.
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <LedControl.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>

// Descomentar para imprimir por Serial (9600 baudios) el estado
// crudo de los 3 botones, una vez por segundo.
// #define DEBUG_BOTONES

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

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servoBandera;
LedControl matriz(MATRIZ_DIN, MATRIZ_CLK, MATRIZ_CS, 1);

byte flechaArriba[8] = {B00100, B01110, B11111, B00100, B00100, B00100, B00100, B00000};
byte flechaAbajo[8]  = {B00100, B00100, B00100, B00100, B00100, B11111, B01110, B00100};
byte bloqueLleno[8]  = {B11111, B11111, B11111, B11111, B11111, B11111, B11111, B11111};
#define LCD_CHAR_ARRIBA 0
#define LCD_CHAR_ABAJO  1
#define LCD_CHAR_BLOQUE 2

// Iconos estilo Berserk y cultura friki, en animacion rotativa en la
// matriz mientras corre una sesion.
#define NUM_SIMBOLOS 8
const byte simbolos[NUM_SIMBOLOS][8] PROGMEM = {
  {B00111100, B01111110, B11011011, B11111111, B11111111, B11100111, B01111110, B00111100}, // calavera
  {B00011000, B00011000, B00011000, B00011000, B01111110, B00011000, B00011000, B00111100}, // espada (Dragon Slayer)
  {B00000000, B00111100, B01000010, B10100101, B10100101, B01000010, B00111100, B00000000}, // ojo / marca del sacrificio
  {B01000010, B11100111, B11111111, B01111110, B00111100, B00111100, B00100100, B01000010}, // alas del halcon
  {B00011000, B00011000, B00011000, B00011000, B00011000, B01111110, B00011000, B00011000}, // cruz invertida
  {B00100100, B00100100, B00111100, B01111110, B11011011, B11111111, B10111101, B10000001}, // space invader
  {B00111100, B01111110, B11111111, B11011011, B11111111, B11111111, B11111111, B10101010}, // fantasma
  {B01100110, B11111111, B11111111, B11111111, B01111110, B00111100, B00011000, B00000000}  // corazon
};
byte indiceSimbolo = 0;
unsigned long ultimoCambioSimbolo = 0;
const unsigned long INTERVALO_SIMBOLO = 2000;

// Musica de Undertale (Toby Fox) usada como alarma al cambiar de fase:
// al entrar a estudio suena un fragmento tranquilo de "Home", y al
// entrar a un descanso suena el riff de "Megalovania".
#define NOTA_C4  262
#define NOTA_D4  294
#define NOTA_E4  330
#define NOTA_F4  349
#define NOTA_G4  392
#define NOTA_GS4 415
#define NOTA_AS4 466
#define NOTA_A4  440
#define NOTA_D5  587
#define NOTA_G5  784   // tambien usada en el beep de "configuracion guardada"
#define NOTA_C6  1047  // tambien usada en el beep de "configuracion guardada"

// "Home" (dos frases, para el inicio de una sesion de estudio)
const int melodiaEstudio[] = {
  NOTA_F4, NOTA_G4, NOTA_A4, NOTA_AS4, NOTA_A4, NOTA_G4, NOTA_F4, NOTA_D4, NOTA_F4, NOTA_E4, NOTA_D4, NOTA_C4,
  NOTA_C4, NOTA_D4, NOTA_F4, NOTA_G4, NOTA_A4, NOTA_G4, NOTA_F4, NOTA_D4, NOTA_F4, NOTA_D4, NOTA_C4, NOTA_C4
};
const int duracionEstudio[] = {
  300, 300, 300, 300, 300, 300, 300, 350, 300, 300, 300, 450,
  300, 300, 300, 300, 350, 300, 300, 300, 300, 300, 350, 650
};
const byte NUM_NOTAS_ESTUDIO = 24;
const unsigned long GAP_ESTUDIO_MS = 30; // silencio entre notas, para que no suenen pegadas

// "Megalovania" (riff principal, para el inicio de un descanso)
const int melodiaDescanso[]  = { NOTA_D4, NOTA_D4, NOTA_D5, NOTA_A4, NOTA_GS4, NOTA_G4, NOTA_F4, NOTA_D4, NOTA_F4, NOTA_G4 };
const int duracionDescanso[] = { 150, 150, 150, 150, 150, 150, 150, 150, 150, 220 };
const byte NUM_NOTAS_DESCANSO = 10;

// "Home" en bucle no bloqueante durante toda la sesion de estudio,
// independiente del intervalo de rotacion de simbolos de la matriz.
byte indiceNotaEstudio = 0;
unsigned long inicioNotaEstudio = 0;
bool notaEstudioSonando = false; // false = en el silencio entre notas

struct Configuracion {
  byte minEstudio;
  byte minDescanso;
  byte sesionesParaDescansoLargo;
  byte minDescansoLargo;
  byte musica; // 1 = musica activada, 0 = desactivada
};
Configuracion config;
const int EEPROM_ADDR = 0;
const byte EEPROM_MAGIC = 0xA6; // subido de 0xA5: cambio el tamano de Configuracion

enum EstadoApp { MENU_PRINCIPAL, CONFIGURANDO, EJECUTANDO, PAUSADO };
EstadoApp estado = MENU_PRINCIPAL;

enum Fase { FASE_ESTUDIO, FASE_DESCANSO, FASE_DESCANSO_LARGO };
Fase faseActual = FASE_ESTUDIO;

byte cursorMenuPrincipal = 0;
byte pasoConfig = 0;

unsigned long segundosRestantes;
unsigned long duracionFaseSegundos;   // duracion total de la fase en curso (para la barra de progreso)
unsigned long ultimoTick;
byte sesionesCompletadas = 0;

// Antirrebote: un cambio de pin solo se acepta si la lectura se
// mantiene fija durante DEBOUNCE_MS (mas resistente al ruido).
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
    actualizarMatrizSimbolos();
    if (faseActual == FASE_ESTUDIO) {
      actualizarMelodiaEstudio();
    }
  }
}

void imprimirLinea(int fila, const char *texto) {
  char buffer[17];
  snprintf(buffer, sizeof(buffer), "%-16s", texto);
  lcd.setCursor(0, fila);
  lcd.print(buffer);
}

void cargarConfiguracion() {
  byte magic = EEPROM.read(EEPROM_ADDR);
  if (magic == EEPROM_MAGIC) {
    EEPROM.get(EEPROM_ADDR + 1, config);
  } else {
    config.minEstudio = 25;
    config.minDescanso = 5;
    config.sesionesParaDescansoLargo = 4;
    config.minDescansoLargo = 15;
    config.musica = 1;
    guardarConfiguracion();
  }
}

void guardarConfiguracion() {
  EEPROM.write(EEPROM_ADDR, EEPROM_MAGIC);
  EEPROM.put(EEPROM_ADDR + 1, config);
}

bool detectarPulsacion(Boton &b) {
  bool lectura = digitalRead(b.pin) == LOW; // true = presionado

  if (lectura != b.lecturaCruda) {
    b.lecturaCruda = lectura;
    b.tiempoCambioLectura = millis();
  }

  bool pulsado = false;
  if (millis() - b.tiempoCambioLectura > DEBOUNCE_MS && lectura != b.estadoEstable) {
    b.estadoEstable = lectura;
    if (lectura) pulsado = true;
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
      // Mientras corre, SELECT es la unica accion posible: pausa.
      if (selPulsado) alternarPausa();
      break;

    case PAUSADO:
      // En pausa, SELECT reanuda y UP cancela el Pomodoro y vuelve al
      // menu. Se pide pausar primero para no cancelar por error.
      if (selPulsado) alternarPausa();
      if (upPulsado) cancelarPomodoro();
      break;
  }
}

void mostrarMenuPrincipal() {
  imprimirLinea(0, "ALARMA POMODORO");
  imprimirLinea(1, cursorMenuPrincipal == 0 ? "> Iniciar" : "> Configurar");
}

void manejarConfig(bool up, bool down, bool sel) {
  byte *valor;
  byte minimo, maximo;

  switch (pasoConfig) {
    case 0: valor = &config.minEstudio; minimo = 5; maximo = 90; break;
    case 1: valor = &config.minDescanso; minimo = 1; maximo = 30; break;
    case 2: valor = &config.sesionesParaDescansoLargo; minimo = 2; maximo = 8; break;
    case 3: valor = &config.minDescansoLargo; minimo = 5; maximo = 45; break;
    default: valor = &config.musica; minimo = 0; maximo = 1; break;
  }

  if (up && *valor < maximo) (*valor)++;
  if (down && *valor > minimo) (*valor)--;

  if (sel) {
    pasoConfig++;
    if (pasoConfig > 4) {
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
    case 3:
      snprintf(titulo, sizeof(titulo), "Descanso largo");
      snprintf(valorTxt, sizeof(valorTxt), "%d min", config.minDescansoLargo);
      break;
    default:
      snprintf(titulo, sizeof(titulo), "Musica");
      snprintf(valorTxt, sizeof(valorTxt), "%s", config.musica ? "Activada" : "Desactivada");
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

// Punto unico donde se fija fase, duracion, servo y LEDs (evita
// duplicar esta logica en cada lugar que cambia de fase).
void entrarAFase(Fase nuevaFase, byte minutos) {
  faseActual = nuevaFase;
  duracionFaseSegundos = (unsigned long)minutos * 60;
  segundosRestantes = duracionFaseSegundos;

  moverServo(faseActual);

  bool esEstudio = (faseActual == FASE_ESTUDIO);
  digitalWrite(PIN_LED_ROJO, esEstudio ? HIGH : LOW);
  digitalWrite(PIN_LED_VERDE, esEstudio ? LOW : HIGH);

  if (esEstudio) {
    iniciarMelodiaEstudio();
  } else {
    detenerMelodiaEstudio();
  }
}

void iniciarPomodoro() {
  sesionesCompletadas = 0;
  entrarAFase(FASE_ESTUDIO, config.minEstudio);
  ultimoTick = millis();
  estado = EJECUTANDO;

  indiceSimbolo = 0;
  ultimoCambioSimbolo = millis();
  mostrarSimbolo(indiceSimbolo);

  mostrarEjecucion();
}

// Usa "ultimoTick += 1000" (no "= millis()") para no acumular
// desfase frente al segundero real.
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

void finalizarFase() {
  // Si lo que sigue es un descanso, suena el chime de "Megalovania". Si
  // lo que sigue es estudio, no hace falta: entrarAFase() arranca ahi
  // mismo el loop de "Home", que ya sirve de aviso.
  bool siguienteEsEstudio = (faseActual != FASE_ESTUDIO);
  if (!siguienteEsEstudio) {
    sonarAlarma();
  }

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
    imprimirLinea(1, "UP=Cancelar");
    if (faseActual == FASE_ESTUDIO) {
      noTone(PIN_BUZZER);
    }
  } else if (estado == PAUSADO) {
    estado = EJECUTANDO;
    ultimoTick = millis();
    if (faseActual == FASE_ESTUDIO && config.musica) {
      inicioNotaEstudio = millis();
      notaEstudioSonando = true;
      tone(PIN_BUZZER, melodiaEstudio[indiceNotaEstudio]);
    }
    mostrarEjecucion();
  }
}

// Corta el Pomodoro en curso (solo se puede llamar en pausa) y vuelve
// al menu principal, con los conteos de sesion en cero.
void cancelarPomodoro() {
  detenerMelodiaEstudio();
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  matriz.clearDisplay(0);

  sesionesCompletadas = 0;
  estado = MENU_PRINCIPAL;
  cursorMenuPrincipal = 0;
  mostrarMenuPrincipal();
}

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

void sonarAlarma() {
  if (!config.musica) return;
  for (byte i = 0; i < NUM_NOTAS_DESCANSO; i++) {
    tone(PIN_BUZZER, melodiaDescanso[i], duracionDescanso[i]);
    delay(duracionDescanso[i] + 30);
  }
  noTone(PIN_BUZZER);
}

// Suena continuamente durante toda la sesion de estudio, en bucle, sin
// bloquear el loop() ni depender del temporizador o de la matriz. Cada
// nota deja un pequeño silencio (GAP_ESTUDIO_MS) antes de la siguiente
// para que se escuchen como notas separadas y no como un pitido continuo.
void iniciarMelodiaEstudio() {
  if (!config.musica) return;
  indiceNotaEstudio = 0;
  inicioNotaEstudio = millis();
  notaEstudioSonando = true;
  tone(PIN_BUZZER, melodiaEstudio[indiceNotaEstudio]);
}

void detenerMelodiaEstudio() {
  noTone(PIN_BUZZER);
}

void actualizarMelodiaEstudio() {
  if (!config.musica) return;
  unsigned long transcurrido = millis() - inicioNotaEstudio;
  unsigned long duracionNota = duracionEstudio[indiceNotaEstudio];

  if (notaEstudioSonando && transcurrido >= duracionNota) {
    noTone(PIN_BUZZER);
    notaEstudioSonando = false;
  } else if (!notaEstudioSonando && transcurrido >= duracionNota + GAP_ESTUDIO_MS) {
    indiceNotaEstudio = (indiceNotaEstudio + 1) % NUM_NOTAS_ESTUDIO;
    inicioNotaEstudio = millis();
    notaEstudioSonando = true;
    tone(PIN_BUZZER, melodiaEstudio[indiceNotaEstudio]);
  }
}

void mostrarSimbolo(byte indice) {
  for (byte fila = 0; fila < 8; fila++) {
    byte valor = pgm_read_byte(&(simbolos[indice][fila]));
    matriz.setRow(0, fila, valor);
  }
}

void actualizarMatrizSimbolos() {
  if (millis() - ultimoCambioSimbolo >= INTERVALO_SIMBOLO) {
    ultimoCambioSimbolo = millis();
    indiceSimbolo = (indiceSimbolo + 1) % NUM_SIMBOLOS;
    mostrarSimbolo(indiceSimbolo);
  }
}

void animacionBienvenidaMatriz() {
  for (byte fila = 0; fila < 8; fila++) {
    matriz.setRow(0, fila, B11111111);
    delay(60);
  }
  delay(200);
}

const byte TOTAL_SEGMENTOS_BARRA = 10;
byte segmentosLlenosBarra() {
  if (duracionFaseSegundos == 0) return 0;
  unsigned long transcurridos = duracionFaseSegundos - segundosRestantes;
  unsigned long llenos = (transcurridos * TOTAL_SEGMENTOS_BARRA) / duracionFaseSegundos;
  if (llenos > TOTAL_SEGMENTOS_BARRA) llenos = TOTAL_SEGMENTOS_BARRA;
  return (byte)llenos;
}

void mostrarEjecucion() {
  char linea1[17];
  unsigned int minutos = segundosRestantes / 60;
  unsigned int segundos = segundosRestantes % 60;
  snprintf(linea1, sizeof(linea1), "%-8s %02u:%02u", nombreFase(), minutos, segundos);
  imprimirLinea(0, linea1);

  // Linea 1: "[###-------] 2/4" (barra de progreso + sesion actual)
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
