# Source and licensing

The extension's code, tools, protocol documentation and new features guide are
provided under [MIT](LICENSE).

Waldorf's firmware for the M, its disassembly and its manuals are not included.
Users obtain firmware 1.11 separately. The patch holds only this project's code
and the addresses of the places it replaces. `include/` declares the names,
addresses and record layouts of firmware 1.11 that the code uses, with a few
short helpers of ours to reach them, and holds no code of it. Patched firmware files contain Waldorf's code and are local outputs,
not release assets.

This is an independent, unofficial project. It is not affiliated with or endorsed
by Waldorf Music. Product names identify the products this project works with and
belong to their owners.

## Libraries

`lib/` holds the headers of the open-source libraries that firmware 1.11 is built
with. Each keeps its own license:

| Library | Author | License |
| --- | --- | --- |
| [mcu_stm32l4xx](https://github.com/sourcebox/mcu_stm32l4xx) | Oliver Rockstedt | MIT |
| [FreeRTOS](https://www.freertos.org) 10.1.1 | Amazon.com, Inc. | MIT |
| [littlefs](https://github.com/littlefs-project/littlefs) 2.1.0 | Arm Limited | BSD 3-Clause |
| [FatFs](http://elm-chan.org/fsw/ff/) R0.14 | ChaN | FatFs license (BSD style) |

`lib/mcu_stm32l4xx/mcu/core/SysTick.h` is changed here: `getClockCycles` counts a
wrap of the counter whose interrupt has not run yet.
