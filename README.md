# OpenMotoTelemetry : LCD Firmware

### [Follow the project](https://www.satvikmathur.me/category/motorcycle/telemetryunit/) on my blog


### What is the LCD firmware?

The LCD firmware is the program that runs on the ESP32S3 SoC that has a 2.8" touch-screen LCD mounted to it. The specific one for this project can be found here: [ESP32S3 + LCD](https://www.amazon.com/dp/B0D8KKRV5V)


### What does it do?

The program running on the ESP32 SoC will have many functions. Here is a short list:


- [ ] Read IMU data from Arduino Nano using UART protocol
    - Read gyroscope (for lean angle)
    - Read accelerometer (for G-G)
    - Read magnetometer (for cardinal direction- TBD if wanted in final project)
- [x] Show G-G diagram 
    - *Note: Currently uses onboard IMU for demonstration purpose*
- [ ] Show lean angle diagram
- [ ] Show lap-time / stop-watch
- [ ] Record data to SD 
- [ ] Incorporate GPS for automatic track lap-timing and GPS-correlated data

### License
See LICENSE.md

### For Developers

The program is built and compiled via ESP-IDF [(docs)](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/index.html#introduction). It is recommended to use **VS Code**, as the project environment have been setup in VS Code. You may also use the ESP-IDF IDE. It is not recommended to use CLion, as, in my experience, CLion integration with ESP-IDF is lacking (you may be more knowledgeable than me, however, so feel free to use it if you know how). 

Disclaimer: A large portion of this code was written using LLM assistance. As explained in the LICENSE, this code comes without warranty. Always exercise caution running foreign code. 