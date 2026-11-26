#pragma once
#include <LovyanGFX.hpp>
#include "pins_config.h"

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI _bus;
    lgfx::Light_PWM _light;
    lgfx::Touch_FT5x06 _touch;

public:
    LGFX() {
        {
            auto cfg = _bus.config();

            cfg.spi_host = SPI2_HOST;
            cfg.spi_mode = 0;
            cfg.freq_write = 40000000;
            cfg.freq_read = 16000000;
            cfg.spi_3wire = false;
            cfg.use_lock = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;

            cfg.pin_sclk = LCD_SCLK;
            cfg.pin_mosi = LCD_MOSI;
            cfg.pin_miso = -1;
            cfg.pin_dc = LCD_DC;

            _bus.config(cfg);
            _panel.setBus(&_bus);
        }

        {
            auto cfg = _panel.config();

            cfg.pin_cs = LCD_CS;
            cfg.pin_rst = LCD_RST;
            cfg.pin_busy = -1;

            cfg.panel_width  = 240;
            cfg.panel_height = 320;
            cfg.memory_width = 240;
            cfg.memory_height= 320;
            cfg.offset_x     = 0;
            cfg.offset_y     = 0;
            cfg.invert       = true;
            cfg.rgb_order    = false; 
            cfg.dlen_16bit   = false;
            cfg.bus_shared   = false;

            _panel.config(cfg);
        }
        {
            auto cfg = _light.config();
            cfg.pin_bl      = LCD_BL;
            cfg.invert      = false;     // aktif-düşükse true yap
            cfg.freq        = 44100;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        {
            auto cfg = _touch.config();
            cfg.i2c_port = 1;
            cfg.i2c_addr = TOUCH_ADDR;   // 0x38
            cfg.pin_sda  = TOUCH_SDA;
            cfg.pin_scl  = TOUCH_SCL;
            cfg.pin_int  = TOUCH_INT;
            cfg.pin_rst  = TOUCH_RST;
            cfg.freq     = 400000;
            cfg.x_min = 0;   cfg.x_max = 239;   // panelin doğal (portre) boyutu
            cfg.y_min = 0;   cfg.y_max = 319;
            cfg.bus_shared = false;
            cfg.offset_rotation = 0;    // yön ters/kaymışsa 0-7 arası dene
            _touch.config(cfg);
            _panel.setTouch(&_touch);
        }

        setPanel(&_panel);
    }
};

extern LGFX gfx;
