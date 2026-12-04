#include <pico/stdlib.h>
#include <stdio.h>
#include <tusb.h> // wait for USB

int main(void) {
  stdio_init_all();
  while (!tud_cdc_connected())
    sleep_ms(100);

  printf("hello\n");

  return 0;
}