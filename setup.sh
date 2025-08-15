arduino-cli core update-index && arduino-cli board list;
arduino-cli core install arduino:renesas_uno
arduino-cli compile --fqbn arduino:renesas_uno:unor4wifi frolick
# /dev/cu.usbmodemB081849E4C182   serial   Serial Port (USB) Arduino UNO R4 WiFi arduino:renesas_uno:unor4wifi arduino:renesas_uno
# /dev/cu.usbmodemB43A45B867C42
arduino-cli upload --port /dev/cu.usbmodemB43A45B867C42 --fqbn arduino:renesas_uno:unor4wifi frolick
