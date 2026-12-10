# ESP8266 NodeMCU analog sensor

The ESP8266 sketch streams one 10-bit A0 sample every 100 ms at 115200 baud. The Windows Nux program validates each reading and classifies it using the example's two centroids. A floating input produces arbitrary values. Verify the permitted A0 voltage on your exact board before connecting a signal. The bare chip accepts up to 1.0 V and development boards can have different resistor dividers.

In Arduino IDE with the ESP8266 core installed, open adc_stream/adc_stream.ino and select your exact NodeMCU board. Verify builds the sketch. Upload replaces the board's current firmware. If existing firmware already streams one decimal ADC sample per line, it can be used directly.

From this folder, run:

```powershell
nux device classifier.nux --replay samples.txt
nux device list
nux device classifier.nux --port COM3 --baud 115200 --count 10
```

Select the listed port for your board and close any other serial monitor. Each result contains the raw sample and class. Values outside 0..1023 return class -1. The ESP8266 firmware uses the Arduino ESP8266 toolchain; Nux inference runs on the host.
