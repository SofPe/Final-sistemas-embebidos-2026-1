#include <stdio.h>
#include <math.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"

#define SPI_HOST    SPI2_HOST
#define PIN_CS      GPIO_NUM_5
#define PIN_CLK     GPIO_NUM_18
#define PIN_MOSI    GPIO_NUM_23
#define PIN_MISO    GPIO_NUM_19

#define CMD_WRITE   0x00  
#define CMD_READ    0x0C  

#define TIMER_FQ 

#define UART_PORT UART_NUM_0
#define UART_TX_PIN GPIO_NUM_1
#define UART_RX_PIN GPIO_NUM_3

// Registros del MCP4132
#define MCP4132_WIPER0  0x00  
#define MCP4132_TCON    0x04  

// -------- Punto 3
static spi_device_handle_t spi_device;

void spi_bus_init(void) {
    spi_bus_config_t buscfg = {
        .miso_io_num   = PIN_MISO,
        .mosi_io_num   = PIN_MOSI,
        .sclk_io_num   = PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4,
    };
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1000000,  // 1 MHz 
        .mode           = 0,        
        .spics_io_num   = PIN_CS,
        .queue_size     = 1,
    };
    spi_bus_initialize(SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    spi_bus_add_device(SPI_HOST, &devcfg, &spi_device);
}

esp_err_t mcp4132_write_register(uint8_t reg_addr, uint8_t value) {
    uint8_t cmd_byte = ((reg_addr & 0x0F) << 4) | CMD_WRITE;
    uint8_t data[2]  = { cmd_byte, value };

    spi_transaction_t t = {
        .length    = 16,        // 16 bits en total
        .tx_buffer = data,
        .rx_buffer = NULL,
    };
    return spi_device_transmit(spi_device, &t);
}

int16_t mcp4132_read_register(uint8_t reg_addr) {
    uint8_t cmd_byte  = ((reg_addr & 0x0F) << 4) | CMD_READ;
    uint8_t tx[2]     = { cmd_byte, 0xFF };
    uint8_t rx[2]     = { 0, 0 };

    spi_transaction_t t = {
        .length    = 16,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    esp_err_t ret = spi_device_transmit(spi_device, &t);
    if (ret != ESP_OK) return -1;

    return (int16_t)((rx[0] & 0x01) << 8 | rx[1]);
}

// ------- Punto 4

esp_err_t mcp4132_set_wiper(int16_t value) {
    
}

// ------- Punto 5
void app_main(void) {
    adc_oneshot_unit_handle_t adc1_handle;
    adc_oneshot_unit_init_cfg_t init_config ={
        .unit_id = ADC_UNIT_1,
    };
    adc_oneshot_new_unit(&init_config, &adc1_handle);
    adc_oneshot_chan_cfg_t chan_config={
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_0, &chan_config);
    int geofono_raw = 0;

    timer_config_t timer_config = {
        .divider = 80, // 1 us per tick
        .counter_dir = TIMER_COUNT_UP,
        .counter_en = TIMER_PAUSE,
        .alarm_en = TIMER_ALARM_DIS,
        .auto_reload = false,
    };

    timer_init(TIMER_GROUP_0, TIMER_0, &timer_config);
    timer_set_counter_value(TIMER_GROUP_0, TIMER_0, 0);

    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    uart_param_config(UART_PORT, &uart_config);
    uart_set_pin(UART_PORT, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_PORT, 1024, 0, 0, NULL, 0);

    while (1){
        if (timer_get_counter_value(TIMER_GROUP_0, TIMER_0, &timer_val) == TIMER_FQ) {
            timer_set_counter_value(TIMER_GROUP_0, TIMER_0, 0);
            adc_oneshot_read(adc1_handle, ADC_CHANNEL_0, &geofono_raw);
            float voltage = geofono_raw * (3.3 / 4095);
            if (voltage > 1.4) {
                mcp4132_set_wiper(95);
                uart_write_bytes(UART_PORT, "N se ha cambiado a 95\n", 20);
            } else if (voltage < 0.9) {
                mcp4132_set_wiper(42);
                uart_write_bytes(UART_PORT, "N se ha cambiado a 42\n", 20);
            }
        }
    }

}

// En el main, se debe configurar el ADC a 12 bits y UART a 115200 baudios. Se debe muestrear la señañ con frecuencia de 1KHz
// usando timers. Si el ADC lee algo superior a 1.4V se debe enviar un valor N=95 en registro del wiper, si es menor a 0.9 N= 42
