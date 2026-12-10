# Sensor and camera projects

Copy this folder to a writable project directory. Run these commands from the copy in PowerShell with Preview 25 on PATH.

```powershell
nux lock
nux test
nux build
.\target\device_lab.exe | Set-Content classifier.nux -Encoding ascii
nux device classifier.nux --replay samples.txt
nux device list
nux device classifier.nux --port COM3 --baud 115200 --count 16 --timeout-ms 10000
```

The training program learns two integer centroids from labeled readings, checks held-out observations and emits a Nux inference function. Edit the readings and labels in src/main.nux to retrain. Label 0 wins ties. Missing classes, nonbinary labels and coincident centroids produce an untrained model. The example rejects readings outside the 12-bit ADC range with class -1. The supplied values are illustrative calibration data.

The Windows serial reader accepts one signed decimal i32 per LF or CRLF line over 8N1. Compatible sources include ESP boards, Arduino boards and USB-to-UART adapters that expose a COM port and send this protocol. Output rows contain the reading and prediction. Boot messages are counted as invalid lines. Timeout exits with status 124. Close any serial monitor before opening the port.

## ESP32-C3 ADC

The esp32c3 folder is an ESP-IDF project. Preview 25 compiles classifier.nux to a freestanding RISC-V object. ESP-IDF supplies the boot code, ADC driver, serial console and linker. Use an ESP-IDF 5.x environment supporting ADC_ATTEN_DB_12 with Nux on PATH. From esp32c3 run `idf.py set-target esp32c3`, then `idf.py build`. With your board connected, `idf.py -p COM3 flash` writes the firmware. The sample reads GPIO4 (ADC1 channel 4) every 100 ms and emits valid readings on the console. Select the correct console and port for your board. Check your board schematic and ADC voltage limits before connecting a signal.

## Camera snapshots

Set up the optional OpenCV add-on described in the Nux OpenCV documentation. capture.nux specifies grayscale, blur and edge detection. Pick a new PNG filename for each run.

```powershell
nux camera capture.nux 0 snapshot.png
nux camera capture.nux --video recording.avi first-frame.png
```

Index 0 selects the first camera exposed by the host capture backend. Capture needs OS camera permission and a working camera driver. Recorded video uses the same first-frame pipeline. Only the OpenCV commands use the optional Python/OpenCV environment. Serial, replay and model training run with the native Windows SDK.

For the ESP8266 NodeMCU serial example, see [the board guide](nodemcu8266/README.md).

## Check a recording and filter spikes

Run `nux device stats samples.txt` to count valid signed i32 samples, count malformed lines, and report the minimum and maximum. The command exits 1 for empty or malformed recordings. Range checks for a specific ADC are a separate step. The example recording includes a startup message, so it reports one invalid line.

Import `spikefilter` and initialize `var state=median_start();`. For each sample, assign `state=median_feed(state,raw);` and read `state.value`. The first two values pass through. From the third sample onward, the median rejects isolated spikes. See tests/spikes.nux for a complete ADC example.
