# Calibrated Channel Sounding Demo

A calibrated BLE Channel Sounding demo on the nRF54L15 DK (initiator) and nRF54L15 Tag (reflector), plus a browser tool that plots the measurements live and calibrates them against known-good distances.

## What it's based on

This demo is built on top of the Channel Sounding samples available through the nRF Connect SDK.

- Initiator: a modified and expanded version of [Channel Sounding Initiator with Ranging Requestor](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_initiator/README.html). Source code in [firmware_source](firmware_source/).

- Reflector: the unmodified [Channel Sounding Reflector with Ranging Responder](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_reflector/README.html), built for `nrf54l15tag/nrf54l15/cpuapp`.

## Additions

- Uses both tag antennas and combines five measurements (Path 0's IFFT, phase slope, and RTT; Path 1's IFFT and phase slope) into one calibrated value.

- Each measurement gets a linear correction (`a * measured + b`, clamped at 0) and a weight. The final result is then the weighted average.

- With no calibration stored, the result is the mean of the five measurements.

- A Zephyr shell allows for reading, writing and clearing the calibration, which is stored in non-volatile memory and survives a reset.

- `cs_calibration_tool.html` is an offline web app with two functions:

  - Live - A plot of distance measurements as they arrive in real-time.
  - Calibrate - A guided calibration, which then writes the calibration data to the DK over serial.

## Pre-built firmware (ready to flash)

Built with NCS v3.5.0-preview5, ready to flash with `nrfutil` or nRF Connect for Desktop's Programmer app:

- `firmware_binaries/initiator_nrf54l15dk.hex`: initiator for the nRF54L15 DK
- `firmware_binaries/reflector_nrf54l15tag.hex`: reflector for the nRF54L15 Tag

## Build from source

Tested on NCS v3.5.0-preview5. Replace `<repo>` with the absolute path of this repository and `<ncs>` with your NCS install folder (the build runs inside `<ncs>/v3.5.0-preview5`, so relative paths won't work):

```
nrfutil sdk-manager toolchain launch --ncs-version=v3.5.0-preview5 --chdir <ncs>/v3.5.0-preview5 -- west build --sysbuild -b nrf54l15dk/nrf54l15/cpuapp -d <repo>/firmware_source/build <repo>/firmware_source
```

Build and flash the reflector sample for the tag as described in its documentation.

## Use the tool

1. Open `cs_calibration_tool.html` in Chrome or Edge and click **Connect DK**. Pick the DK's **second** serial port. The **Metric / Imperial** toggle at the top changes the units everywhere.

2. **Live** shows a 10 s plot with a moving average.

3. To calibrate, open **Calibrate** and put the DK's antenna at a known "0" point. For each calibration distance, position the tag there, hold it still and press **Record**. Not all distances need to be used. Once done, untick any path/method you don't want included in the calibration, then press **Write calibration to DK**. The **Live** view will now show the calibrated values.

4. **Reset to uncalibrated** clears the stored calibration.

Redo the calibration if the antennas, tag orientation or environment change. It corrects scale and offset, not multipath.

## Shell commands

These Zephyr shell commands are called in the background by the web app, and don't need to be used directly.

| Command | Action |
| --- | --- |
| `cal get` | Print the active calibration |
| `cal set <points> <rmse_m> <a b w ×5>` | Validate, store and activate |
| `cal clear` | Erase it and use the plain average |

Estimate order: IFFT p0, phase slope p0, RTT p0, IFFT p1, phase slope p1.

Each result is logged as `CS,<five raw estimates in m>,<result>,<number used>`. `nan` marks a missing estimate.
