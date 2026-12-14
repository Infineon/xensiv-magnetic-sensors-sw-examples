# AS8578 sample code for Arduino UNO R4 WiFi

This sketch drives the AS8578 capacitive sensor on the AS8578 Sensor Board: it starts the
chip, converts the sensor channels with Auto Offset Control (AOC) and evaluates the results.
The included calculation uses the reference channels SEN7 and SEN9 to calibrate gain and
phase, then derives the parallel capacitance Cp and parallel resistance Rp of each channel.

## Software classification

This is Infineon Example Software and is not recommended for use in products. It is provided as
source code for inspection and modification. Distribution requires an approved delivery channel
and the applicable Infineon software license agreement (SLA).

## Wiring

AS8578 Sensor Board, connector J15 (uC):

| UNO R4 WiFi | J15 pin | Note |
|---|---|---|
| D9 | 1 (INOUT1) | CLK_E, 8 MHz 50 %, through R20 (1 kOhm) |
| GND | 2 (GND) | |
| D10 | 3 (NSS) | SPI chip select, active high, GPIO |
| D11 (COPI) | 4 (MOSI) | |
| D13 (SCK) | 5 (SCK) | |
| D12 (CIPO) | 6 (MISO) | |
| - | 7 (TEST) | Not connected, TEST is tied to GND on the board |
| - | 8 (VREG) | Not connected |
| 5V | 9 (5V0) | AS8578 supply, 4.8 V to 5.2 V |
| GND | 10 (GND) | |

The board has no oscillator: CLK_E comes only from D9.

Supply: power the Arduino from VIN or the DC jack (6 V to 24 V, typ. 7 V). USB power alone may be
too low for the AS8578 and cause REGF errors.

## Files

| File | Content |
|---|---|
| `as8578_calc_cprp_with_two_ref_channels.ino` | Arduino entry point: start-up and measurement loop |
| `src/as8578_reg.h` | Complete register map and bit fields |
| `src/as8578_config.h` | SPI and CLK_E frequencies, reference channels and capacitances, AFE settings, offset calibration and adjustment, board loads, log level |
| `src/as8578_hal.h` | Hardware abstraction layer: chip select, SPI, CLK_E, microsecond delay and text output |
| `src/as8578_hal_unor4.cpp` | HAL implementation for the UNO R4 WiFi, including the NSS and CLK_E pins |
| `src/as8578_driver.h/.c` | Start-up, channel selection, conversion, Auto Offset Control |
| `src/as8578_calc.h/.c` | Calculations on samples (gamma and sensitivity, dual-reference Cp/Rp) |
| `src/as8578_app.h/.c` | Start-up and one measurement over all configured channels |
| `src/as8578_app_print.h/.c` | Printing only: configuration, offset calibration table, measurement tables |
| `src/as8578_log.h/.c` | Formatted text output and debug log |

Only `as8578_hal_unor4.cpp` and `as8578_calc_cprp_with_two_ref_channels.ino` use Arduino APIs.
`as8578_hal.h` has no pin arguments: the HAL implementation owns the NSS and CLK_E pins and offers
chip select, SPI mode 0 transfer, a 50 % CLK_E clock, a microsecond delay and text output. CS polarity,
clock sequencing and register access stay in the driver. To move the sample to another board,
implement `as8578_hal.h` for it (pins included) and call `as8578_app_init()` / `as8578_app_measure()`.
The printed tables use `%f`; with newlib-nano, link with `-u _printf_float`.

## Build, upload and debug

Arduino IDE 2: open `as8578_calc_cprp_with_two_ref_channels.ino`, select "Arduino UNO R4 WiFi", upload,
and open the serial monitor at 2000000 baud (`SERIAL_BAUD` in
`as8578_calc_cprp_with_two_ref_channels.ino`). For on-board debugging (CMSIS-DAP through the ESP32-S3),
enable Sketch > Optimize for Debugging and start the debugger.

arduino-cli:

```sh
arduino-cli core install arduino:renesas_uno
arduino-cli compile --fqbn arduino:renesas_uno:unor4wifi --upload -p COM5 .
arduino-cli monitor -p COM5 -c baudrate=2000000
```

Formatting follows `.clang-format` (the `.ino` file is not picked up by extension):

```sh
clang-format -i src/*.c src/*.h src/*.cpp
```

## Debug log

The driver writes debug lines such as `[as8578] E sensor ID 0x0000, expected 0xA431` to the same
output as the tables. `AS8578_LOG_LEVEL` in `src/as8578_config.h` selects what is compiled in:

| Level | Content |
|---|---|
| 0 | Nothing |
| 1 (default) | Failures with the values that explain them: HAL calls, EDIV, sensor ID, fatal STATUS, ADC timeout, stuck offset adjustment |
| 2 | Also start-up steps, offset calibration result per channel, every offset adjustment step |
| 3 | Also every register read/write and conversion; slows the offset calibration at start-up |

With arduino-cli the level can be set without editing the file:

```sh
arduino-cli compile --fqbn arduino:renesas_uno:unor4wifi --build-property "compiler.c.extra_flags=-DAS8578_LOG_LEVEL=2" --upload -p COM5 .
```

## Start-up sequence

1. Stop CLK_E, write EDIV (8 MHz / 2 = 4 MHz MCLK), start CLK_E. No SPI command is sent between
   the EDIV write and the clock start.
2. Read EDIV after 3 ms and again after 20 ms (OTP reload); retry up to three times.
3. Check the sensor ID 0xA431, write the AFE registers, open all SENx, drive VAR_SEN.
4. Every conversion ends with a STATUS read. If a 0x90 quick read is the last command before CLK_E
   stops, the registers are cleared after the next clock start: the first EDIV read still returns
   the written value, later reads of EDIV and of most AFE registers return 0 (the set of cleared
   registers varies from run to run). The second EDIV read in step 2 catches it, and
   as8578_deinit() reads EDIV last to avoid it.

