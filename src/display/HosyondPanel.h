#pragma once
#include <LovyanGFX.hpp>
// LCDWIKI E32R40T / Hosyond 4-inch ESP32-WROOM-32E. No PSRAM/framebuffer.
class HosyondPanel : public lgfx::LGFX_Device {
    lgfx::Bus_SPI bus;
    lgfx::Panel_ST7796 panel;
    lgfx::Touch_XPT2046 touch;
public:
    void applyBoardTuning() {
        // E32R40T panel power/gamma values from LCDWIKI ST7796_Init.txt.
        // Reference: johannstark/hosyond-esp32-4in-screen-reference (MIT).
        static const uint8_t commands[]={
            0xF0,1,0xC3, 0xF0,1,0x96, 0xB4,1,0x01, 0xB7,1,0xC6,
            0xC0,2,0x80,0x45, 0xC1,1,0x13, 0xC2,1,0xA7, 0xC5,1,0x20,
            0xE8,8,0x40,0x8A,0,0,0x29,0x19,0xA5,0x33,
            0xE0,14,0xD0,0x08,0x0F,0x06,0x06,0x33,0x30,0x33,0x47,0x17,0x13,0x13,0x2B,0x31,
            0xE1,14,0xD0,0x0A,0x11,0x0B,0x09,0x07,0x2F,0x33,0x47,0x38,0x15,0x16,0x2C,0x32,
            0xF0,1,0x3C, 0xF0,1,0x69
        };
        startWrite();
        for(size_t i=0;i<sizeof(commands);){
            const uint8_t command=commands[i++],count=commands[i++];writeCommand(command);
            for(uint8_t n=0;n<count;++n)writeData(commands[i++]);
        }
        endWrite();
    }
    HosyondPanel() {
        auto b=bus.config();b.spi_host=HSPI_HOST;b.spi_mode=0;
        b.freq_write=40000000;b.freq_read=16000000;b.spi_3wire=false;b.use_lock=true;b.dma_channel=0;
        b.pin_sclk=PIN_DISPLAY_SCLK;b.pin_mosi=PIN_DISPLAY_MOSI;b.pin_miso=PIN_DISPLAY_MISO;b.pin_dc=PIN_DISPLAY_DC;
        bus.config(b);panel.setBus(&bus);
        auto p=panel.config();p.pin_cs=PIN_DISPLAY_CS;p.pin_rst=-1;p.pin_busy=-1;
        p.panel_width=p.memory_width=320;p.panel_height=p.memory_height=480;
        p.offset_x=p.offset_y=0;p.invert=false;p.rgb_order=false;p.bus_shared=true;
        panel.config(p);
        auto t=touch.config();t.spi_host=HSPI_HOST;t.freq=1000000;t.pin_sclk=PIN_DISPLAY_SCLK;
        t.pin_mosi=PIN_DISPLAY_MOSI;t.pin_miso=PIN_DISPLAY_MISO;t.pin_cs=PIN_TOUCH_CS;t.pin_int=PIN_TOUCH_IRQ;
        t.bus_shared=true;t.x_min=t.y_min=0;t.x_max=t.y_max=4095;t.offset_rotation=0;
        touch.config(t);panel.setTouch(&touch);setPanel(&panel);
    }
};
