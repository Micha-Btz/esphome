#include "rmt_pulse.h"
#include "esp_idf_version.h"
#include "esp_intr_alloc.h"
#include "esp_system.h"
#include "soc/rmt_struct.h"

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)

#include "esp_private/periph_ctrl.h"
#include "esp_rom_gpio.h"
#include "hal/gpio_hal.h"
#include "hal/rmt_ll.h"
#include "hal/rmt_periph.h"
#include "soc/rmt_reg.h"

#ifndef SOC_RMT_MEM_WORDS_PER_CHANNEL
#define SOC_RMT_MEM_WORDS_PER_CHANNEL 48
#endif

// IDF 6 removed rmt_item32_t and rmt_mem_t from the public headers.
typedef union {
  struct {
    uint32_t duration0 : 15;
    uint32_t level0 : 1;
    uint32_t duration1 : 15;
    uint32_t level1 : 1;
  };
  uint32_t val;
} rmt_item32_t;

typedef struct {
  struct {
    uint32_t data32[SOC_RMT_MEM_WORDS_PER_CHANNEL];
  } chan[RMT_LL_CHANS_PER_INST];
} rmt_mem_block_t;
extern rmt_mem_block_t RMTMEM;

#define RMT_PULSE_CHANNEL 1

static intr_handle_t gRMT_intr_handle = NULL;
static gpio_hal_context_t s_rmt_gpio_hal = {.dev = GPIO_HAL_GET_HW(GPIO_PORT_0)};

volatile bool rmt_tx_done = true;

static void IRAM_ATTR rmt_interrupt_handler(void *arg) {
  (void) arg;
  rmt_tx_done = true;
  RMT.int_clr.val = RMT.int_st.val;
}

void rmt_pulse_init(gpio_num_t pin) {
  PERIPH_RCC_ATOMIC() {
    rmt_ll_reset_register(0);
    rmt_ll_enable_bus_clock(0, true);
  }
  rmt_ll_enable_group_clock(&RMT, true);

  gpio_hal_func_sel(&s_rmt_gpio_hal, pin, PIN_FUNC_GPIO);
  gpio_set_direction(pin, GPIO_MODE_OUTPUT);
  esp_rom_gpio_connect_out_signal(pin, soc_rmt_signals[0].channels[RMT_PULSE_CHANNEL].tx_sig, false, 0);

  rmt_ll_set_group_clock_src(&RMT, RMT_PULSE_CHANNEL, RMT_CLK_SRC_DEFAULT, 1, 0, 0);
  // Divide 80MHz APB Clock by 8 -> .1us resolution delay
  rmt_ll_tx_set_channel_clock_div(&RMT, RMT_PULSE_CHANNEL, 8);
  rmt_ll_tx_set_mem_blocks(&RMT, RMT_PULSE_CHANNEL, 2);
  rmt_ll_enable_mem_access_nonfifo(&RMT, true);
  rmt_ll_tx_enable_loop(&RMT, RMT_PULSE_CHANNEL, false);
  rmt_ll_tx_enable_carrier_modulation(&RMT, RMT_PULSE_CHANNEL, false);
  rmt_ll_tx_fix_idle_level(&RMT, RMT_PULSE_CHANNEL, 0, true);

  esp_intr_alloc(soc_rmt_signals[0].irq, ESP_INTR_FLAG_LEVEL3,
                 rmt_interrupt_handler, 0, &gRMT_intr_handle);
  RMT.int_ena.val |= 1u << (RMT_PULSE_CHANNEL * 3);
}

void IRAM_ATTR pulse_ckv_ticks(uint16_t high_time_ticks,
                               uint16_t low_time_ticks, bool wait) {
  while (!rmt_tx_done) {
  };
  volatile rmt_item32_t *rmt_mem_ptr =
      (volatile rmt_item32_t *)(&(RMTMEM.chan[RMT_PULSE_CHANNEL].data32[0]));
  if (high_time_ticks > 0) {
    rmt_mem_ptr->level0 = 1;
    rmt_mem_ptr->duration0 = high_time_ticks;
    rmt_mem_ptr->level1 = 0;
    rmt_mem_ptr->duration1 = low_time_ticks;
  } else {
    rmt_mem_ptr->level0 = 1;
    rmt_mem_ptr->duration0 = low_time_ticks;
    rmt_mem_ptr->level1 = 0;
    rmt_mem_ptr->duration1 = 0;
  }
  rmt_mem_ptr[1].val = 0;
  rmt_tx_done = false;
  rmt_ll_tx_reset_pointer(&RMT, RMT_PULSE_CHANNEL);
  rmt_ll_rx_set_mem_owner(&RMT, RMT_PULSE_CHANNEL, RMT_LL_MEM_OWNER_SW);
  rmt_ll_tx_start(&RMT, RMT_PULSE_CHANNEL);
  while (wait && !rmt_tx_done) {
  };
}

