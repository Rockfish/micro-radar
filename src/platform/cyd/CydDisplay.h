#pragma once

#include <LovyanGFX.hpp>

// ESP32-2432S028R. Values follow LovyanGFX's own definition of this board
// (lgfx/v1_autodetect/LGFX_AutoDetect_ESP32_all.hpp, Sunton_2432S028).
// The screen is on SPI2 using its native pins, which leaves SPI3 free for the SD card.
class CydDisplay : public lgfx::LGFX_Device {
public:
    CydDisplay()
    {
        {
            auto cfg = bus.config();
            cfg.spi_host = SPI2_HOST;
            cfg.spi_mode = 0;
            cfg.freq_write = 40000000;
            cfg.freq_read = 16000000;
            cfg.spi_3wire = false;
            cfg.use_lock = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk = 14;
            cfg.pin_mosi = 13;
            cfg.pin_miso = 12;
            cfg.pin_dc = 2;
            bus.config(cfg);
            panel.setBus(&bus);
        }
        {
            auto cfg = panel.config();
            cfg.pin_cs = 15;
            cfg.pin_rst = -1;
            cfg.pin_busy = -1;
            cfg.panel_width = 240;
            cfg.panel_height = 320;
            cfg.offset_rotation = PANEL_ROTATION;
            cfg.invert = false;     // flip if black shows as white
            cfg.rgb_order = false;  // flip if red and blue are swapped
            cfg.bus_shared = false;
            panel.config(cfg);
        }
        {
            auto cfg = light.config();
            cfg.pin_bl = 21;
            cfg.freq = 44100;
            cfg.pwm_channel = 7;
            light.config(cfg);
            panel.setLight(&light);
        }
        {
            // Touch has its own pins, so it is bit-banged rather than using a third SPI host.
            auto cfg = touch.config();
            cfg.x_min = 300;
            cfg.x_max = 3900;
            cfg.y_min = 3700;
            cfg.y_max = 200;
            cfg.pin_int = -1;
            cfg.bus_shared = false;
            cfg.spi_host = -1;
            cfg.pin_sclk = 25;
            cfg.pin_mosi = 32;
            cfg.pin_miso = 39;
            cfg.pin_cs = 33;
            cfg.offset_rotation = TOUCH_ROTATION;
            touch.config(cfg);
            panel.setTouch(&touch);
        }
        setPanel(&panel);
    }

private:
#ifdef CYD_PANEL_ST7789
    static constexpr int PANEL_ROTATION = 0;
    static constexpr int TOUCH_ROTATION = 2;
    lgfx::Panel_ST7789 panel;
#else
    static constexpr int PANEL_ROTATION = 2;
    static constexpr int TOUCH_ROTATION = 0;
    lgfx::Panel_ILI9341 panel;
#endif
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM light;
    lgfx::Touch_XPT2046 touch;
};
