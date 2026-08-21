/*
  Prueba: alterna el servo entre la posicion de estudio (0 grados) y
  descanso (90 grados) al presionar SELECT.

  Si el servo tiembla o le falta fuerza, alimentarlo con una fuente
  externa de 5V en vez del pin 5V del Arduino (alimentarlo desde la
  placa causo que se sobrecalentara durante el desarrollo).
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

bool enEstudio = true;

void setup() {
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);

  servoBandera.attach(PIN_SERVO);
  servoBandera.write(0);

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
