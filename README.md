# Calibrated Channel Sounding Demo

An easy way to calibrate and demo Channel Sounding on Nordic hardware. It pairs an nRF54L15-DK (initiator) with an nRF54L15-Tag (reflector) and provides a locally-run web app for viewing data and performing the calibration steps.

For any questions or feedback, email me at tomas.mejia@nordicsemi.no

## Download

Everything needed is attached to the [latest release](https://github.com/Tomas-Domas/Nordic_Calibrated_Channel_Sounding/releases/latest). Download the 3 necessary files:

- `cs_calibration_tool.html`: the web app
- `initiator_nrf54l15dk.hex`: initiator firmware for the nRF54L15 DK
- `reflector_nrf54l15tag.hex`: reflector firmware for the nRF54L15 Tag

Optionally, you can clone this repo (hex files built with NCS v3.5.0-preview5 in [firmware_binaries](firmware_binaries/)).

## How to use

### Materials

- nRF54L15-DK + USB cable
- nRF54L15-Tag + coin cell battery
- A tape measure or meter/yard stick
- The 3 files listed in the Download section

### Instructions

1. **Program**
   - Using `nrfutil` or nRF Connect for Desktop's Programmer app, flash the Tag with the reflector firmware and the DK with the initiator firmware.
   - Verify that the DK and Tag are able to talk to each other by checking that the Tag's red LED turns on.

2. **Connect and Live View**
    - Open `cs_calibration_tool.html` in Chrome or Edge (Firefox unfortunately isn't supported).
    - With the DK plugged-in to the computer, click **Connect DK**. Pick the DK's first serial port in the pop-up window.
    - Once the DK is connected to the web app, the plot should start showing incoming data. If not, click **Disconnect** and try again with the second serial port.
    - Optionally, you can change the measurement units with the **Metric / Imperial** toggle at the top.

3. **Calibrate**
    - Press the **Calibrate** button to switch to the calibration screen. 
    - Using the tape measure as reference, place the DK's antenna (the edge with the Nordic logo) at the 0 point. Then, for each calibration point listed on the app, position the tag that distance away from the DK. Press **Record** and keep it still until it shows **Saved**. 
    - Once 4 or more points have been recorded, press **Write calibration to DK**. The app should output a success message, and the **Live** view will now show calibrated readings.
    - **Reset to default calibration** clears the stored calibration; the DK goes back to its built-in corrections only.
    - Redo the calibration if the setup or environment changes.

    Note: A minimum of 4 calibration distances are needed, but not all the distances listed need to be used. You can use the arrows to select which ones you would like to use or skip, or select custom distances by enabling the Advanced options.

4. **Advanced**
    - The **Advanced** checkbox at the top shows extra readouts and options: the individual measurement channels, custom calibration distances, seconds per calibration reading, and raw CSV export.

## How it works

This demo is built on top of the Channel Sounding samples available through the nRF Connect SDK.

**Reflector**: Taken as-is from [Channel Sounding Reflector with Ranging Responder](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_reflector/README.html), built for `nrf54l15tag/nrf54l15/cpuapp`.

**Initiator**: Expanded version of [Channel Sounding Initiator with Ranging Requestor](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/channel_sounding/ras_initiator/README.html). Source code in [initiator_source](initiator_source/).

- Uses both tag antennas and four measurements: the IFFT and phase-slope distances of each path (the RTT distance is still logged but not used).
- The IFFT estimates share one built-in linear correction and the phase-slope estimates another (`a * value + b`, the same for both antenna paths). The result is `(i + w * s) / (1 + w)`, where `i` is the mean of the two corrected IFFT distances, `s` the mean of the two corrected phase-slope distances and `w = max(0, 1 - |i - s| / 1.5 m)`. The phase slope is very accurate at short range but fails at long range and in multipath, so it only counts while it agrees with the IFFT distance, and its weight fades out smoothly. A last, gentle bend takes some of the over-reading out of results between about 0.4 and 3.5 m, which a desk or table surface causes ([cs_model.c](initiator_source/src/cs_model.c)).
- The calibration is one more line on that result (`a * result + b`, two numbers stored in non-volatile memory). With none stored it is the identity. The built-in corrections were fitted on recordings in five environments (outdoors, a hallway, a corner of a living room, a bedroom bed and desk), and checked on others. On those the model is within about 0.3 m RMS in clean settings (outdoors, a hallway, a bedroom desk and bed, a room corner) but reads 1 to 2 m long near a floor or in a kitchen with metal appliances, where reflections dominate; a calibration on site only helps partly there.
- A Zephyr shell allows for reading, writing and clearing the calibration, which is stored in non-volatile memory and survives a reset.
- **IMU filter.** The Tag's IMU (see [reflector_source](reflector_source/)) tells the DK when the Tag moves. The calibrated result then goes through a small Kalman filter ([cs_kalman.c](initiator_source/src/cs_kalman.c)) that smooths hard while the Tag is still and follows quickly while it moves. The web app shows this filtered distance. With a stock reflector (no IMU) the filter is skipped and the plain calibrated result is reported. Set `CONFIG_CS_FILTER=n` to turn it off. The filter and the model were developed and tested offline on recorded data (the analysis tools are not part of this repository).

## Build from source

`./build_firmware.sh` builds both images and copies them into `firmware_binaries/` (`./build_firmware.sh initiator` or `reflector` builds just one). Set `NCS_DIR` if your SDK isn't in `~/ncs/v3.5.0-preview5`. The manual command for the initiator is below.

Tested on NCS v3.5.0-preview5. Replace `<repo>` with the absolute path of this repository and `<ncs>` with your NCS install folder (the build runs inside `<ncs>/v3.5.0-preview5`, so relative paths won't work):

```
nrfutil sdk-manager toolchain launch --ncs-version=v3.5.0-preview5 --chdir <ncs>/v3.5.0-preview5 -- west build --sysbuild -b nrf54l15dk/nrf54l15/cpuapp -d <repo>/initiator_source/build <repo>/initiator_source
```

The reflector source, with the Tag's IMU reporting added, is in [reflector_source](reflector_source/). Build it the same way with `-b nrf54l15tag/nrf54l15/cpuapp` and `<repo>/reflector_source`. The images in `firmware_binaries/` are built from the sources in this branch: the initiator with the IMU filter and the reflector with IMU reporting.

## Shell commands

These Zephyr shell commands are called in the background by the web app, and don't need to be used directly.

| Command | Action |
| --- | --- |
| `cal get` | Print the active calibration |
| `cal set <points> <rmse_m> <a> <b>` | Validate, store and activate: result = `a` * built-in result + `b` |
| `cal clear` | Erase it and use the built-in corrections |

The `CS` line lists the raw estimates in the order IFFT p0, phase slope p0, RTT p0, IFFT p1, phase slope p1.

Each result is logged as `CS,<five raw estimates in m>,<result>,<number used>,<filtered>,<avg5>`. `nan` marks a missing estimate. `result` is the calibrated distance with no smoothing, `filtered` is the same value after the IMU filter (equal to `result` when there is no IMU data) and `avg5` is the plain average of the last 5 results. The Live view of the web app can show any of the three. Older firmware has no last two fields.
