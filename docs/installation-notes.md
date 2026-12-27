# Installation and content notes

Practical notes for building and running the physical station. Nothing here is read by the firmware.

## Physical build

- The observation station is part of a coffee shop or similar structure.
- It runs unattended for the whole event.
- Electronics are protected from weather and visitors. Only operators can reach them.
- Button count and layout are construction decisions. The firmware follows the folders on the SD card.
- Button LEDs are hardware-driven.

## Audio path

```text
ESP32-A1S -> 3.5 mm output -> Bluetooth transmitter -> Bluetooth speaker(s)
```

- A wired speaker is a useful backup.
- Decide speaker placement and volume by testing on site. Add amplification only if that shows a need.

## Content

- Documentary, naturalist narration throughout.
- Every recording stands on its own. Visitors start listening at any point.
- Names, button labels and narration are content decisions, not firmware.

## Before an event

- [ ] Play every button and every egg from the final SD card.
- [ ] Open the dashboard from a phone. Under **Settings**, check the clock and set the volume. Time windows depend on the clock.
- [ ] Open `/health`.
- [ ] Cut the power a few times and check it comes back on its own.
- [ ] Leave it running for several hours.
- [ ] Keep copies of the firmware, `safari-conf.json` and all audio.
