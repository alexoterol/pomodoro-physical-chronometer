/*
  PASO 3: PRUEBA DEL BUZZER - Alarma Pomodoro
  ================================================
  Presiona SELECT para escuchar el patron de alarma (3 beeps),
  el mismo que sonara cuando termine cada fase del Pomodoro.

  Conexion:
    Buzzer: + -> pin 7, - -> GND
    SELECT: igual que en test_botones.ino (pull-up interno, sin resistencia)

  Pines:
    Buzzer -> D7
    SELECT -> A0
    LCD I2C: SDA->A4, SCL->A5, direccion 0x27
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_BUZZER 7
#define PIN_BTN_SELECT A0

bool estadoAnteriorSelect = true; // HIGH = sin presionar (pull-up)
unsigned long ultimoCambioSelect = 0;
const unsigned long DEBOUNCE_MS = 50;

void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Prueba buzzer");
  lcd.setCursor(0, 1);
  lcd.print("SELECT = beep");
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

void sonarAlarma() {
  for (int i = 0; i < 3; i++) {
    tone(PIN_BUZZER, 1000, 200);
    delay(300);
  }
  noTone(PIN_BUZZER);
}

void loop() {
  if (detectarPulsacionSelect()) {
    sonarAlarma();
  }
}
