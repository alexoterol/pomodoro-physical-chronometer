/*
  PASO 4: PRUEBA DEL SERVO (bandera indicadora) - Alarma Pomodoro
  ====================================================================
  Presiona SELECT para alternar la posicion del servo entre
  ESTUDIO (0 grados) y DESCANSO (90 grados) - la misma logica
  que usara la alarma para "anunciar" cada fase.

  Conexion:
    Servo: senal -> pin 9, VCC -> 5V, GND -> GND
    SELECT: igual que en las pruebas anteriores (pull-up interno, sin resistencia)

  Pines:
    Servo  -> D9
    SELECT -> A0
    LCD I2C: SDA->A4, SCL->A5, direccion 0x27

  Nota de seguridad: si el servo se mueve con fuerza/carga o tiembla,
  considera alimentarlo con una fuente externa de 5V en vez del pin 5V
  del Arduino, para no repetir el problema de sobrecalentamiento que tuviste.
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servoBandera;

#define PIN_SERVO 9
#define PIN_BTN_SELECT A0

bool estadoAnteriorSelect = true; // HIGH = sin presionar (pull-up)
unsigned long ultimoCambioSelect = 0;
const unsigned long DEBOUNCE_MS = 50;

bool enEstudio = true; // empieza en fase ESTUDIO

void setup() {
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);

  servoBandera.attach(PIN_SERVO);
  servoBandera.write(0); // posicion inicial: estudio

  lcd.init();
  lcd.backlight();
  mostrarFase();
}

bool detectarPulsacionSelect() {
  bool lectura = digitalRead(PIN_BTN_SELECT) == HIGH;
  bool pulsado = false;
  if (lectura != estadoAnteriorSelect && millis() - ultimoCambioSelect > DEBOUNCE_MS) {
    ultimoCambioSelect = millis();
    estadoAnteriorSelect = lectura;
    if (!lectura) pulsado = true;
  }
  return pulsado;
}

void mostrarFase() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Prueba servo");
  lcd.setCursor(0, 1);
  lcd.print(enEstudio ? "Fase: ESTUDIO" : "Fase: DESCANSO");
}

void loop() {
  if (detectarPulsacionSelect()) {
    enEstudio = !enEstudio;
    servoBandera.write(enEstudio ? 0 : 90);
    mostrarFase();
  }
}