#else

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcpp"
#include "driver/rmt.h"
#pragma GCC diagnostic pop

static intr_handle_t gRMT_intr_handle = NULL;

// the RMT channel configuration object
static rmt_config_t row_rmt_config;

// keep track of wether the current pulse is ongoing
volatile bool rmt_tx_done = true;

/**
 * Remote peripheral interrupt. Used to signal when transmission is done.
 */
static void IRAM_ATTR rmt_interrupt_handler(void *arg) {
  rmt_tx_done = true;
  RMT.int_clr.val = RMT.int_st.val;
}

// The extern line is declared in esp-idf/components/driver/deprecated/rmt_legacy.c. It has access
// to RMTMEM through the rmt_private.h header which we can't access outside the sdk. Declare our own
// extern here to properly use the RMTMEM smybol defined in
// components/soc/[target]/ld/[target].peripherals.ld Also typedef the new rmt_mem_t struct to the
// old rmt_block_mem_t struct. Same data fields, different names
typedef rmt_mem_t rmt_block_mem_t;
extern rmt_block_mem_t RMTMEM;

void rmt_pulse_init(gpio_num_t pin) {

  row_rmt_config.rmt_mode = RMT_MODE_TX;
  // currently hardcoded: use channel 0
  row_rmt_config.channel = RMT_CHANNEL_1;

  row_rmt_config.gpio_num = pin;
  row_rmt_config.mem_block_num = 2;

  // Divide 80MHz APB Clock by 8 -> .1us resolution delay
  row_rmt_config.clk_div = 8;

  row_rmt_config.tx_config.loop_en = false;
  row_rmt_config.tx_config.carrier_en = false;
  row_rmt_config.tx_config.carrier_level = RMT_CARRIER_LEVEL_LOW;
  row_rmt_config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
  row_rmt_config.tx_config.idle_output_en = true;

  #if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(4, 2, 0) && ESP_IDF_VERSION > ESP_IDF_VERSION_VAL(4, 0, 2)
    #error "This driver is not compatible with IDF version 4.1.\nPlease use 4.0 or >= 4.2!"
  #endif
  esp_intr_alloc(ETS_RMT_INTR_SOURCE, ESP_INTR_FLAG_LEVEL3,
                 rmt_interrupt_handler, 0, &gRMT_intr_handle);

  rmt_config(&row_rmt_config);
  rmt_set_tx_intr_en(row_rmt_config.channel, true);
}

void IRAM_ATTR pulse_ckv_ticks(uint16_t high_time_ticks,
                               uint16_t low_time_ticks, bool wait) {
  while (!rmt_tx_done) {
  };
  volatile rmt_item32_t *rmt_mem_ptr =
      &(RMTMEM.chan[row_rmt_config.channel].data32[0]);
  if (high_time_ticks > 0) {
    rmt_mem_ptr->level0 = 1;
    rmt_mem_ptr->duration0 = high_time_ticks;
    rmt_mem_ptr->level1 = 0;
    rmt_mem_ptr->duration1 = low_time_ticks;
  } else {
    rmt_mem_ptr->level0 = 1;
    rmt_mem_ptr->duration0 = low_time_ticks;
    rmt_mem_ptr->level1 = 0;
    rmt_mem_ptr->duration1 = 0;
  }
  RMTMEM.chan[row_rmt_config.channel].data32[1].val = 0;
  rmt_tx_done = false;
  RMT.conf_ch[row_rmt_config.channel].conf1.mem_rd_rst = 1;
  RMT.conf_ch[row_rmt_config.channel].conf1.mem_owner = RMT_MEM_OWNER_TX;
  RMT.conf_ch[row_rmt_config.channel].conf1.tx_start = 1;
  while (wait && !rmt_tx_done) {
  };
}

#endif

void IRAM_ATTR pulse_ckv_us(uint16_t high_time_us, uint16_t low_time_us,
                            bool wait) {
  pulse_ckv_ticks(10 * high_time_us, 10 * low_time_us, wait);
}

bool IRAM_ATTR rmt_busy() { return !rmt_tx_done; }
