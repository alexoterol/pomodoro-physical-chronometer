/*
  PASO 5: PRUEBA DE LA MATRIZ LED (contador de sesiones) - Alarma Pomodoro
  ============================================================================
  Presiona SELECT para simular que se completo una sesion de estudio:
  se enciende una columna mas en la matriz y el LCD muestra el conteo.

  Conexion:
    Matriz MAX7219: DIN -> pin 10, CLK -> pin 13, CS -> pin 8, VCC->5V, GND->GND
    SELECT: igual que en las pruebas anteriores (pull-up interno, sin resistencia)

  Pines:
    Matriz -> D8, D10, D13
    SELECT -> A0
    LCD I2C: SDA->A4, SCL->A5, direccion 0x27

  Libreria necesaria (si no la tienes aun, instalala del Administrador de
  bibliotecas del IDE): "LedControl" de Eberhard Fahle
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
    if (sesiones > 8) sesiones = 0; // reinicia el ciclo para seguir probando
    actualizarMatriz();
    mostrarConteo();
  }
}
