# Channel Sounding calibration

A calibrated distance measurement demo BLE Channel Sounding on the nRF54L15 DK (initiator) and nRF54L15 Tag (reflector), plus a browser tool that plots the distance live and calibrates it with known-good distances.

## What this is based on

This demo is based on the Channel Sounding samples available through nRF Connect SDK.

- Initiator: (this repository) `firmware_source/`: a modified version of [Channel Sounding Initiator with Ranging Requestor](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_initiator/README.html).
- Reflector: the unmodified [Channel Sounding Reflector with Ranging Responder](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_reflector/README.html), built for `nrf54l15tag/nrf54l15/cpuapp`.

## What was added

- Uses both tag antennas and combines five measurements (Path 0's IFFT, phase slope, and RTT; Path 1's IFFT and phase slope) into one calibrated value.

- Each measurement gets a linear correction (`a * measured + b`, clamped at 0) and a weight. The final result is then the weighted average.

- With no calibration stored, the result is the plain average of the five estimates.

- A Zephyr shell on the log UART lets you read, write and clear the calibration. It is stored in non-volatile memory and survives a reset.

- `cs_calibration_tool.html` is an offline web app with a live plot view and a guided calibration, which writes the result to the DK over serial.

## Pre-built firmware (ready to flash)

Built with NCS v3.5.0-preview5, ready to flash:

- `firmware_binaries/initiator_nrf54l15dk.hex`: initiator for the nRF54L15 DK
- `firmware_binaries/reflector_nrf54l15tag.hex`: reflector for the nRF54L15 Tag

```
nrfutil device program --serial-number <serial> --firmware firmware_binaries/<file>.hex \
  --options chip_erase_mode=ERASE_RANGES_TOUCHED_BY_FIRMWARE,reset=RESET_SYSTEM
```

Find the serial number with `nrfutil device list`. To build from source instead, see below.

## Build from source

Needs NCS v3.5.0-preview5. Replace `<repo>` with the absolute path of this repository and `<ncs>` with your NCS install folder (the build runs inside `<ncs>/v3.5.0-preview5`, so relative paths won't work):

```
nrfutil sdk-manager toolchain launch --ncs-version=v3.5.0-preview5 \
  --chdir <ncs>/v3.5.0-preview5 -- \
  west build --sysbuild -b nrf54l15dk/nrf54l15/cpuapp -d <repo>/firmware_source/build <repo>/firmware_source

nrfutil device program --serial-number <DK serial> \
  --firmware <repo>/firmware_source/build/firmware_source/zephyr/zephyr.hex \
  --options chip_erase_mode=ERASE_RANGES_TOUCHED_BY_FIRMWARE,reset=RESET_SYSTEM
```

Build and flash the reflector sample for the tag as described in its documentation.

## Use the tool

1. Open `cs_calibration_tool.html` in Chrome or Edge and click **Connect DK**. Pick the DK's **second** serial port (115200 baud). Close any other program using it. With WSL, the DK must be attached to Windows.
2. **Live** shows a 10 s plot with a moving average. **Metric / Imperial** at the top changes the units everywhere.
3. To calibrate, open **Calibrate** and put the DK at 0 on the tape. For each mark, place the tag there, hold still and press **Record**. Untick any estimate you don't want, then press **Write calibration to DK**. The tool reads the values back to check them.
4. **Reset to uncalibrated** clears the stored calibration.

Redo the calibration if the antennas, tag orientation or environment change. It corrects scale and offset, not multipath.

## Shell commands

| Command | Action |
| --- | --- |
| `cal get` | Print the active calibration |
| `cal set <points> <rmse_m> <a b w ×5>` | Validate, store and activate |
| `cal clear` | Erase it and use the plain average |

Estimate order: IFFT p0, phase slope p0, RTT p0, IFFT p1, phase slope p1.

Each result is logged as `CS,<five raw estimates in m>,<result>,<number used>`. `nan` marks a missing estimate.
