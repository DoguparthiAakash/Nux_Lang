// ESP8266 NodeMCU USB serial bridge for the Nux device_lab project.
void setup() {
    Serial.begin(115200);
}

void loop() {
    Serial.println(analogRead(A0));
    delay(100);
}
