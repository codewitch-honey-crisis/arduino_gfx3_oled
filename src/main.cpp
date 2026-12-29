#include <Arduino.h>
#if defined(__AVR__)
extern char __heap_start;
extern char* __brkval;
static uint8_t* heap_end() {
    return (uint8_t*)(__brkval ? __brkval : &__heap_start);
}
static void paint_stack() {
    uint8_t* end = (uint8_t*)SP - 16;
    for (uint8_t* p = heap_end(); p < end; ++p) *p = 0xC5;
}
static uint16_t min_free_ram() {
    const uint8_t* p = heap_end();
    uint16_t n = 0;
    while (p <= (uint8_t*)RAMEND && *p == 0xC5) { ++p; ++n; }
    return n;
}
#else
static uint8_t* heap_end() {
    return nullptr;
}
static void paint_stack() {
    
}
static uint16_t min_free_ram() {
    return 0;
}

#endif
#define SSD1306_HEIGHT 64
#include <Wire.h>
#include "Poppins.h"
#include <gfx.h>
using namespace gfx;
// Panel brightness, 0x00..0xFF. An OLED's current goes up with brightness (and
// with the number of lit pixels), so a lower value here makes the battery last
// longer. 0x7F is the panel's usual default; try 0x20-0x40 indoors.
#ifndef SSD1306_CONTRAST
#define SSD1306_CONTRAST 0x7F
#endif
// I2C clock for the display. The SSD1306 supports 400kHz fast mode: each
// update is on the bus (and the CPU busy) for a quarter of the time it takes
// at the 100kHz default. Define as 100000 if long wires give you trouble.
#ifndef UI_I2C_CLOCK
#if defined(__AVR__)
#define UI_I2C_CLOCK 400000
#else
#define UI_I2C_CLOCK 400000
#endif
#endif
#if defined(__AVR__)
#define I2C_BUFFER_LENGTH 32
#else
#define I2C_BUFFER_LENGTH 128
#endif
// count, then {command, argument count, arguments...}. The two panel sizes
// differ only in the multiplex ratio and the COM pin configuration.
const uint8_t ssd1306_init[] PROGMEM = {
    17,
    0xAE, 0,
    0xA8, 1, SSD1306_HEIGHT - 1,                  // multiplex ratio
    0x20, 1, 0x00,
    0x40, 0,
    0xD3, 1, 0x00,
    0xA1, 0,
    0xC8, 0,
    0xDA, 1, SSD1306_HEIGHT == 64 ? 0x12 : 0x02,  // COM pins
    0x81, 1, SSD1306_CONTRAST,
    0xA4, 0,
    0xA6, 0,
    0xD5, 1, 0x80,
    0xD9, 1, 0xc2,
    0xDB, 1, 0x20,
    0x8D, 1, 0x14,
    0x2E, 0,
    0xAF, 0};
static uint8_t ssd1306_addr = 0x3c;
static static_bitmap<gsc_pixel<1>,128,SSD1306_HEIGHT> frame_buffer;
static progmem_stream poppins_stm(Poppins,sizeof(Poppins));
static ttf_font_decoder poppins_decoder(poppins_stm,0);
static vector_font poppins(poppins_decoder);
static text_info txt_info("hello!",poppins,32);    
static progmem_stream ssd1306_stm(ssd1306_init,sizeof(ssd1306_init));
static const auto layout = default_text_layout(text_justify::center);
static const auto tedges = text_edges((srect16)frame_buffer.bounds(),txt_info,layout);
//static const auto sstyle = stroke_style(1,line_cap::butt,line_join::round);
//static const auto sedges = stroke(tedges,sstyle);
//static uint8_t edge_data[2048];
//static edge_list fedge_list(edge_data,sizeof(edge_data));
//static auto fedges = flatten_edges(sedges,fedge_list,1);