## Measurement

Each conversion runs single-shot with 16 accumulated samples and gives normalized I and Q values
(0..1023). Auto Offset Control (AOC) sets the I and Q offset DACs (one code = 80 counts) in two
parts:

1. Offset calibration, once at start-up (`as8578_offset_calibrate()`): a binary search of the I
   offset, then of the Q offset, moves the reading to 400. Calibration passes when I and Q are
   within 400 +/- 80.
2. Offset adjustment, in every measurement (`as8578_measure()`): when I or Q is outside 250..750
   for two conversions in a row, that offset moves by one code and the channel is converted again.

The two reference channels share one offset pair. It is calibrated on REF_LO and then adjusted
until REF_LO and REF_HI are both inside 250..750, so the reference step does not depend on the
80 counts per code of the offset DAC.

Cp and Rp are calculated from the two reference channels:

```text
dI = I_X - I_LO + 80 * (offI_X - offI_LO)          dQ likewise
r  = (dI, dQ) of REF_HI                             pure capacitance step REF_HI_PF - REF_LO_PF
d  = (dI, dQ) of the measured channel

gamma = atan2(rQ, rI)                               angle of the capacitance axis
s     = |r| / (REF_HI_PF - REF_LO_PF)               sensitivity in LSB/pF

d'I =  dI * cos(gamma) + dQ * sin(gamma)            d rotated by -gamma: capacitance on +I',
d'Q = -dI * sin(gamma) + dQ * cos(gamma)            conductance on -Q' (90 deg clockwise)

Cp = REF_LO_PF + d'I / s
G  = 2*pi*f * (-d'Q) / s
Rp = 1 / G
```

Reference and measured channels must use the same AFE settings.

`AS8578_REF_LO_PF` and `AS8578_REF_HI_PF` in `src/as8578_config.h` set the reference values:

- Nominal component values (120 pF and 150 pF on the sensor board): the parasitic capacitance of the
  reference channel cancels, and Cp is close to the component on the measured channel.
- Values measured at the pins including PCB parasitics (default 142.2 pF and 173.2 pF, same as the
  scom defaults; for example measured with an LCR meter at 125 kHz): Cp is the total capacitance seen
  by the chip.

## Example output

AS8578 Sensor Board, Arduino powered with 12 V on the DC jack:

```text
AS8578 sample code
  CLK_E     8000000 Hz, EDIV divide 2 -> MCLK 4 MHz
  SPI       1000000 Hz, mode 0, CS active high
  FREQ        3  125.00 kHz   sensor drive frequency
  TXV         2  1.0 Vpp      sensor drive voltage
  CBG         0  18 kOhm      current buffer gain
  PGA         0  x36          PGA gain
  SDG         0  x1.00        VAR_SEN gain
  DCLK        2  I/Q 180 deg  demodulation clock
  ADC TS      0  400 us       settling time
  ADC ACCU    2  16           accumulated samples
  ADC CS      0  250 kHz      ADC clock
  VAR_SEN     1  driven       cable shield driver
  REF_LO    SEN7 142.20 pF, REF_HI SEN9 173.20 pF
  Measured  SEN0 SEN1 SEN2 SEN3 SEN4 SEN5 SEN6 SEN8
  offset cal  target 400 +/- 80, seed offset 128
  offset adj  window 250..750, step after 2 conversions outside
init: ok
--- offset calibration: target 400 +/- 80, references share one offset pair ---
    ch         I     Q  offI  offQ  status  result
LO  SEN7     433   358   176   130  0x0000  ok
HI  SEN9     677   675   176   130  0x0000  ok
    SEN0     399   430   165   114  0x0000  ok
    SEN1     417   375   165   115  0x0000  ok
    SEN2     370   434   178   128  0x0000  ok
    SEN3     381   364   178   129  0x0000  ok
    SEN4     426   364   179   104  0x0000  ok
    SEN5     387   437   181   102  0x0000  ok
    SEN6     422   400   184   100  0x0000  ok
    SEN8     431   384   177   131  0x0000  ok
--- measurement 1 ---
    ch         I     Q  offI  offQ  status    Cp[pF]  Rp[kOhm]  board load        flags
LO  SEN7     433   359   176   130  0x0000    142.20         -  120p
HI  SEN9     675   675   176   130  0x0000    173.20         -  150p
    SEN0     400   431   165   114  0x0000     24.27      open  open
    SEN1     419   377   165   115  0x0000     26.77      open  open
    SEN2     370   432   178   128  0x0000    141.41    125.84  120p||121k
    SEN3     382   365   178   129  0x0000    142.79    124.29  120p||121k
    SEN4     423   358   179   104  0x0000     24.41     11.29  11k
    SEN5     385   430   181   102  0x0000     24.75     10.23  10k
    SEN6     420   397   184   100  0x0000     25.84      8.45  8.25k
    SEN8     431   383   177   131  0x0000    152.32      open  130p
gamma 52.55 deg, sensitivity 12.839 LSB/pF (nominal 12.578 LSB/pF)
```

The status column shows the diagnostic flags STATUS[12:0]; 0x0000 means no flag. The measurement
channels stay near the offset calibration target 400; the reference pair shares one offset pair.
On the reference rows, Cp shows the configured reference value. The last line shows the angle
gamma, the sensitivity measured with the reference pair, and the nominal sensitivity from
the AFE settings for comparison.
