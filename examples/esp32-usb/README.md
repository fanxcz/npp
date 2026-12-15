# Experimental N++ USB device demo

ESP32-S2/S3, ESP-IDF 5.5.2, TinyUSB. This demonstrates keyboard, relative mouse and four-axis / 16-button gamepad report descriptors without Arduino. All reports in the demo are neutral. Actual enumeration and physical input testing remain required.

Use a spare board with verified complete backup. USB-OTG uses the internal PHY; the USB Serial/JTAG console is disabled in this example. Debug via the board's documented external UART or ROM download mode.

From an activated IDF environment, set NPP_COMPILER and run idf.py set-target esp32s3 followed by idf.py build. Never flash this demo over an existing Pult storage layout without a verified backup.