static void write_frame() {
    // horizontal addressing mode wraps inside this window, so the data below
    // is just the window's bytes, page by page
    Wire.beginTransmission(ssd1306_addr);
    Wire.write(0x00);  // command stream
    Wire.write(0x21);  // column address
    Wire.write(0);
    Wire.write(127);
    Wire.write(0x22);  // page address
    Wire.write(0);
    Wire.write(SSD1306_HEIGHT/8 - 1);  // last page, inclusive
    Wire.endTransmission();

    const int WIDTH_BYTES = 128 / 8;   // 16 bytes per bitmap row
    size_t rem = I2C_BUFFER_LENGTH - 1;
    Wire.beginTransmission(ssd1306_addr);
    Wire.write(0x40);
    for (int page = 0; page < SSD1306_HEIGHT/8; ++page)
    {
        const uint8_t *band = frame_buffer.buffer().data + page * 8 * WIDTH_BYTES;
        for (int x = 0; x < 128; ++x)
        {
            // the bitmap is row major, MSB = leftmost pixel. The panel wants
            // one byte per column of 8 rows, top row in the LSB.
            const int byte = x >> 3;
            const int bit = 7 - (x & 7);
            uint8_t out = 0;
            for (int r = 0; r < 8; ++r)
                out |= ((band[r * WIDTH_BYTES + byte] >> bit) & 1) << r;
            Wire.write(out);
            if (--rem == 0)
            {
                rem = I2C_BUFFER_LENGTH - 1;
                Wire.endTransmission();
                Wire.beginTransmission(ssd1306_addr);
                Wire.write(0x40);
            }
        }
    }
    Wire.endTransmission();
    if (Wire.getWireTimeoutFlag()) {
        Wire.clearWireTimeoutFlag();
        Serial.println("I2C timeout");
    }
}
void setup() {
    Serial.begin(115200);
    
    pinMode(LED_BUILTIN,OUTPUT);
    digitalWrite(LED_BUILTIN,HIGH);
    delay(3000);
    Wire.begin();
    Wire.setClock(UI_I2C_CLOCK);
    Wire.setWireTimeout(25000, true);
    
retry:
    ssd1306_stm.seek(0);
    Wire.beginTransmission(ssd1306_addr);
    // one control byte: everything after it, up to the stop, is commands
    Wire.write(0x00);
    uint8_t len = ssd1306_stm.getch();
    while (len--) {
        Wire.write(ssd1306_stm.getch());
        uint8_t arglen = ssd1306_stm.getch();
        while (arglen--)
            Wire.write(ssd1306_stm.getch());
    }
    uint8_t err = Wire.endTransmission();
    if (err == 2) {
        if (ssd1306_addr == 0x3c) {
            ssd1306_addr = 0x3d;
            goto retry;
        }
    }
    if (err != 0) {
        Serial.println("No screen detected");
        ssd1306_addr = 0;
        while(1);
    }
    // the decoder has to read the font's headers before the font can be used
    if (poppins_decoder.initialize() != gfx_result::success) {
        Serial.println("Font failed to initialize");
        while(1);
    }
    
    
    write_frame();
    paint_stack();
}
void loop() {
    static int delta = 1;
    static int adjangle = 0;
    static uint32_t ts = millis();
    if(adjangle+delta>360) adjangle=0;
    adjangle+=delta;
    uint32_t start = millis();
    frame_buffer.clear();
    draw::fast_rectangle(frame_buffer,frame_buffer.bounds().inflate(-25,-12).offset(0,5),gsc_pixel<1>(1));
    // centered on the screen, then turned X degrees about the screen's center
    if(gfx_result::out_of_memory == draw::rasterize(
        frame_buffer,
        tedges,
        gsc_pixel<1>(1),fill_rule::even_odd,
        matrix::create_translate(0,8)*matrix::create_rotate(30-adjangle,{64,32})
    )) {
        Serial.print("Out of memory drawing text. Possible static heap frag. high water is ");
        Serial.print((int)static_heap().high_water());
        Serial.print(" bytes of ");
        Serial.print((int)static_heap().capacity());
        Serial.println(" available in total.");
    }
    Serial.print("Render frame time is ");
    Serial.print(millis()-start);
    Serial.println("ms");
    write_frame();
#if defined(__AVR__)
    static bool ledon = false;
    if(millis()>=ts+1000) {
        digitalWrite(LED_BUILTIN,ledon?HIGH:LOW);
        ledon=!ledon;
        ts = millis();
        Serial.print("used ram is ");
        Serial.print(8192-min_free_ram());
        Serial.println(" bytes");
    }
#endif
}