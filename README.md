# Bluetooth Rubber Ducky project

The project is a type of attack on Bluetooth where an attacking device would spoof its Bluetooth Name in order to trick the victim into connecting to it. It would then initiate a BLE connection and attach itself as a keyboard. As soon as the connection is established, it would provide some sample input. Theoretically, it could instead install malware, delete files, etc.

Additionally, I aim to see whether this is a real attack vector of note by conducting an experiment with other students. As the attack would involve a real device and a name-spoofed attacking device, some social engineering would be necessary. With this in mind, the experiment would still need to ensure that there is as little bias as possible in the decision.

Two different Nordic NRF boards. It can be compiled for either nRF5340 or nRF52832. Changing the file extension of the main file is necessary.
