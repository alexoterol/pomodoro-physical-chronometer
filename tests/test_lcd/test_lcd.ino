/*
  Prueba: primera verificacion del LCD con un ejemplo generico en
  paralelo (no I2C). Reemplazado por el cableado I2C usado en el
  resto del proyecto. Ver README.md.
*/

#include "LiquidCrystal.h"

LiquidCrystal lcd = LiquidCrystal(2, 3, 4, 5, 6, 7);

void setup() {
  lcd.begin(16, 2);
}

void loop() {
  lcd.setCursor(2, 0);
  lcd.print("Hello World!");
  lcd.setCursor(2, 1);
  lcd.print("LCD tutorial");
}
