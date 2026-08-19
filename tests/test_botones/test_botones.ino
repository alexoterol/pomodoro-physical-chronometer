/*
  PASO 2: PRUEBA DE BOTONES - Alarma Pomodoro
  ================================================
  Verifica que los 3 botones (SELECT, UP, DOWN) se detecten bien
  antes de armar el menu de configuracion completo.

  Conexion de cada boton:
    Una pata -> 5V
    La otra pata -> pin de Arduino, y tambien a GND a traves de una
    resistencia pull-down de 10k ohm

  Pines:
    SELECT -> A0
    UP     -> A1
    DOWN   -> A2

  LCD I2C (mismo que en test_lcd.ino):
    VCC->5V, GND->GND, SDA->A4, SCL->A5
    Direccion confirmada: 0x27

  Libreria necesaria: "LiquidCrystal I2C" (Frank de Brabander)
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define PIN_BTN_SELECT A0
#define PIN_BTN_UP     A1
#define PIN_BTN_DOWN   A2

struct Boton {
  int pin;
  bool estadoAnterior;
  unsigned long ultimoCambio;
};

Boton btnSelect = {PIN_BTN_SELECT, false, 0};
Boton btnUp     = {PIN_BTN_UP, false, 0};
Boton btnDown   = {PIN_BTN_DOWN, false, 0};
const unsigned long DEBOUNCE_MS = 50;

void setup() {
  pinMode(PIN_BTN_SELECT, INPUT);
  pinMode(PIN_BTN_UP, INPUT);
  pinMode(PIN_BTN_DOWN, INPUT);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Prueba botones");
  lcd.setCursor(0, 1);
  lcd.print("Presiona uno...");
}

bool detectarPulsacion(Boton &b) {
  bool lectura = digitalRead(b.pin) == HIGH;
  bool pulsado = false;
  if (lectura != b.estadoAnterior && millis() - b.ultimoCambio > DEBOUNCE_MS) {
    b.ultimoCambio = millis();
    b.estadoAnterior = lectura;
    if (lectura) pulsado = true; // flanco de subida = boton presionado
  }
  return pulsado;
}

void mostrarBoton(String nombre) {
  lcd.setCursor(0, 1);
  lcd.print("                "); // limpia la segunda linea
  lcd.setCursor(0, 1);
  lcd.print("Presionado: ");
  lcd.print(nombre);
}

void loop() {
  if (detectarPulsacion(btnSelect)) mostrarBoton("SEL");
  if (detectarPulsacion(btnUp))     mostrarBoton("UP");
  if (detectarPulsacion(btnDown))   mostrarBoton("DOWN");
}
