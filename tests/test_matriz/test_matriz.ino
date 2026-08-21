/*
  Prueba: cada pulsacion de SELECT enciende una columna mas en la
  matriz 8x8 y muestra el conteo de sesiones en el LCD (ese conteo
  se reemplazo despues por la barra de progreso del LCD). Ver
  README.md.
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <LedControl.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
LedControl matriz(10, 13, 8, 1); // DIN, CLK, CS, cantidad de modulos

#define PIN_BTN_SELECT A0

bool estadoAnteriorSelect = true; // HIGH = sin presionar (pull-up)
unsigned long ultimoCambioSelect = 0;
const unsigned long DEBOUNCE_MS = 50;

byte sesiones = 0;

void setup() {
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);

  matriz.shutdown(0, false);
  matriz.setIntensity(0, 8);
  matriz.clearDisplay(0);

  lcd.init();
  lcd.backlight();
  mostrarConteo();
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

void mostrarConteo() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Prueba matriz");
  lcd.setCursor(0, 1);
  lcd.print("Sesiones: ");
  lcd.print(sesiones);
}

void actualizarMatriz() {
  matriz.clearDisplay(0);
  byte columnas = sesiones;
  if (columnas > 8) columnas = 8;
  for (byte col = 0; col < columnas; col++) {
    matriz.setLed(0, 2, col, true);
    matriz.setLed(0, 3, col, true);
    matriz.setLed(0, 4, col, true);
    matriz.setLed(0, 5, col, true);
  }
}

void loop() {
  if (detectarPulsacionSelect()) {
    sesiones++;
    if (sesiones > 8) sesiones = 0; // reinicia el ciclo para poder seguir probando
    actualizarMatriz();
    mostrarConteo();
  }
}
