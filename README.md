# Arduino and gfx v3 OLED demo

This is a small demonstration of TrueType and freeform 2d vector transforms on draw ops on an 8-bit AVR with 8KB of RAM.

It does its business with about 4KB left over even after the 1KB static frame buffer.

Just wire an SSD1306 (128x64 although with some adjustments can run on x32) to the i2c and power pins, and upload using platformIO

You can also run this as an ino with a little bit of renaming and by reference the latest htcw_gfx from the arduino repo
