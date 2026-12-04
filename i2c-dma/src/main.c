
#include "hardware/dma.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"
#include <stdio.h>

#define I2C_PORT   i2c0
#define SDA_PIN    4
#define SCL_PIN    5
#define SLAVE_ADDR 0x68 // Example device address (e.g., MPU6050/DS3231)

// Helper to set target slave address cleanly
void i2c_set_target_addr(i2c_inst_t *i2c, uint8_t addr) {
  i2c_get_hw(i2c)->enable = 0;
  i2c_get_hw(i2c)->tar    = addr;
  i2c_get_hw(i2c)->enable = 1;
}

// Write a buffer via DMA
void i2c_dma_write(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src, size_t len, bool nostop) {
  // Prepare 16-bit command words (8-bit data + control flags)
  uint16_t tx_buf[len];
  for (size_t i = 0; i < len; i++) {
    tx_buf[i] = src[i];
    // Set STOP bit on the final byte unless nostop is requested
    if (i == len - 1 && !nostop) {
      tx_buf[i] |= I2C_IC_DATA_CMD_STOP_BITS;
    }
  }

  i2c_set_target_addr(i2c, addr);

  int dma_tx           = dma_claim_unused_channel(true);
  dma_channel_config c = dma_channel_get_default_config(dma_tx);
  channel_config_set_transfer_data_size(&c, DMA_SIZE_16); // Must be 16-bit for command bits
  channel_config_set_read_increment(&c, true);
  channel_config_set_write_increment(&c, false);
  channel_config_set_dreq(&c, i2c_get_dreq(i2c, true)); // Pace by I2C TX DREQ

  dma_channel_configure(dma_tx, &c,
                        &i2c_get_hw(i2c)->data_cmd, // Write destination
                        tx_buf,                     // Read source
                        len,                        // Number of transfers
                        true                        // Start immediately
  );

  dma_channel_wait_for_finish_blocking(dma_tx);
  dma_channel_unclaim(dma_tx);
}

// Read bytes via DMA (requires TX channel for read commands + RX channel for data)
void i2c_dma_read(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst, size_t len, bool restart) {
  uint16_t cmd_buf[len];
  for (size_t i = 0; i < len; i++) {
    // Set CMD bit (1 = Read) to clock data in from slave
    cmd_buf[i] = I2C_IC_DATA_CMD_CMD_BITS;
    if (i == 0 && restart) {
      cmd_buf[i] |= I2C_IC_DATA_CMD_RESTART_BITS;
    }
    if (i == len - 1) {
      cmd_buf[i] |= I2C_IC_DATA_CMD_STOP_BITS;
    }
  }

  i2c_set_target_addr(i2c, addr);

  int dma_tx = dma_claim_unused_channel(true);
  int dma_rx = dma_claim_unused_channel(true);

  // 1. Configure RX channel (reads 8-bit data from data_cmd register)
  dma_channel_config c_rx = dma_channel_get_default_config(dma_rx);
  channel_config_set_transfer_data_size(&c_rx, DMA_SIZE_8);
  channel_config_set_read_increment(&c_rx, false);
  channel_config_set_write_increment(&c_rx, true);
  channel_config_set_dreq(&c_rx, i2c_get_dreq(i2c, false)); // Pace by I2C RX DREQ

  dma_channel_configure(dma_rx, &c_rx,
                        dst,                        // Destination buffer in RAM
                        &i2c_get_hw(i2c)->data_cmd, // Read from I2C RX FIFO
                        len, false);

  // 2. Configure TX channel (pushes 16-bit read commands to generate SCL clocks)
  dma_channel_config c_tx = dma_channel_get_default_config(dma_tx);
  channel_config_set_transfer_data_size(&c_tx, DMA_SIZE_16);
  channel_config_set_read_increment(&c_tx, true);
  channel_config_set_write_increment(&c_tx, false);
  channel_config_set_dreq(&c_tx, i2c_get_dreq(i2c, true)); // Pace by I2C TX DREQ

  dma_channel_configure(dma_tx, &c_tx,
                        &i2c_get_hw(i2c)->data_cmd, // Write to I2C TX FIFO
                        cmd_buf, len, false);

  // Start both channels simultaneously
  dma_start_channel_mask((1u << dma_tx) | (1u << dma_rx));

  // Wait for RX to finish (TX will already be done)
  dma_channel_wait_for_finish_blocking(dma_rx);

  dma_channel_unclaim(dma_tx);
  dma_channel_unclaim(dma_rx);
}

int main() {
  stdio_init_all();

  // Initialize I2C at 400 kHz
  i2c_init(I2C_PORT, 400 * 1000);
  gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
  gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
  gpio_pull_up(SDA_PIN);
  gpio_pull_up(SCL_PIN);

  uint8_t reg_addr   = 0x00;
  uint8_t rx_data[4] = {0};

  while (true) {
    // Write register address (with nostop = true for repeated start)
    i2c_dma_write(I2C_PORT, SLAVE_ADDR, &reg_addr, 1, true);

    // Read 4 bytes back using a repeated start
    i2c_dma_read(I2C_PORT, SLAVE_ADDR, rx_data, 4, true);

    printf("Read data: %02X %02X %02X %02X\n", rx_data[0], rx_data[1], rx_data[2], rx_data[3]);
    sleep_ms(1000);
  }
}