# Calibrated Channel Sounding Demo

An easy way to calibrate and demo Channel Sounding on Nordic hardware. It pairs an nRF54L15-DK (initiator) with an nRF54L15-Tag (reflector) and provides a locally-run web app for viewing data and performing the calibration steps.

## Download

Everything needed is attached to the [latest release](https://github.com/Tomas-Domas/Nordic_Calibrated_Channel_Sounding/releases/latest):

- `initiator_nrf54l15dk.hex`: initiator firmware for the nRF54L15 DK
- `reflector_nrf54l15tag.hex`: reflector firmware for the nRF54L15 Tag
- `cs_calibration_tool.html`: the web app

Optionally, you can find the files in this repo (hex files built with NCS v3.5.0-preview5 in [firmware_binaries](firmware_binaries/)).

## How to use

1. **Program**
   - Using `nrfutil` or nRF Connect for Desktop's Programmer app, flash the reflector firmware to the Tag and the initiator firmware to the DK. 
   - Verify that the DK and Tag are able to talk to each other by checking that the Tag's red LED turns on.

2. **Connect and Live View**
    - Open `cs_calibration_tool.html` in Chrome or Edge (Firefox unfortunately isn't supported).
    - With the DK plugged-in to the computer, click **Connect DK**. Pick the DK's **second** serial port in the pop-up window.
    - Once the DK is connected to the web app, the plot should start showing incoming data. If not, disconnect and try the other serial port.
    - Optionally, you can change the measurement units with the **Metric / Imperial** toggle at the top.

3. **Calibrate**
    - Press the **Calibrate** button to switch to the calibration screen. 
    - Place the DK's antenna at a known "0" point. Then, for each calibration point, place the tag that distance away from the DK. Keep it still, and press **Record**. 
    - Once done, press **Write calibration to DK**. The **Live** view will now show the calibrated values.
    - **Reset to uncalibrated** clears the stored calibration.

    Note: A minimum of 4 calibration distances are needed, but not all of them need to be used. You can select which ones you would like to use or skip.

4. **Advanced**
    - The **Advanced** checkbox at the top shows extra readouts and options: the individual measurements, custom calibration distances, seconds per calibration reading, choosing which measurements go into the calibration, and CSV export.

Redo the calibration if the setup or environment changes.

## How it works

This demo is built on top of the Channel Sounding samples available through the nRF Connect SDK.

**Reflector**: Taken as it is from [Channel Sounding Reflector with Ranging Responder](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_reflector/README.html), built for `nrf54l15tag/nrf54l15/cpuapp`.

**Initiator**: Expanded version of [Channel Sounding Initiator with Ranging Requestor](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_initiator/README.html). Source code in [firmware_source](firmware_source/).

- Uses both tag antennas and combines five measurements (Path 0's IFFT, phase slope, and RTT; Path 1's IFFT and phase slope) into the final calibrated value.
- Each separate measurement gets a linear correction (`a * value + b`, clamped at 0) and a weight. The final result is then the weighted average.
- With no calibration stored, the result is the mean of the five measurements.
- A Zephyr shell allows for reading, writing and clearing the calibration, which is stored in non-volatile memory and survives a reset.

## Build from source

Tested on NCS v3.5.0-preview5. Replace `<repo>` with the absolute path of this repository and `<ncs>` with your NCS install folder (the build runs inside `<ncs>/v3.5.0-preview5`, so relative paths won't work):

```
nrfutil sdk-manager toolchain launch --ncs-version=v3.5.0-preview5 --chdir <ncs>/v3.5.0-preview5 -- west build --sysbuild -b nrf54l15dk/nrf54l15/cpuapp -d <repo>/firmware_source/build <repo>/firmware_source
```

Build and flash the reflector sample for the tag as described in its documentation.

## Shell commands

These Zephyr shell commands are called in the background by the web app, and don't need to be used directly.

| Command | Action |
| --- | --- |
| `cal get` | Print the active calibration |
| `cal set <points> <rmse_m> <a b w ×5>` | Validate, store and activate |
| `cal clear` | Erase it and use the plain average |

Estimate order: IFFT p0, phase slope p0, RTT p0, IFFT p1, phase slope p1.

Each result is logged as `CS,<five raw estimates in m>,<result>,<number used>`. `nan` marks a missing estimate.
