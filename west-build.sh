#!/bin/bash
nrfutil sdk-manager toolchain launch --ncs-version v3.3.0 --shell

west build -b nrf5340dk/nrf5340/cpuapp -d ~/Documents/semester-securite/individual-project/application/build ~/Documents/semester-securite/individual-project/application

